// 候选窗的排版与绘制（Direct2D、DirectWrite），照搬海峰五笔，样式仿照 Windows 11 自带的拼音、五笔：
// 每个候选前有小号序号，高亮的候选用系统强调色底色标出，末尾是翻页箭头；跟随系统深浅色。
// 海峰笔画：候选后面用浅色小字写提示（还没打的笔画，或这个字的全息码），交叉的笔画可以换一种颜色。本文件不依赖 TSF。

#pragma once

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>

#include <string>
#include <utility>
#include <vector>

#include "HfbhSettings.h"

struct CandidateViewItem
{
    std::wstring text;
    std::wstring hint;                               // 提示：笔形，交叉的加“+”，省略号和末笔也在里面；没有时为空
    std::vector<std::pair<UINT32, UINT32>> cross;    // 提示里要换色的段（起点、长度）：交叉的笔画
    WCHAR index[4] = {};                             // 序号，如 L"1"
};

struct CandidateView
{
    std::vector<CandidateViewItem> items;   // 本页候选
    int selected = -1;                      // 本页内高亮的序号
    BOOL hasPrevious = FALSE;
    BOOL hasNext = FALSE;
};

enum CandidateHit
{
    CANDIDATE_HIT_NONE = -1,
    CANDIDATE_HIT_PREVIOUS = -2,
    CANDIDATE_HIT_NEXT = -3,
};

class CCandidateRenderer
{
public:
    CCandidateRenderer();
    ~CCandidateRenderer();

    // 按设置和窗口所在显示器的 DPI 准备字体、颜色。每次排版前调用。
    void Prepare(const HfbhSettings &settings, UINT dpi);

    // 排版本页候选，返回窗口大小（物理像素）。
    SIZE Layout(const CandidateView &view);

    // 画到 BeginPaint 得到的 DC 上。hover 为鼠标所在处（CandidateHit 或本页序号）。
    void Paint(HDC dc, const RECT &client, const CandidateView &view, int hover);

    // 客户区坐标（物理像素）→ 本页序号或 CandidateHit。
    int HitTest(POINT pt) const;

    // Windows 10 没有系统画的圆角边框，由这里画细线；Windows 11 由系统画。
    void SetDrawBorder(BOOL draw) { _drawBorder = draw; }

    BOOL IsDark() const { return _dark; }
    COLORREF BorderColor() const { return _borderColorRef; }

private:
    struct ItemBox
    {
        D2D1_RECT_F rect;
        IDWriteTextLayout *index;
        IDWriteTextLayout *text;
        IDWriteTextLayout *hint;
        float indexBaseline, textBaseline, hintBaseline;
        float indexWidth, textWidth;
        std::vector<std::pair<UINT32, UINT32>> cross;
    };

    void ReleaseLayouts();
    void ReleaseFormats();
    IDWriteTextLayout *MakeLayout(const WCHAR *text, UINT32 length, IDWriteTextFormat *format, float *width, float *baseline);
    void ChooseColors(const HfbhSettings &settings);
    float Px(float dip) const { return dip * _dpi / 96.0f; }
    float Dip(float px) const { return px * 96.0f / _dpi; }

    ID2D1Factory *_d2d;
    IDWriteFactory *_dwrite;
    ID2D1DCRenderTarget *_target;
    UINT _targetDpi;

    IDWriteTextFormat *_textFormat;
    IDWriteTextFormat *_smallFormat;
    float _fontSize;
    WCHAR _fontName[LF_FACESIZE];
    BOOL _vertical;
    UINT _dpi;

    std::vector<ItemBox> _boxes;
    D2D1_RECT_F _previousRect;
    D2D1_RECT_F _nextRect;
    BOOL _hasArrows;
    float _width, _height;
    float _textBaseline, _padX, _gapIndex, _gapHint;

    BOOL _dark;
    BOOL _highContrast;
    BOOL _drawBorder;
    D2D1_COLOR_F _background, _text, _index, _hintColor, _hover, _border, _accent, _accentText, _arrow;
    D2D1_COLOR_F _cross, _crossSelected;   // 提示里交叉的笔画
    BOOL _colorCross;
    COLORREF _borderColorRef;
};
