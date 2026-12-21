// 海峰笔画设置程序（hfbh-settings.exe）：外观、笔画、输入三页，与 macOS 版的选项一致。照搬海峰五笔的设置程序。
// 按“确定”或“应用”时只写入改动过的项；正在使用的输入法在一秒内按新设置工作。

#include <windows.h>
#include <commctrl.h>
#include <prsht.h>
#include <shellapi.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "../HfbhSettings.h"
#include "../HfbhData.h"
#include "settings_resource.h"
#include "hfbh_version.h"

namespace
{
    const WCHAR kTitle[] = L"海峰笔画设置";
    const WCHAR kDefaultFontLabel[] = L"默认（微软雅黑）";

    HINSTANCE g_instance;
    HfbhSettings g_saved;          // 已存的设置；“应用”后随之更新
    std::vector<std::wstring> g_fonts;

    // ---------------------------------------------------------------- 组合框

    void FillCombo(HWND dlg, int id, std::initializer_list<LPCWSTR> items, int selected)
    {
        HWND combo = GetDlgItem(dlg, id);
        for (LPCWSTR item : items)
        {
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
        }
        SendMessageW(combo, CB_SETCURSEL, selected, 0);
    }

    int ComboIndex(HWND dlg, int id)
    {
        LRESULT r = SendDlgItemMessageW(dlg, id, CB_GETCURSEL, 0, 0);
        return r == CB_ERR ? 0 : static_cast<int>(r);
    }

    BOOL Checked(HWND dlg, int id)
    {
        return IsDlgButtonChecked(dlg, id) == BST_CHECKED;
    }

    void Check(HWND dlg, int id, DWORD on)
    {
        CheckDlgButton(dlg, id, on ? BST_CHECKED : BST_UNCHECKED);
    }

    int CALLBACK CollectFont(const LOGFONTW *lf, const TEXTMETRICW *, DWORD, LPARAM param)
    {
        auto *names = reinterpret_cast<std::set<std::wstring> *>(param);
        if (lf->lfFaceName[0] && lf->lfFaceName[0] != L'@')
        {
            names->insert(lf->lfFaceName);
        }
        return 1;
    }

    void LoadFontNames()
    {
        std::set<std::wstring> names;
        HDC dc = GetDC(nullptr);
        LOGFONTW lf = {};
        lf.lfCharSet = DEFAULT_CHARSET;
        EnumFontFamiliesExW(dc, &lf, reinterpret_cast<FONTENUMPROCW>(CollectFont), reinterpret_cast<LPARAM>(&names), 0);
        ReleaseDC(nullptr, dc);
        g_fonts.assign(names.begin(), names.end());
        std::sort(g_fonts.begin(), g_fonts.end(), [](const std::wstring &a, const std::wstring &b)
        {
            return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, a.c_str(), -1, b.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN;
        });
    }

    // ---------------------------------------------------------------- 各页

    void InitAppearance(HWND dlg)
    {
        FillCombo(dlg, IDC_ORIENTATION, { L"水平", L"垂直" }, g_saved.vertical ? 1 : 0);

        HWND font = GetDlgItem(dlg, IDC_FONT);
        SendMessageW(font, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kDefaultFontLabel));
        int selected = 0;
        for (size_t i = 0; i < g_fonts.size(); i++)
        {
            SendMessageW(font, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(g_fonts[i].c_str()));
            if (g_saved.fontName[0] && _wcsicmp(g_fonts[i].c_str(), g_saved.fontName) == 0)
            {
                selected = static_cast<int>(i) + 1;
            }
        }
        if (g_saved.fontName[0] && selected == 0)
        {
            // 设置里的字体已经卸了：照样列出来，免得一打开设置就被改掉
            g_fonts.push_back(g_saved.fontName);
            SendMessageW(font, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(g_saved.fontName));
            selected = static_cast<int>(g_fonts.size());
        }
        SendMessageW(font, CB_SETCURSEL, selected, 0);

        HWND size = GetDlgItem(dlg, IDC_FONTSIZE);
        for (UINT i = 0; i < HfbhFontSizeCount; i++)
        {
            WCHAR text[8];
            wsprintfW(text, L"%u", HfbhFontSizes[i]);
            SendMessageW(size, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text));
            if (HfbhFontSizes[i] == g_saved.fontSize)
            {
                SendMessageW(size, CB_SETCURSEL, i, 0);
            }
        }
        HWND page = GetDlgItem(dlg, IDC_PAGESIZE);
        for (DWORD n = HFBH_PAGESIZE_MIN; n <= HFBH_PAGESIZE_MAX; n++)
        {
            WCHAR text[8];
            wsprintfW(text, L"%u", n);
            SendMessageW(page, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text));
        }
        SendMessageW(page, CB_SETCURSEL, g_saved.pageSize - HFBH_PAGESIZE_MIN, 0);
        FillCombo(dlg, IDC_THEME, { L"跟随系统", L"浅色", L"深色" }, static_cast<int>(g_saved.theme));
    }

    void ApplyAppearance(HWND dlg)
    {
        DWORD vertical = ComboIndex(dlg, IDC_ORIENTATION) == 1 ? 1 : 0;
        if (vertical != g_saved.vertical && HfbhSettingsSetDWORD(HFBH_S_VERTICAL, vertical)) g_saved.vertical = vertical;

        int font = ComboIndex(dlg, IDC_FONT);
        std::wstring name = font > 0 && static_cast<size_t>(font) <= g_fonts.size() ? g_fonts[font - 1] : std::wstring();
        if (_wcsicmp(name.c_str(), g_saved.fontName) != 0 && HfbhSettingsSetString(HFBH_S_FONTNAME, name.c_str()))
        {
            wcsncpy_s(g_saved.fontName, name.c_str(), _TRUNCATE);
        }

        int sizeIndex = ComboIndex(dlg, IDC_FONTSIZE);
        DWORD size = HfbhFontSizes[std::min<UINT>(static_cast<UINT>(sizeIndex), HfbhFontSizeCount - 1)];
        if (size != g_saved.fontSize && HfbhSettingsSetDWORD(HFBH_S_FONTSIZE, size)) g_saved.fontSize = size;

        DWORD page = HFBH_PAGESIZE_MIN + static_cast<DWORD>(ComboIndex(dlg, IDC_PAGESIZE));
        if (page != g_saved.pageSize && HfbhSettingsSetDWORD(HFBH_S_PAGESIZE, page)) g_saved.pageSize = page;

        DWORD theme = static_cast<DWORD>(ComboIndex(dlg, IDC_THEME));
        if (theme != g_saved.theme && HfbhSettingsSetDWORD(HFBH_S_THEME, theme)) g_saved.theme = theme;
    }

    void InitStroke(HWND dlg)
    {
        FillCombo(dlg, IDC_SYSTEM, { L"简化码（横竖撇点折五类）", L"全息码（另分相交的五类）" }, g_saved.system == HFBH_SYSTEM_HOLOGRAPHIC ? 1 : 0);
        FillCombo(dlg, IDC_LAYOUT, { L"字母", L"主键盘数字行" }, g_saved.layout == HFBH_LAYOUT_DIGITS ? 1 : 0);
        Check(dlg, IDC_SHOWHOLO, g_saved.showHolographic);
        Check(dlg, IDC_BEEP, g_saved.noCandidateBeep);
        Check(dlg, IDC_ADJUSTFREQ, g_saved.adjustFrequency);
        WCHAR about[160];
        wsprintfW(about, L"海峰笔画 %S　<a href=\"%s\">okuc.net/haifengbihua</a>", HFBH_VERSION_STR, Hfbh::kHomepage);
        SetDlgItemTextW(dlg, IDC_ABOUT, about);
    }

    void SaveIfChanged(LPCWSTR name, DWORD value, DWORD *saved)
    {
        if (value != *saved && HfbhSettingsSetDWORD(name, value))
        {
            *saved = value;
        }
    }

    void ApplyStroke(HWND dlg)
    {
        SaveIfChanged(HFBH_S_SYSTEM, ComboIndex(dlg, IDC_SYSTEM) == 1 ? HFBH_SYSTEM_HOLOGRAPHIC : HFBH_SYSTEM_SIMPLIFIED, &g_saved.system);
        SaveIfChanged(HFBH_S_LAYOUT, ComboIndex(dlg, IDC_LAYOUT) == 1 ? HFBH_LAYOUT_DIGITS : HFBH_LAYOUT_LETTERS, &g_saved.layout);
        SaveIfChanged(HFBH_S_SHOWHOLO, Checked(dlg, IDC_SHOWHOLO), &g_saved.showHolographic);
        SaveIfChanged(HFBH_S_BEEP, Checked(dlg, IDC_BEEP), &g_saved.noCandidateBeep);
        SaveIfChanged(HFBH_S_ADJUSTFREQ, Checked(dlg, IDC_ADJUSTFREQ), &g_saved.adjustFrequency);
    }

    void InitInput(HWND dlg)
    {
        FillCombo(dlg, IDC_SWITCHKEY, { L"单按 Shift", L"单按 Ctrl", L"不用" }, static_cast<int>(g_saved.switchKey));
        FillCombo(dlg, IDC_SWITCHCODE, { L"作为英文字母上屏", L"清除" }, g_saved.switchCommitsCode ? 0 : 1);
        Check(dlg, IDC_HALFPUNCT, g_saved.halfWidthPunctuation);
    }

    void ApplyInput(HWND dlg)
    {
        SaveIfChanged(HFBH_S_SWITCHKEY, static_cast<DWORD>(ComboIndex(dlg, IDC_SWITCHKEY)), &g_saved.switchKey);
        SaveIfChanged(HFBH_S_SWITCHCOMMIT, ComboIndex(dlg, IDC_SWITCHCODE) == 0 ? 1 : 0, &g_saved.switchCommitsCode);
        SaveIfChanged(HFBH_S_HALFPUNCT, Checked(dlg, IDC_HALFPUNCT), &g_saved.halfWidthPunctuation);
    }

    struct PageDef
    {
        int dialog;
        void (*init)(HWND);
        void (*apply)(HWND);
    };

    const PageDef kPages[] =
    {
        { IDD_PAGE_APPEARANCE, InitAppearance, ApplyAppearance },
        { IDD_PAGE_STROKE, InitStroke, ApplyStroke },
        { IDD_PAGE_INPUT, InitInput, ApplyInput },
    };

    INT_PTR CALLBACK PageProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_INITDIALOG:
            {
                const PROPSHEETPAGEW *psp = reinterpret_cast<const PROPSHEETPAGEW *>(lParam);
                SetWindowLongPtrW(dlg, DWLP_USER, psp->lParam);
                kPages[psp->lParam].init(dlg);
            }
            return TRUE;

        case WM_COMMAND:
            {
                int id = LOWORD(wParam);
                int code = HIWORD(wParam);
                if (id == IDC_CLEARFREQ && code == BN_CLICKED)
                {
                    if (MessageBoxW(dlg, L"清空后，候选恢复码表原来的先后。确定要清空调频记录吗？", kTitle,
                                    MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES)
                    {
                        MessageBoxW(dlg, Hfbh::FrequencyReset() ? L"调频记录已清空。" : L"有的记录文件删不掉，请关掉正在打字的程序后再试。",
                                    kTitle, MB_OK | MB_ICONINFORMATION);
                    }
                    return TRUE;
                }
                if ((code == BN_CLICKED && id != IDC_CLEARFREQ) || code == CBN_SELCHANGE)
                {
                    PropSheet_Changed(GetParent(dlg), dlg);
                }
            }
            break;

        case WM_NOTIFY:
            {
                const NMHDR *hdr = reinterpret_cast<const NMHDR *>(lParam);
                if (hdr->code == PSN_APPLY)
                {
                    kPages[GetWindowLongPtrW(dlg, DWLP_USER)].apply(dlg);
                    SetWindowLongPtrW(dlg, DWLP_MSGRESULT, PSNRET_NOERROR);
                    return TRUE;
                }
                if (hdr->idFrom == IDC_ABOUT && (hdr->code == NM_CLICK || hdr->code == NM_RETURN))
                {
                    Hfbh::OpenHomepage();
                    return TRUE;
                }
            }
            break;
        }
        return FALSE;
    }

    int CALLBACK SheetCallback(HWND sheet, UINT msg, LPARAM)
    {
        if (msg == PSCB_INITIALIZED)
        {
            // 任务栏上显示海峰笔画的图标
            HICON icon = LoadIconW(g_instance, MAKEINTRESOURCEW(IDI_APP));
            SendMessageW(sheet, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
            SendMessageW(sheet, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
        }
        return 0;
    }
}

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int)
{
    // 已经开着就切到前面
    HANDLE single = CreateMutexW(nullptr, TRUE, L"Local\\HaifengBihua.Settings");
    if (single && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        HWND existing = FindWindowW(nullptr, kTitle);
        if (existing)
        {
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        return 0;
    }

    g_instance = instance;
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_WIN95_CLASSES | ICC_LINK_CLASS | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    HfbhSettingsLoad(&g_saved);
    LoadFontNames();

    PROPSHEETPAGEW pages[ARRAYSIZE(kPages)] = {};
    for (int i = 0; i < ARRAYSIZE(kPages); i++)
    {
        pages[i].dwSize = sizeof(PROPSHEETPAGEW);
        pages[i].hInstance = instance;
        pages[i].pszTemplate = MAKEINTRESOURCEW(kPages[i].dialog);
        pages[i].pfnDlgProc = PageProc;
        pages[i].lParam = i;
    }
    PROPSHEETHEADERW header = {};
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_PROPSHEETPAGE | PSH_NOCONTEXTHELP | PSH_USECALLBACK | PSH_USEICONID;
    header.hInstance = instance;
    header.pszIcon = MAKEINTRESOURCEW(IDI_APP);
    header.pszCaption = kTitle;
    header.nPages = ARRAYSIZE(pages);
    header.ppsp = pages;
    header.pfnCallback = SheetCallback;
    PropertySheetW(&header);

    CoUninitialize();
    if (single)
    {
        CloseHandle(single);
    }
    return 0;
}
