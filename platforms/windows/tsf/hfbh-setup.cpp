// hfbh-setup：把“海峰笔画”加进当前用户的键盘列表，或从列表移除。照搬海峰五笔的 hfwb-setup。
// 安装程序在注册完输入法 DLL 之后以当前用户身份运行它。
//   hfbh-setup /install     不在键盘列表里才加入。已经在的（升级安装）不再调用系统的
//                           InstallLayoutOrTip，以免重新套用键盘列表时惊动别的键盘
//                           （例如远程桌面会话临时带进来的英文键盘）。
//   hfbh-setup /uninstall   从键盘列表移除
//   hfbh-setup /status      只查不改：在键盘列表里返回 0，不在返回 1

#include <windows.h>
#include <wchar.h>

typedef BOOL (WINAPI *PFN_INSTALL_LAYOUT_OR_TIP)(LPCWSTR psz, DWORD dwFlags);
#define ILOT_UNINSTALL 0x00000001

// 0804 为简体中文；大括号里依次是文本服务的 CLSID 和键盘配置的 GUID（见 Globals.cpp）
static const wchar_t kTip[] = L"0804:{E9EF3E59-2F75-4842-B5EA-5F05BF554433}{B97D57C0-1AA9-4B9C-B816-327CE4522A3B}";

// 用户的语言和键盘列表存在 HKCU\Control Panel\International\User Profile\<语言>\ 下，
// 每个键盘一个值，值名形如“0804:{CLSID}{配置 GUID}”。
static const wchar_t kUserProfile[] = L"Control Panel\\International\\User Profile";

// 在各语言下找名为 tip 的值；remove 为真时顺手删掉。返回是否找到。
static bool FindInUserList(const wchar_t *tip, bool remove)
{
    HKEY root;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kUserProfile, 0, KEY_READ, &root) != ERROR_SUCCESS)
    {
        return false;
    }
    bool found = false;
    wchar_t lang[128];
    for (DWORD i = 0; ; i++)
    {
        DWORD cchLang = ARRAYSIZE(lang);
        if (RegEnumKeyExW(root, i, lang, &cchLang, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
        {
            break;
        }
        HKEY key;
        if (RegOpenKeyExW(root, lang, 0, KEY_READ | (remove ? KEY_SET_VALUE : 0), &key) != ERROR_SUCCESS)
        {
            continue;
        }
        wchar_t name[256];
        for (DWORD j = 0; ; j++)
        {
            DWORD cchName = ARRAYSIZE(name);
            if (RegEnumValueW(key, j, name, &cchName, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
            {
                break;
            }
            if (_wcsicmp(name, tip) == 0)
            {
                found = true;
                if (remove)
                {
                    RegDeleteValueW(key, name);
                }
                break;
            }
        }
        RegCloseKey(key);
    }
    RegCloseKey(root);
    return found;
}

int wmain(int argc, wchar_t **argv)
{
    const wchar_t *command = argc > 1 ? argv[1] : L"/install";
    if (_wcsicmp(command, L"/status") == 0)
    {
        return FindInUserList(kTip, false) ? 0 : 1;
    }
    bool uninstall = _wcsicmp(command, L"/uninstall") == 0;
    if (!uninstall && FindInUserList(kTip, false))
    {
        return 0;
    }

    HMODULE input = LoadLibraryW(L"input.dll");
    if (!input)
    {
        return 2;
    }
    PFN_INSTALL_LAYOUT_OR_TIP installLayoutOrTip =
        reinterpret_cast<PFN_INSTALL_LAYOUT_OR_TIP>(GetProcAddress(input, "InstallLayoutOrTip"));
    if (!installLayoutOrTip)
    {
        FreeLibrary(input);
        return 3;
    }
    BOOL ok = installLayoutOrTip(kTip, uninstall ? ILOT_UNINSTALL : 0);
    FreeLibrary(input);
    return ok ? 0 : 1;
}
