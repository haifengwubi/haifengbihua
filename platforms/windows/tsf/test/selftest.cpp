// 海峰笔画 Windows 自检（构建时在 GitHub Actions 里运行，不随安装包发布）。照搬海峰五笔的自检程序，项目换成：
//   从安装目录读入两张码表（与输入法 DLL 同一套代码），核对行数、字数；打一个键试一下候选和提示；
//   调频记录（按字记，记、并入汇总、清空）；设置的默认值和越界；
//   候选窗的排版与绘制——把几种样式画成 BMP 图片，供核对外观（提示里交叉的笔画换色）。
// 查码规则和检验用例另由 hfbh-coretest（core/CoreSelfTest.cpp）核对。
// 用法：hfbh-selftest.exe 图片输出目录
// 运行前要把 stroke-haifeng5.tsv、stroke-haifeng10.tsv 放在本程序所在目录或上一级目录。

#include <windows.h>
#include <stdio.h>

#include <string>
#include <unordered_map>
#include <vector>

#include "../CandidateRenderer.h"
#include "../HfbhData.h"
#include "../HfbhEngine.h"
#include "../HfbhSettings.h"

static int g_failures = 0;

static void Check(bool ok, const char *what)
{
    printf("%s %s\n", ok ? "[通过]" : "[失败]", what);
    if (!ok)
    {
        g_failures++;
    }
}

static std::string U8(const std::wstring &s)
{
    return Hfbh::WideToUtf8(s.c_str(), s.size());
}

static bool SaveBitmap(const std::wstring &path, int width, int height, const void *bits)
{
    BITMAPFILEHEADER file = {};
    BITMAPINFOHEADER info = {};
    info.biSize = sizeof(info);
    info.biWidth = width;
    info.biHeight = -height;   // 自上而下
    info.biPlanes = 1;
    info.biBitCount = 32;
    info.biCompression = BI_RGB;
    DWORD imageSize = static_cast<DWORD>(width) * height * 4;
    file.bfType = 0x4D42;
    file.bfOffBits = sizeof(file) + sizeof(info);
    file.bfSize = file.bfOffBits + imageSize;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    DWORD written = 0;
    bool ok = WriteFile(h, &file, sizeof(file), &written, nullptr) && WriteFile(h, &info, sizeof(info), &written, nullptr)
           && WriteFile(h, bits, imageSize, &written, nullptr);
    CloseHandle(h);
    return ok;
}

// 打字规则给出的本页候选换成候选窗的条目（与输入法 KeyHandler.cpp 里的写法相同）
static std::vector<CandidateViewItem> ViewItems(const std::vector<hfbh::PanelItem> &items)
{
    std::vector<CandidateViewItem> out;
    for (const hfbh::PanelItem &item : items)
    {
        CandidateViewItem v;
        v.text = Hfbh::ToWide(item.text);
        v.hint = Hfbh::ToWide(item.HintText());
        out.push_back(v);
    }
    return out;
}

static void RenderShot(const std::wstring &dir, const WCHAR *name, HfbhSettings settings, UINT dpi,
                       std::vector<CandidateViewItem> items, int selected, BOOL prev, BOOL next, int hover)
{
    CCandidateRenderer renderer;
    renderer.Prepare(settings, dpi);
    renderer.SetDrawBorder(TRUE);
    CandidateView view;
    for (size_t i = 0; i < items.size(); i++)
    {
        swprintf_s(items[i].index, L"%u", static_cast<unsigned>((i + 1) % 10));
        view.items.push_back(items[i]);
    }
    view.selected = selected;
    view.hasPrevious = prev;
    view.hasNext = next;
    SIZE size = renderer.Layout(view);
    char what[200];
    sprintf_s(what, "候选窗排版 %ls：%ld×%ld", name, size.cx, size.cy);
    Check(size.cx > 20 && size.cy > 10, what);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = size.cx;
    bmi.bmiHeader.biHeight = -size.cy;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    HGDIOBJ old = SelectObject(dc, bitmap);
    RECT client = { 0, 0, size.cx, size.cy };
    renderer.Paint(dc, client, view, hover);
    GdiFlush();

    // 点选：每个候选的中心都命中它自己
    bool hitOK = true;
    for (int x = 0; x < size.cx; x += 2)
    {
        for (int y = 0; y < size.cy; y += 2)
        {
            POINT pt = { x, y };
            if (renderer.HitTest(pt) >= static_cast<int>(items.size()))
            {
                hitOK = false;
            }
        }
    }
    sprintf_s(what, "候选窗点选 %ls", name);
    Check(hitOK, what);

    std::wstring path = dir + L"\\" + name + L".bmp";
    sprintf_s(what, "保存图片 %ls", path.c_str());
    Check(SaveBitmap(path, size.cx, size.cy, bits), what);
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

int wmain(int argc, wchar_t **argv)
{
    SetConsoleOutputCP(CP_UTF8);
    std::wstring dir = argc > 1 ? argv[1] : L".";
    CreateDirectoryW(dir.c_str(), nullptr);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // 码表：与输入法同一套读法（安装目录里的 tsv）
    ULONGLONG t0 = GetTickCount64();
    hfbh::StrokeTable &t5 = Hfbh::Tables().Table(hfbh::StrokeSystem::Simplified);
    ULONGLONG t1 = GetTickCount64();
    hfbh::StrokeTable &t10 = Hfbh::Tables().Table(hfbh::StrokeSystem::Holographic);
    ULONGLONG t2 = GetTickCount64();
    char what[200];
    sprintf_s(what, "读入两张码表：简化码 %zu 行（%llu 毫秒），全息码 %zu 行（%llu 毫秒）", t5.LineCount(), t1 - t0, t10.LineCount(), t2 - t1);
    Check(t5.LineCount() == 221573 && t10.LineCount() == 225373, what);
    sprintf_s(what, "两张表各 %zu、%zu 个字符，部首、笔画和符号各 %zu、%zu 个", t5.CharCount(), t10.CharCount(), t5.LateCount(), t10.LateCount());
    Check(t5.CharCount() == 102379 && t10.CharCount() == 102379 && t5.LateCount() == 381 && t10.LateCount() == 381, what);

    // 打字规则：每页 9 个，简化码按 G H、全息码按 H（规格第八节）
    {
        hfbh::StrokeEngine engine(Hfbh::Tables(), nullptr);
        engine.config.system = hfbh::StrokeSystem::Simplified;
        engine.config.adjustFrequency = false;
        hfbh::EngineKey g{ hfbh::KeyKind::Letter, U'g', 0 }, h{ hfbh::KeyKind::Letter, U'h', 0 };
        ULONGLONG start = GetTickCount64();
        engine.Handle(g);
        ULONGLONG first = GetTickCount64() - start;
        engine.Handle(h);
        std::wstring page, hint;
        for (const auto &item : engine.PageItems())
        {
            page += Hfbh::ToWide(item.text) + L" ";
        }
        std::vector<CandidateViewItem> view = ViewItems(engine.PageItems());
        for (const auto &v : view)
        {
            if (v.text == L"地") hint = v.hint;
        }
        sprintf_s(what, "简化码 G H：%s（打 G 用时 %llu 毫秒）；“地”旁边写“%s”", U8(page).c_str(), first, U8(hint).c_str());
        Check(page == L"十 丁 丅 𬂛 𬺰 𠃎 地 要 去 " && hint == L"一乙丨乙", what);
        Check(Hfbh::ToWide(engine.Preedit()) == L"一丨", "简化码 G H：预编辑区“一丨”");
    }

    // 调频记录：按字记，记两次、并入汇总、清空
    {
        Hfbh::FrequencyReset();
        std::unordered_map<char32_t, int> counts;
        ULONGLONG generation = 0;
        Hfbh::FrequencySnapshot(&counts, &generation);
        Check(counts.empty(), "清空后没有调频记录");
        Hfbh::FrequencyRecord(U'頔');
        Hfbh::FrequencyRecord(U'頔');
        Hfbh::FrequencyRecord(0x20000);
        bool changed = Hfbh::FrequencySnapshot(&counts, &generation) != FALSE;
        Check(changed && counts[U'頔'] == 2 && counts[0x20000] == 1, "调频记录：“頔”两次，扩展 B 区的字一次");
        Check(!Hfbh::FrequencySnapshot(&counts, &generation), "调频记录没有新变化时不重给");
        for (int i = 0; i < 70000; i++)
        {
            Hfbh::FrequencyRecord(U'字');   // 流水满 256 KB 时并入汇总
        }
        Hfbh::FrequencySnapshot(&counts, &generation);
        Check(counts[U'字'] == 70000 && counts[U'頔'] == 2, "调频记录并入汇总后次数不变");
        Check(Hfbh::FrequencyReset() != FALSE, "清空调频记录");
        Hfbh::FrequencySnapshot(&counts, &generation);
        Check(counts.empty(), "清空以后再取，没有记录");
    }

    // 设置
    HfbhSettings defaults;
    HfbhSettingsDefaults(&defaults);
    Check(defaults.system == HFBH_SYSTEM_SIMPLIFIED && defaults.layout == HFBH_LAYOUT_LETTERS && defaults.adjustFrequency == 1
          && defaults.noCandidateBeep == 0 && defaults.pageSize == 9 && defaults.vertical == 1
          && defaults.fontSize == 16 && defaults.switchKey == HFBH_SWITCH_SHIFT && defaults.switchCommitsCode == 1
          && defaults.halfWidthPunctuation == 0,
          "设置默认值（简化码、字母键位、调频、竖排、每页 9 个）");
    Check(!HfbhSettingsSetDWORD(HFBH_S_PAGESIZE, 12), "每页个数越界不写");
    Check(!HfbhSettingsSetDWORD(HFBH_S_FONTSIZE, 17), "字号不在可选值里不写");

    // 候选窗外观：简化码的提示（只有五画）、全息码的提示（交叉的带“+”，六码带省略号）、横排、深色、高 DPI、生僻字
    HfbhSettings light = defaults;
    light.theme = HFBH_THEME_LIGHT;
    HfbhSettings dark = defaults;
    dark.theme = HFBH_THEME_DARK;
    HfbhSettings horizontal = light;
    horizontal.vertical = 0;
    HfbhSettings big = light;
    big.fontSize = 22;
    std::vector<CandidateViewItem> five, ten;
    {
        hfbh::StrokeEngine engine(Hfbh::Tables(), nullptr);
        engine.config.system = hfbh::StrokeSystem::Simplified;
        engine.config.adjustFrequency = false;
        engine.Handle(hfbh::EngineKey{ hfbh::KeyKind::Letter, U'g', 0 });
        engine.Handle(hfbh::EngineKey{ hfbh::KeyKind::Letter, U'h', 0 });
        five = ViewItems(engine.PageItems());
        bool plus = false;
        for (const auto &v : five) plus = plus || v.hint.find(L'+') != std::wstring::npos;
        Check(!plus, "简化码 G H：提示里没有“+”");
    }
    {
        hfbh::StrokeEngine engine(Hfbh::Tables(), nullptr);
        engine.config.system = hfbh::StrokeSystem::Holographic;
        engine.config.adjustFrequency = false;
        engine.Handle(hfbh::EngineKey{ hfbh::KeyKind::Letter, U'h', 0 });
        ten = ViewItems(engine.PageItems());
        std::wstring shi;
        for (const auto &v : ten)
        {
            if (v.text == L"是") shi = v.hint;
        }
        sprintf_s(what, "全息码 H：“是”旁边写“%s”", U8(shi).c_str());
        Check(shi == L"乙一一一…丶", what);
    }
    std::vector<CandidateViewItem> rare(3);
    rare[0].text = L"\xD840\xDC00";
    rare[1].text = L"\xD86E\xDC34";
    rare[2].text = L"龘";
    RenderShot(dir, L"five_vertical_light", light, 96, five, 0, FALSE, TRUE, -1);
    RenderShot(dir, L"five_vertical_dark", dark, 96, five, 3, TRUE, TRUE, 5);
    RenderShot(dir, L"ten_vertical_light", light, 96, ten, 0, FALSE, TRUE, -1);
    RenderShot(dir, L"ten_horizontal_light", horizontal, 96, ten, 1, TRUE, TRUE, -1);
    RenderShot(dir, L"five_vertical_150", light, 144, five, 0, FALSE, TRUE, -1);
    RenderShot(dir, L"rare_big", big, 96, rare, 0, FALSE, FALSE, -1);

    CoUninitialize();
    printf("%s：%d 项失败\n", g_failures ? "自检未通过" : "自检通过", g_failures);
    return g_failures ? 1 : 0;
}
