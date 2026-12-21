// 候选窗的排版与绘制，见 CandidateRenderer.h。所有尺寸先按与设备无关的像素（DIP）计算，绘制时由 Direct2D 按 DPI 缩放。

#include "CandidateRenderer.h"

#include <math.h>
#include <string.h>
#include <wchar.h>

namespace
{
    const WCHAR kDefaultFont[] = L"Microsoft YaHei UI";
    const WCHAR kLocale[] = L"zh-cn";

    template <class T> void SafeRelease(T *&p)
    {
        if (p)
        {
            p->Release();
            p = nullptr;
        }
    }

    D2D1_COLOR_F Rgb(UINT32 rgb, float alpha = 1.0f)
    {
        return D2D1::ColorF(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, alpha);
    }

    D2D1_COLOR_F FromColorRef(COLORREF c, float alpha = 1.0f)
    {
        return D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, alpha);
    }

    D2D1_COLOR_F WithAlpha(D2D1_COLOR_F c, float alpha)
    {
        c.a = alpha;
        return c;
    }

    COLORREF ToColorRef(const D2D1_COLOR_F &c)
    {
        return RGB(static_cast<BYTE>(c.r * 255 + 0.5f), static_cast<BYTE>(c.g * 255 + 0.5f), static_cast<BYTE>(c.b * 255 + 0.5f));
    }

    float Luminance(const D2D1_COLOR_F &c)
    {
        return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
    }

    // 应用是否用深色模式（设置 → 个性化 → 颜色 → 选择默认应用模式）
    BOOL AppsUseDarkTheme()
    {
        DWORD value = 1;
        DWORD size = sizeof(value);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                         L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size) != ERROR_SUCCESS)
        {
            return FALSE;
        }
        return value == 0;
    }

    // 系统强调色。浅色模式用“深一级”，深色模式用“浅二级”，与 Windows 11 的控件一致。
    D2D1_COLOR_F AccentColor(BOOL dark)
    {
        BYTE palette[32] = {};
        DWORD size = sizeof(palette);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                         L"AccentPalette", RRF_RT_REG_BINARY, nullptr, palette, &size) == ERROR_SUCCESS && size >= 32)
        {
            const BYTE *e = palette + (dark ? 1 : 4) * 4;
            return D2D1::ColorF(e[0] / 255.0f, e[1] / 255.0f, e[2] / 255.0f, 1.0f);
        }
        return dark ? Rgb(0x4CC2FF) : Rgb(0x0067C0);
    }

    float Snap(float dip, UINT dpi)
    {
        return roundf(dip * dpi / 96.0f) * 96.0f / dpi;
    }
}

CCandidateRenderer::CCandidateRenderer()
    : _d2d(nullptr), _dwrite(nullptr), _target(nullptr), _targetDpi(0),
      _textFormat(nullptr), _smallFormat(nullptr), _fontSize(0), _vertical(FALSE), _dpi(96),
      _previousRect(), _nextRect(), _hasArrows(FALSE), _width(0), _height(0),
      _textBaseline(0), _padX(0), _gapIndex(0), _gapHint(0),
      _dark(FALSE), _highContrast(FALSE), _drawBorder(TRUE), _colorCross(TRUE), _borderColorRef(0)
{
    _fontName[0] = L'\0';
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &_d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(&_dwrite));
}

CCandidateRenderer::~CCandidateRenderer()
{
    ReleaseLayouts();
    ReleaseFormats();
    SafeRelease(_target);
    SafeRelease(_dwrite);
    SafeRelease(_d2d);
}

void CCandidateRenderer::ReleaseLayouts()
{
    for (ItemBox &box : _boxes)
    {
        SafeRelease(box.index);
        SafeRelease(box.text);
        SafeRelease(box.hint);
    }
    _boxes.clear();
}

void CCandidateRenderer::ReleaseFormats()
{
    SafeRelease(_textFormat);
    SafeRelease(_smallFormat);
}

void CCandidateRenderer::ChooseColors(const HfbhSettings &settings)
{
    HIGHCONTRASTW hc = { sizeof(hc) };
    _highContrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
    if (_highContrast)
    {
        // 高对比度：全部用系统配色
        _dark = Luminance(FromColorRef(GetSysColor(COLOR_WINDOW))) < 0.5f;
        _background = FromColorRef(GetSysColor(COLOR_WINDOW));
        _text = FromColorRef(GetSysColor(COLOR_WINDOWTEXT));
        _index = _text;
        _hintColor = _text;
        _hover = WithAlpha(FromColorRef(GetSysColor(COLOR_HIGHLIGHT)), 0.3f);
        _border = _text;
        _accent = FromColorRef(GetSysColor(COLOR_HIGHLIGHT));
        _accentText = FromColorRef(GetSysColor(COLOR_HIGHLIGHTTEXT));
        _arrow = _text;
        _cross = _hintColor;           // 高对比度下不另换色
        _crossSelected = _accentText;
        _colorCross = FALSE;
    }
    else
    {
        _dark = settings.theme == HFBH_THEME_DARK || (settings.theme == HFBH_THEME_SYSTEM && AppsUseDarkTheme());
        if (_dark)
        {
            _background = Rgb(0x2B2B2B);
            _text = Rgb(0xFFFFFF);
            _index = Rgb(0xA6A6A6);
            _hintColor = Rgb(0x8F8F8F);
            _hover = Rgb(0xFFFFFF, 0.07f);
            _border = Rgb(0x404040);
            _arrow = Rgb(0xD0D0D0);
        }
        else
        {
            _background = Rgb(0xFBFBFB);
            _text = Rgb(0x1A1A1A);
            _index = Rgb(0x6E6E6E);
            _hintColor = Rgb(0x8C8C8C);
            _hover = Rgb(0x000000, 0.05f);
            _border = Rgb(0xD5D5D5);
            _arrow = Rgb(0x4A4A4A);
        }
        _accent = AccentColor(_dark);
        _accentText = Luminance(_accent) > 0.55f ? Rgb(0x000000) : Rgb(0xFFFFFF);
        // 交叉的笔画用橙色，高亮的候选上用黄色（强调色很浅、字是黑的时候用深橙），与 macOS 版一致
        _cross = _dark ? Rgb(0xFFA94D) : Rgb(0xD46B08);
        _crossSelected = Luminance(_accent) > 0.55f ? Rgb(0x8A4B00) : Rgb(0xFFE066);
        _colorCross = TRUE;
    }
    _borderColorRef = ToColorRef(_border);
}

void CCandidateRenderer::Prepare(const HfbhSettings &settings, UINT dpi)
{
    _dpi = dpi ? dpi : 96;
    _vertical = settings.vertical != 0;
    ChooseColors(settings);

    const WCHAR *font = settings.fontName[0] ? settings.fontName : kDefaultFont;
    float size = static_cast<float>(settings.fontSize);
    if (!_textFormat || size != _fontSize || wcscmp(font, _fontName) != 0)
    {
        ReleaseFormats();
        _fontSize = size;
        wcsncpy_s(_fontName, font, _TRUNCATE);
        if (_dwrite)
        {
            _dwrite->CreateTextFormat(_fontName, nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, size, kLocale, &_textFormat);
            // 序号、提示编码用系统界面字体的小一号
            _dwrite->CreateTextFormat(kDefaultFont, nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, roundf(size * 0.75f), kLocale, &_smallFormat);
        }
        for (IDWriteTextFormat *f : { _textFormat, _smallFormat })
        {
            if (f)
            {
                f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            }
        }
    }
}

IDWriteTextLayout *CCandidateRenderer::MakeLayout(const WCHAR *text, UINT32 length, IDWriteTextFormat *format, float *width, float *baseline)
{
    *width = 0;
    *baseline = 0;
    if (!_dwrite || !format)
    {
        return nullptr;
    }
    // 换行、Tab 显示成 ↵ 和空格，候选窗始终一行
    std::wstring shown(text, length);
    for (WCHAR &ch : shown)
    {
        if (ch == L'\n')
        {
            ch = 0x21B5;
        }
        else if (ch == L'\r' || ch == L'\t')
        {
            ch = L' ';
        }
    }
    IDWriteTextLayout *layout = nullptr;
    if (FAILED(_dwrite->CreateTextLayout(shown.c_str(), static_cast<UINT32>(shown.size()), format, 8192.0f, 1024.0f, &layout)))
    {
        return nullptr;
    }
    DWRITE_TEXT_METRICS metrics = {};
    layout->GetMetrics(&metrics);
    *width = metrics.widthIncludingTrailingWhitespace;
    DWRITE_LINE_METRICS line = {};
    UINT32 lines = 0;
    if (SUCCEEDED(layout->GetLineMetrics(&line, 1, &lines)) || lines > 0)
    {
        *baseline = line.baseline;
    }
    return layout;
}

SIZE CCandidateRenderer::Layout(const CandidateView &view)
{
    ReleaseLayouts();
    const float f = _fontSize > 0 ? _fontSize : 16.0f;
    const float padX = roundf(f * 0.45f);
    const float padY = roundf(f * 0.28f);
    const float gapIndex = roundf(f * 0.28f);
    const float gapHint = roundf(f * 0.18f);
    const float spacing = 2.0f;
    const float inset = 4.0f;
    const float arrowW = roundf(f * 1.15f);

    // 行高：取“中”的高度与本页各候选高度的较大者；各候选按同一条基线对齐
    float probeWidth = 0, probeBaseline = 0;
    float lineHeight = f * 1.3f;
    if (IDWriteTextLayout *probe = MakeLayout(L"中", 1, _textFormat, &probeWidth, &probeBaseline))
    {
        DWRITE_TEXT_METRICS m = {};
        probe->GetMetrics(&m);
        lineHeight = m.height;
        probe->Release();
    }
    float baseline = probeBaseline;
    float below = lineHeight - probeBaseline;

    struct Measured { float indexW, textW, hintW; };
    std::vector<Measured> widths;
    for (const CandidateViewItem &item : view.items)
    {
        ItemBox box = {};
        Measured m = {};
        box.index = MakeLayout(item.index, static_cast<UINT32>(wcslen(item.index)), _smallFormat, &m.indexW, &box.indexBaseline);
        box.text = MakeLayout(item.text.c_str(), static_cast<UINT32>(item.text.size()), _textFormat, &m.textW, &box.textBaseline);
        if (!item.hint.empty())
        {
            box.hint = MakeLayout(item.hint.c_str(), static_cast<UINT32>(item.hint.size()), _smallFormat, &m.hintW, &box.hintBaseline);
            box.cross = item.cross;
        }
        if (box.text)
        {
            DWRITE_TEXT_METRICS tm = {};
            box.text->GetMetrics(&tm);
            if (box.textBaseline > baseline) baseline = box.textBaseline;
            if (tm.height - box.textBaseline > below) below = tm.height - box.textBaseline;
        }
        _boxes.push_back(box);
        widths.push_back(m);
    }
    const float itemH = Snap(padY + baseline + below + padY, _dpi);

    float x = inset, y = inset, maxW = 0;
    for (size_t i = 0; i < _boxes.size(); i++)
    {
        const Measured &m = widths[i];
        float w = padX + m.indexW + gapIndex + m.textW + (_boxes[i].hint ? gapHint + m.hintW : 0) + padX;
        w = Snap(w, _dpi);
        if (_vertical)
        {
            _boxes[i].rect = D2D1::RectF(inset, y, inset + w, y + itemH);
            y += itemH + spacing;
            if (w > maxW) maxW = w;
        }
        else
        {
            _boxes[i].rect = D2D1::RectF(x, inset, x + w, inset + itemH);
            x += w + spacing;
        }
    }

    _hasArrows = view.hasPrevious || view.hasNext;
    if (_vertical)
    {
        if (_hasArrows && maxW < arrowW * 2) maxW = arrowW * 2;
        for (ItemBox &box : _boxes)
        {
            box.rect.right = box.rect.left + maxW;   // 竖排时各行等宽，高亮条对齐
        }
        float bottom = _boxes.empty() ? inset : y - spacing;
        if (_hasArrows)
        {
            float footer = Snap(f * 1.2f, _dpi);
            _nextRect = D2D1::RectF(inset + maxW - arrowW, bottom + 2, inset + maxW, bottom + 2 + footer);
            _previousRect = D2D1::RectF(_nextRect.left - arrowW, _nextRect.top, _nextRect.left, _nextRect.bottom);
            bottom = _nextRect.bottom;
        }
        _width = inset + maxW + inset;
        _height = bottom + inset;
    }
    else
    {
        float right = _boxes.empty() ? inset : x - spacing;
        if (_hasArrows)
        {
            _previousRect = D2D1::RectF(right + 4, inset, right + 4 + arrowW, inset + itemH);
            _nextRect = D2D1::RectF(_previousRect.right, inset, _previousRect.right + arrowW, inset + itemH);
            right = _nextRect.right;
        }
        _width = right + inset;
        _height = inset + itemH + inset;
    }
    _textBaseline = padY + baseline;
    _padX = padX;
    _gapIndex = gapIndex;
    _gapHint = gapHint;
    for (size_t i = 0; i < _boxes.size(); i++)
    {
        _boxes[i].indexWidth = widths[i].indexW;
        _boxes[i].textWidth = widths[i].textW;
    }

    SIZE size = { static_cast<LONG>(ceilf(Px(_width))), static_cast<LONG>(ceilf(Px(_height))) };
    return size;
}

void CCandidateRenderer::Paint(HDC dc, const RECT &client, const CandidateView &view, int hover)
{
    if (!_d2d)
    {
        return;
    }
    if (_target && _targetDpi != _dpi)
    {
        SafeRelease(_target);
    }
    if (!_target)
    {
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
            static_cast<float>(_dpi), static_cast<float>(_dpi));
        if (FAILED(_d2d->CreateDCRenderTarget(&props, &_target)))
        {
            return;
        }
        _targetDpi = _dpi;
    }
    if (FAILED(_target->BindDC(dc, &client)))
    {
        return;
    }

    ID2D1SolidColorBrush *brush = nullptr;
    _target->BeginDraw();
    _target->SetTransform(D2D1::Matrix3x2F::Identity());
    _target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_DEFAULT);
    _target->Clear(_background);
    if (SUCCEEDED(_target->CreateSolidColorBrush(_text, &brush)))
    {
        const float radius = 4.0f;
        for (size_t i = 0; i < _boxes.size() && i < view.items.size(); i++)
        {
            const ItemBox &box = _boxes[i];
            BOOL selected = static_cast<int>(i) == view.selected;
            if (selected)
            {
                brush->SetColor(_accent);
                _target->FillRoundedRectangle(D2D1::RoundedRect(box.rect, radius, radius), brush);
            }
            else if (static_cast<int>(i) == hover)
            {
                brush->SetColor(_hover);
                _target->FillRoundedRectangle(D2D1::RoundedRect(box.rect, radius, radius), brush);
            }
            float baselineY = box.rect.top + _textBaseline;
            float x = box.rect.left + _padX;
            if (box.index)
            {
                brush->SetColor(selected ? WithAlpha(_accentText, 0.78f) : _index);
                _target->DrawTextLayout(D2D1::Point2F(x, baselineY - box.indexBaseline), box.index, brush);
            }
            x += box.indexWidth + _gapIndex;
            if (box.text)
            {
                brush->SetColor(selected ? _accentText : _text);
                _target->DrawTextLayout(D2D1::Point2F(x, baselineY - box.textBaseline), box.text, brush);
            }
            x += box.textWidth + _gapHint;
            if (box.hint)
            {
                // 交叉的笔画换色：给这几段设上单独的画刷（每次绘制都重设，画刷属于当前的绘制目标）
                ID2D1SolidColorBrush *crossBrush = nullptr;
                if (_colorCross && !box.cross.empty())
                {
                    _target->CreateSolidColorBrush(selected ? _crossSelected : _cross, &crossBrush);
                }
                for (const auto &range : box.cross)
                {
                    DWRITE_TEXT_RANGE r = { range.first, range.second };
                    box.hint->SetDrawingEffect(crossBrush, r);
                }
                brush->SetColor(selected ? WithAlpha(_accentText, 0.72f) : _hintColor);
                _target->DrawTextLayout(D2D1::Point2F(x, baselineY - box.hintBaseline), box.hint, brush);
                SafeRelease(crossBrush);
            }
        }

        if (_hasArrows)
        {
            ID2D1StrokeStyle *round = nullptr;
            _d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                                D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0, &round);
            const float c = roundf(_fontSize * 0.25f);
            const float stroke = _fontSize / 12.0f;
            for (int k = 0; k < 2; k++)
            {
                const D2D1_RECT_F &r = k == 0 ? _previousRect : _nextRect;
                BOOL enabled = k == 0 ? view.hasPrevious : view.hasNext;
                int id = k == 0 ? CANDIDATE_HIT_PREVIOUS : CANDIDATE_HIT_NEXT;
                if (enabled && hover == id)
                {
                    brush->SetColor(_hover);
                    _target->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), brush);
                }
                brush->SetColor(enabled ? _arrow : WithAlpha(_arrow, 0.28f));
                float cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
                float d = k == 0 ? -1.0f : 1.0f;   // 往前、往后
                D2D1_POINT_2F a, b, e;
                if (_vertical)
                {
                    a = D2D1::Point2F(cx - c, cy - d * c * 0.5f);
                    b = D2D1::Point2F(cx, cy + d * c * 0.5f);
                    e = D2D1::Point2F(cx + c, cy - d * c * 0.5f);
                }
                else
                {
                    a = D2D1::Point2F(cx - d * c * 0.5f, cy - c);
                    b = D2D1::Point2F(cx + d * c * 0.5f, cy);
                    e = D2D1::Point2F(cx - d * c * 0.5f, cy + c);
                }
                _target->DrawLine(a, b, brush, stroke, round);
                _target->DrawLine(b, e, brush, stroke, round);
            }
            SafeRelease(round);
        }

        if (_drawBorder)
        {
            // Windows 10 没有系统画的圆角边框，自己画一圈细线
            float half = Dip(0.5f);
            brush->SetColor(_border);
            _target->DrawRectangle(D2D1::RectF(half, half, Dip(static_cast<float>(client.right - client.left)) - half,
                                               Dip(static_cast<float>(client.bottom - client.top)) - half), brush, Dip(1.0f));
        }
        brush->Release();
    }
    if (_target->EndDraw() == D2DERR_RECREATE_TARGET)
    {
        SafeRelease(_target);
    }
}

int CCandidateRenderer::HitTest(POINT pt) const
{
    D2D1_POINT_2F p = D2D1::Point2F(Dip(static_cast<float>(pt.x)), Dip(static_cast<float>(pt.y)));
    auto inside = [&p](const D2D1_RECT_F &r) { return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom; };
    for (size_t i = 0; i < _boxes.size(); i++)
    {
        if (inside(_boxes[i].rect))
        {
            return static_cast<int>(i);
        }
    }
    if (_hasArrows)
    {
        if (inside(_previousRect)) return CANDIDATE_HIT_PREVIOUS;
        if (inside(_nextRect)) return CANDIDATE_HIT_NEXT;
    }
    return CANDIDATE_HIT_NONE;
}
