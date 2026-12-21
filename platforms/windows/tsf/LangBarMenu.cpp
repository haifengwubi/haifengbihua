// 语言栏右键菜单，见 LangBarMenu.h。照搬海峰五笔，去掉“编辑自定义短语”。
// 菜单在输入法所在程序的界面线程里弹出：主人窗口用该线程当前的焦点窗口，没有时临时建一个隐藏窗口。

#include "Private.h"
#include "Globals.h"
#include "Compartment.h"
#include "LangBarMenu.h"
#include "HfbhSettings.h"
#include "HfbhData.h"
#include "hfbh_version.h"

namespace
{
    enum : UINT
    {
        ID_CHINESE = 1,
        ID_FULLWIDTH,
        ID_CHINESE_PUNCTUATION,
        ID_SETTINGS,
        ID_HOMEPAGE,
    };

    HWND OwnerWindow(BOOL *pTemporary)
    {
        *pTemporary = FALSE;
        HWND owner = GetFocus();
        if (!owner)
        {
            owner = GetForegroundWindow();
            if (owner && GetWindowThreadProcessId(owner, nullptr) != GetCurrentThreadId())
            {
                owner = nullptr;
            }
        }
        if (!owner)
        {
            owner = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0,
                                    nullptr, nullptr, Global::dllInstanceHandle, nullptr);
            *pTemporary = owner != nullptr;
        }
        return owner;
    }
}

void HfbhShowLanguageBarMenu(_In_ ITfThreadMgr *pThreadMgr, TfClientId tfClientId, POINT pt)
{
    HfbhSettings settings;
    HfbhSettingsGet(&settings);

    BOOL isOpen = FALSE;
    CCompartment compartmentOpen(pThreadMgr, tfClientId, GUID_COMPARTMENT_KEYBOARD_OPENCLOSE);
    compartmentOpen._GetCompartmentBOOL(isOpen);
    BOOL isFullWidth = FALSE;
    CCompartment compartmentFullWidth(pThreadMgr, tfClientId, Global::SampleIMEGuidCompartmentDoubleSingleByte);
    compartmentFullWidth._GetCompartmentBOOL(isFullWidth);

    LPCWSTR chineseLabel = settings.switchKey == HFBH_SWITCH_SHIFT ? L"中文输入\tShift"
                         : settings.switchKey == HFBH_SWITCH_CONTROL ? L"中文输入\tCtrl" : L"中文输入";
    WCHAR title[64];
    StringCchPrintfW(title, ARRAYSIZE(title), L"海峰笔画 %S", HFBH_VERSION_STR);

    HMENU menu = CreatePopupMenu();
    if (!menu)
    {
        return;
    }
    AppendMenuW(menu, MF_STRING | (isOpen ? MF_CHECKED : 0), ID_CHINESE, chineseLabel);
    AppendMenuW(menu, MF_STRING | (isFullWidth ? MF_CHECKED : 0), ID_FULLWIDTH, L"全角字符\tShift+空格");
    AppendMenuW(menu, MF_STRING | (settings.halfWidthPunctuation ? 0 : MF_CHECKED), ID_CHINESE_PUNCTUATION, L"中文标点\tCtrl+.");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_SETTINGS, L"海峰笔画设置…");
    AppendMenuW(menu, MF_STRING, ID_HOMEPAGE, L"打开主页");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, title);

    BOOL temporary = FALSE;
    HWND owner = OwnerWindow(&temporary);
    UINT command = 0;
    if (owner)
    {
        if (temporary)
        {
            SetForegroundWindow(owner);
        }
        command = static_cast<UINT>(TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN,
                                                     pt.x, pt.y, owner, nullptr));
        PostMessageW(owner, WM_NULL, 0, 0);
        if (temporary)
        {
            DestroyWindow(owner);
        }
    }
    DestroyMenu(menu);

    switch (command)
    {
    case ID_CHINESE:
        compartmentOpen._SetCompartmentBOOL(isOpen ? FALSE : TRUE);
        break;
    case ID_FULLWIDTH:
        compartmentFullWidth._SetCompartmentBOOL(isFullWidth ? FALSE : TRUE);
        break;
    case ID_CHINESE_PUNCTUATION:
        {
            BOOL chinese = settings.halfWidthPunctuation ? TRUE : FALSE;   // 切换后的状态
            HfbhSettingsSetDWORD(HFBH_S_HALFPUNCT, chinese ? 0 : 1);
            CCompartment compartmentPunctuation(pThreadMgr, tfClientId, Global::SampleIMEGuidCompartmentPunctuation);
            compartmentPunctuation._SetCompartmentBOOL(chinese);
        }
        break;
    case ID_SETTINGS:
        Hfbh::LaunchSettings();
        break;
    case ID_HOMEPAGE:
        Hfbh::OpenHomepage();
        break;
    }
}
