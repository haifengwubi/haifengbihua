// 海峰笔画的设置项，见 HfbhSettings.h。

#include "HfbhSettings.h"

#include <stddef.h>
#include <string.h>
#include <wchar.h>

const DWORD HfbhFontSizes[] = { 12, 13, 14, 15, 16, 18, 20, 22, 24, 28 };
const UINT HfbhFontSizeCount = ARRAYSIZE(HfbhFontSizes);

namespace
{
    struct Desc
    {
        LPCWSTR name;
        size_t offset;
        DWORD defaultValue;
        DWORD minValue;
        DWORD maxValue;
    };

#define HFBH_FIELD(f) offsetof(HfbhSettings, f)

    const Desc kDescs[] =
    {
        { HFBH_S_SYSTEM,       HFBH_FIELD(system),               HFBH_SYSTEM_SIMPLIFIED, 0, 1 },
        { HFBH_S_LAYOUT,       HFBH_FIELD(layout),               HFBH_LAYOUT_LETTERS, 0, 1 },
        { HFBH_S_ADJUSTFREQ,   HFBH_FIELD(adjustFrequency),      1,  0, 1 },
        { HFBH_S_SHOWHOLO,     HFBH_FIELD(showHolographic),      1,  0, 1 },
        { HFBH_S_BEEP,         HFBH_FIELD(noCandidateBeep),      0,  0, 1 },
        { HFBH_S_VERTICAL,     HFBH_FIELD(vertical),             1,  0, 1 },
        { HFBH_S_FONTSIZE,     HFBH_FIELD(fontSize),             16, 12, 28 },
        { HFBH_S_PAGESIZE,     HFBH_FIELD(pageSize),             9,  HFBH_PAGESIZE_MIN, HFBH_PAGESIZE_MAX },
        { HFBH_S_THEME,        HFBH_FIELD(theme),                HFBH_THEME_SYSTEM, 0, 2 },
        { HFBH_S_SWITCHKEY,    HFBH_FIELD(switchKey),            HFBH_SWITCH_SHIFT, 0, 2 },
        { HFBH_S_SWITCHCOMMIT, HFBH_FIELD(switchCommitsCode),    1,  0, 1 },
        { HFBH_S_HALFPUNCT,    HFBH_FIELD(halfWidthPunctuation), 0,  0, 1 },
    };

#undef HFBH_FIELD

    DWORD *Field(HfbhSettings *p, const Desc &d)
    {
        return reinterpret_cast<DWORD *>(reinterpret_cast<BYTE *>(p) + d.offset);
    }

    const Desc *FindDesc(LPCWSTR name)
    {
        for (const Desc &d : kDescs)
        {
            if (_wcsicmp(d.name, name) == 0)
            {
                return &d;
            }
        }
        return nullptr;
    }

    BOOL IsAllowedFontSize(DWORD size)
    {
        for (UINT i = 0; i < HfbhFontSizeCount; i++)
        {
            if (HfbhFontSizes[i] == size)
            {
                return TRUE;
            }
        }
        return FALSE;
    }

    SRWLOCK g_lock = SRWLOCK_INIT;
    HfbhSettings g_cached;
    ULONGLONG g_loadedAt = 0;
    BOOL g_valid = FALSE;
}

void HfbhSettingsDefaults(_Out_ HfbhSettings *pSettings)
{
    ZeroMemory(pSettings, sizeof(*pSettings));
    for (const Desc &d : kDescs)
    {
        *Field(pSettings, d) = d.defaultValue;
    }
}

void HfbhSettingsLoad(_Out_ HfbhSettings *pSettings)
{
    HfbhSettingsDefaults(pSettings);
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, HFBH_REG_KEY, 0, KEY_READ, &key) != ERROR_SUCCESS)
    {
        return;
    }
    for (const Desc &d : kDescs)
    {
        DWORD value = 0;
        DWORD size = sizeof(value);
        DWORD type = 0;
        if (RegQueryValueExW(key, d.name, nullptr, &type, reinterpret_cast<BYTE *>(&value), &size) == ERROR_SUCCESS
            && type == REG_DWORD && value >= d.minValue && value <= d.maxValue)
        {
            if (d.offset == offsetof(HfbhSettings, fontSize) && !IsAllowedFontSize(value))
            {
                continue;
            }
            *Field(pSettings, d) = value;
        }
    }
    WCHAR font[LF_FACESIZE] = {};
    DWORD size = sizeof(font) - sizeof(WCHAR);
    DWORD type = 0;
    if (RegQueryValueExW(key, HFBH_S_FONTNAME, nullptr, &type, reinterpret_cast<BYTE *>(font), &size) == ERROR_SUCCESS
        && type == REG_SZ)
    {
        font[LF_FACESIZE - 1] = L'\0';
        wcsncpy_s(pSettings->fontName, font, _TRUNCATE);
    }
    RegCloseKey(key);
}

BOOL HfbhSettingsSetDWORD(_In_z_ LPCWSTR name, DWORD value)
{
    const Desc *d = FindDesc(name);
    if (!d || value < d->minValue || value > d->maxValue)
    {
        return FALSE;
    }
    if (d->offset == offsetof(HfbhSettings, fontSize) && !IsAllowedFontSize(value))
    {
        return FALSE;
    }
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, HFBH_REG_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
    {
        return FALSE;
    }
    LSTATUS status = RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&value), sizeof(value));
    RegCloseKey(key);
    HfbhSettingsInvalidate();
    return status == ERROR_SUCCESS;
}

BOOL HfbhSettingsSetString(_In_z_ LPCWSTR name, _In_z_ LPCWSTR value)
{
    size_t len = wcslen(value);
    if (len >= LF_FACESIZE)
    {
        return FALSE;
    }
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, HFBH_REG_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
    {
        return FALSE;
    }
    LSTATUS status = RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE *>(value),
                                    static_cast<DWORD>((len + 1) * sizeof(WCHAR)));
    RegCloseKey(key);
    HfbhSettingsInvalidate();
    return status == ERROR_SUCCESS;
}

void HfbhSettingsGet(_Out_ HfbhSettings *pSettings)
{
    ULONGLONG now = GetTickCount64();
    AcquireSRWLockShared(&g_lock);
    BOOL fresh = g_valid && now - g_loadedAt < 1000;
    if (fresh)
    {
        *pSettings = g_cached;
    }
    ReleaseSRWLockShared(&g_lock);
    if (fresh)
    {
        return;
    }

    HfbhSettings loaded;
    HfbhSettingsLoad(&loaded);
    AcquireSRWLockExclusive(&g_lock);
    g_cached = loaded;
    g_loadedAt = now;
    g_valid = TRUE;
    ReleaseSRWLockExclusive(&g_lock);
    *pSettings = loaded;
}

void HfbhSettingsInvalidate()
{
    AcquireSRWLockExclusive(&g_lock);
    g_valid = FALSE;
    ReleaseSRWLockExclusive(&g_lock);
}
