// 海峰笔画的设置项。存放在 HKCU\Software\HaifengBihua，输入法和设置程序共用这一份代码。
// 只写入用户改动过的项；没改过的项不落盘，以后调整默认值时自然生效。各项含义与 macOS 版相同。
// 框架照搬海峰五笔的 HfwbSettings；设置项换成《海峰笔画输入法 Windows、macOS 程序技术规格》第六节的。

#pragma once

#include <windows.h>

#define HFBH_REG_KEY L"Software\\HaifengBihua"

// 码
enum : DWORD { HFBH_SYSTEM_SIMPLIFIED = 0, HFBH_SYSTEM_HOLOGRAPHIC = 1 };
// 键位
enum : DWORD { HFBH_LAYOUT_LETTERS = 0, HFBH_LAYOUT_DIGITS = 1 };
// 中英切换键
enum : DWORD { HFBH_SWITCH_SHIFT = 0, HFBH_SWITCH_CONTROL = 1, HFBH_SWITCH_NONE = 2 };
// 候选窗深浅色
enum : DWORD { HFBH_THEME_SYSTEM = 0, HFBH_THEME_LIGHT = 1, HFBH_THEME_DARK = 2 };

struct HfbhSettings
{
    // 笔画
    DWORD system;                // 码：简化码（默认）、全息码。从下一个字起生效
    DWORD layout;                // 键位：字母（默认）、主键盘数字行
    DWORD adjustFrequency;       // 调频：用过的字往前排（默认开）
    DWORD showHolographic;       // 用简化码时在候选旁边写全息码（默认开）
    DWORD noCandidateBeep;       // 没有候选时提示音（默认关）
    // 外观
    DWORD vertical;              // 候选窗垂直排列（默认竖排）
    DWORD fontSize;              // 候选字号（与设备无关的像素）
    DWORD pageSize;              // 每页候选个数（默认 9）
    DWORD theme;                 // 深浅色
    WCHAR fontName[LF_FACESIZE]; // 候选字体，空串表示默认（微软雅黑）
    // 输入
    DWORD switchKey;             // 中英切换键
    DWORD switchCommitsCode;     // 切换时已打的码作为字母上屏（否则清掉）
    DWORD halfWidthPunctuation;  // 半角标点
};

// 注册表值名
#define HFBH_S_SYSTEM          L"StrokeSystem"
#define HFBH_S_LAYOUT          L"KeyLayout"
#define HFBH_S_ADJUSTFREQ      L"AdjustFrequency"
#define HFBH_S_SHOWHOLO        L"ShowHolographic"
#define HFBH_S_BEEP            L"NoCandidateBeep"
#define HFBH_S_VERTICAL        L"CandidateVertical"
#define HFBH_S_FONTSIZE        L"CandidateFontSize"
#define HFBH_S_PAGESIZE        L"CandidatePageSize"
#define HFBH_S_THEME           L"Theme"
#define HFBH_S_FONTNAME        L"CandidateFont"
#define HFBH_S_SWITCHKEY       L"SwitchKey"
#define HFBH_S_SWITCHCOMMIT    L"SwitchCommitsCode"
#define HFBH_S_HALFPUNCT       L"HalfWidthPunctuation"

// 可选的字号与每页个数，与 macOS 版一致
extern const DWORD HfbhFontSizes[];
extern const UINT HfbhFontSizeCount;
#define HFBH_PAGESIZE_MIN 3
#define HFBH_PAGESIZE_MAX 9

void HfbhSettingsDefaults(_Out_ HfbhSettings *pSettings);

// 从注册表读取；缺少或越界的项取默认值。
void HfbhSettingsLoad(_Out_ HfbhSettings *pSettings);

// 写入单项。value 越界时返回 FALSE，不写。
BOOL HfbhSettingsSetDWORD(_In_z_ LPCWSTR name, DWORD value);
BOOL HfbhSettingsSetString(_In_z_ LPCWSTR name, _In_z_ LPCWSTR value);

// 输入法用：进程内缓存，至多每秒重读一次注册表，设置程序改动后很快生效。
void HfbhSettingsGet(_Out_ HfbhSettings *pSettings);

// 下次 HfbhSettingsGet 时立即重读。
void HfbhSettingsInvalidate();
