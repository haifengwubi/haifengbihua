// THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF
// ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE IMPLIED WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A
// PARTICULAR PURPOSE.
//
// Copyright (c) Microsoft Corporation. All rights reserved

#include "Private.h"
#include "resource.h"
#include "BaseWindow.h"
#include "define.h"
#include "SampleIMEBaseStructure.h"

namespace Global {
HINSTANCE dllInstanceHandle;

LONG dllRefCount = -1;

CRITICAL_SECTION CS;
HFONT defaultlFontHandle;				// Global font object we use everywhere

//---------------------------------------------------------------------
// SampleIME CLSID
//---------------------------------------------------------------------
extern const CLSID SampleIMECLSID = { 0xe9ef3e59, 0x2f75, 0x4842, { 0xb5, 0xea, 0x5f, 0x05, 0xbf, 0x55, 0x44, 0x33 } };  // {E9EF3E59-2F75-4842-B5EA-5F05BF554433}  文本服务 CLSID（安装程序的 AppId 也用它）

//---------------------------------------------------------------------
// Profile GUID
//---------------------------------------------------------------------
extern const GUID SampleIMEGuidProfile = { 0xb97d57c0, 0x1aa9, 0x4b9c, { 0xb8, 0x16, 0x32, 0x7c, 0xe4, 0x52, 0x2a, 0x3b } };  // {B97D57C0-1AA9-4B9C-B816-327CE4522A3B}  键盘配置“海峰笔画”

//---------------------------------------------------------------------
// PreserveKey GUID
//---------------------------------------------------------------------
extern const GUID SampleIMEGuidImeModePreserveKey = { 0xb30d7988, 0x0355, 0x4211, { 0xbd, 0xf0, 0x2f, 0xae, 0xfc, 0x68, 0x65, 0x02 } };  // {B30D7988-0355-4211-BDF0-2FAEFC686502}  保留键：单按 Shift 切换中英文

// 单按 Ctrl 切换中英文
extern const GUID SampleIMEGuidImeModeCtrlPreserveKey = { 0x9ee4a86e, 0x3da8, 0x4786, { 0x9a, 0x5f, 0x3c, 0xf3, 0x34, 0x07, 0xea, 0x5b } };  // {9EE4A86E-3DA8-4786-9A5F-3CF33407EA5B}  保留键：单按 Ctrl 切换中英文

extern const GUID SampleIMEGuidDoubleSingleBytePreserveKey = { 0x3f9f74d5, 0x348f, 0x4f67, { 0x94, 0x50, 0xcb, 0x49, 0x7f, 0xf4, 0x4c, 0x6f } };  // {3F9F74D5-348F-4F67-9450-CB497FF44C6F}  保留键：全角、半角

extern const GUID SampleIMEGuidPunctuationPreserveKey = { 0xd8eb0a46, 0x69cb, 0x4f88, { 0xbc, 0x4a, 0x9c, 0xf0, 0x51, 0xf7, 0x67, 0x4f } };  // {D8EB0A46-69CB-4F88-BC4A-9CF051F7674F}  保留键：中英文标点

//---------------------------------------------------------------------
// Compartments
//---------------------------------------------------------------------
extern const GUID SampleIMEGuidCompartmentDoubleSingleByte = { 0xf1195ffc, 0x9c39, 0x40c6, { 0xb8, 0x28, 0xec, 0x07, 0x4f, 0x5f, 0xfd, 0x7a } };  // {F1195FFC-9C39-40C6-B828-EC074F5FFD7A}  隔间：全角、半角

extern const GUID SampleIMEGuidCompartmentPunctuation = { 0xdc75912e, 0xb0e9, 0x4c03, { 0xb3, 0x0c, 0x9c, 0x24, 0xa4, 0x76, 0xd9, 0xf2 } };  // {DC75912E-B0E9-4C03-B30C-9C24A476D9F2}  隔间：中英文标点


//---------------------------------------------------------------------
// LanguageBars
//---------------------------------------------------------------------

extern const GUID SampleIMEGuidLangBarIMEMode = { 0xb97269c4, 0xadae, 0x4077, { 0xbb, 0xf5, 0x50, 0x47, 0x27, 0xbc, 0x0a, 0xe6 } };  // {B97269C4-ADAE-4077-BBF5-504727BC0AE6}  语言栏按钮：中英文

extern const GUID SampleIMEGuidLangBarDoubleSingleByte = { 0xd7fcd71a, 0x27ec, 0x4235, { 0xb5, 0x3b, 0xca, 0xd4, 0x6d, 0x9d, 0xda, 0xdf } };  // {D7FCD71A-27EC-4235-B53B-CAD46D9DDADF}  语言栏按钮：全角、半角

extern const GUID SampleIMEGuidLangBarPunctuation = { 0x3e47e934, 0x1ec2, 0x464e, { 0x91, 0x70, 0x22, 0x81, 0x1b, 0xfe, 0xe1, 0xcd } };  // {3E47E934-1EC2-464E-9170-22811BFEE1CD}  语言栏按钮：标点

extern const GUID SampleIMEGuidDisplayAttributeInput = { 0x454a693f, 0xc243, 0x4601, { 0x85, 0xb2, 0xd3, 0xb6, 0x86, 0x93, 0x4b, 0xc3 } };  // {454A693F-C243-4601-85B2-D3B686934BC3}  显示属性：正在打的码

extern const GUID SampleIMEGuidDisplayAttributeConverted = { 0xd11ee5d2, 0x22d3, 0x447d, { 0x8c, 0xd2, 0x0c, 0x8e, 0xa6, 0x91, 0x6e, 0x44 } };  // {D11EE5D2-22D3-447D-8CD2-0C8EA6916E44}  显示属性：已转换


//---------------------------------------------------------------------
// UI element
//---------------------------------------------------------------------

extern const GUID SampleIMEGuidCandUIElement = { 0x3ed3b5f6, 0xd76c, 0x445e, { 0x8f, 0x6a, 0x05, 0xae, 0xff, 0x39, 0xa9, 0x9a } };  // {3ED3B5F6-D76C-445E-8F6A-05AEFF39A99A}  候选窗 UI 元素

//---------------------------------------------------------------------
// Unicode byte order mark
//---------------------------------------------------------------------
extern const WCHAR UnicodeByteOrderMark = 0xFEFF;

//---------------------------------------------------------------------
// dictionary table delimiter
//---------------------------------------------------------------------
extern const WCHAR KeywordDelimiter = L'=';
extern const WCHAR StringDelimiter  = L'\"';

//---------------------------------------------------------------------
// defined item in setting file table [PreservedKey] section
//---------------------------------------------------------------------
extern const WCHAR ImeModeDescription[] = L"中英文切换（Shift）";
extern const int ImeModeOnIcoIndex = IME_MODE_ON_ICON_INDEX;
extern const int ImeModeOffIcoIndex = IME_MODE_OFF_ICON_INDEX;

extern const WCHAR DoubleSingleByteDescription[] = L"全角/半角（Shift+空格）";
extern const int DoubleSingleByteOnIcoIndex = IME_DOUBLE_ON_INDEX;
extern const int DoubleSingleByteOffIcoIndex = IME_DOUBLE_OFF_INDEX;

extern const WCHAR PunctuationDescription[] = L"中英文标点（Ctrl+.）";
extern const int PunctuationOnIcoIndex = IME_PUNCTUATION_ON_INDEX;
extern const int PunctuationOffIcoIndex = IME_PUNCTUATION_OFF_INDEX;

//---------------------------------------------------------------------
// defined item in setting file table [LanguageBar] section
//---------------------------------------------------------------------
extern const WCHAR LangbarImeModeDescription[] = L"输入模式";
extern const WCHAR LangbarDoubleSingleByteDescription[] = L"全半角";
extern const WCHAR LangbarPunctuationDescription[] = L"标点";

//---------------------------------------------------------------------
// windows class / titile / atom
//---------------------------------------------------------------------
extern const WCHAR CandidateClassName[] = L"HaifengBihua.CandidateWindow";
ATOM AtomCandidateWindow;

BOOL RegisterWindowClass()
{
    // 候选窗带系统阴影（CS_DROPSHADOW），背景全部自己画。
    // DLL 卸载后系统不会注销它注册的窗口类，同一进程再次载入时先注销旧的再注册。
    if (CBaseWindow::_InitWindowClass(CandidateClassName, &AtomCandidateWindow, CS_DROPSHADOW))
    {
        return TRUE;
    }
    if (GetLastError() == ERROR_CLASS_ALREADY_EXISTS)
    {
        UnregisterClass(CandidateClassName, dllInstanceHandle);
        return CBaseWindow::_InitWindowClass(CandidateClassName, &AtomCandidateWindow, CS_DROPSHADOW);
    }
    return FALSE;
}

void UnregisterWindowClass()
{
    if (AtomCandidateWindow)
    {
        UnregisterClass(CandidateClassName, dllInstanceHandle);
        AtomCandidateWindow = 0;
    }
}

//---------------------------------------------------------------------
// defined full width characters for Double/Single byte conversion
//---------------------------------------------------------------------
extern const WCHAR FullWidthCharTable[] = {
    //         !       "       #       $       %       &       '       (    )       *       +       ,       -       .       /
    0x3000, 0xFF01, 0xFF02, 0xFF03, 0xFF04, 0xFF05, 0xFF06, 0xFF07, 0xFF08, 0xFF09, 0xFF0A, 0xFF0B, 0xFF0C, 0xFF0D, 0xFF0E, 0xFF0F,
    // 0       1       2       3       4       5       6       7       8       9       :       ;       <       =       >       ?
    0xFF10, 0xFF11, 0xFF12, 0xFF13, 0xFF14, 0xFF15, 0xFF16, 0xFF17, 0xFF18, 0xFF19, 0xFF1A, 0xFF1B, 0xFF1C, 0xFF1D, 0xFF1E, 0xFF1F,
    // @       A       B       C       D       E       F       G       H       I       J       K       L       M       N       0
    0xFF20, 0xFF21, 0xFF22, 0xFF23, 0xFF24, 0xFF25, 0xFF26, 0xFF27, 0xFF28, 0xFF29, 0xFF2A, 0xFF2B, 0xFF2C, 0xFF2D, 0xFF2E, 0xFF2F,
    // P       Q       R       S       T       U       V       W       X       Y       Z       [       \       ]       ^       _
    0xFF30, 0xFF31, 0xFF32, 0xFF33, 0xFF34, 0xFF35, 0xFF36, 0xFF37, 0xFF38, 0xFF39, 0xFF3A, 0xFF3B, 0xFF3C, 0xFF3D, 0xFF3E, 0xFF3F,
    // '       a       b       c       d       e       f       g       h       i       j       k       l       m       n       o       
    0xFF40, 0xFF41, 0xFF42, 0xFF43, 0xFF44, 0xFF45, 0xFF46, 0xFF47, 0xFF48, 0xFF49, 0xFF4A, 0xFF4B, 0xFF4C, 0xFF4D, 0xFF4E, 0xFF4F,
    // p       q       r       s       t       u       v       w       x       y       z       {       |       }       ~
    0xFF50, 0xFF51, 0xFF52, 0xFF53, 0xFF54, 0xFF55, 0xFF56, 0xFF57, 0xFF58, 0xFF59, 0xFF5A, 0xFF5B, 0xFF5C, 0xFF5D, 0xFF5E
};

//---------------------------------------------------------------------
// defined punctuation characters
//---------------------------------------------------------------------
// 中文标点（海峰笔画的标点由 core/StrokeCore 处理，这张表不再用）。
extern const struct _PUNCTUATION PunctuationTable[18] = {
    {L'!',  0xFF01},    // ！
    {L'$',  0xFFE5},    // ￥
    {L'(',  0xFF08},    // （
    {L')',  0xFF09},    // ）
    {L',',  0xFF0C},    // ，
    {L'.',  0x3002},    // 。
    {L':',  0xFF1A},    // ：
    {L';',  0xFF1B},    // ；
    {L'?',  0xFF1F},    // ？
    {L'[',  0x3010},    // 【
    {L'\\', 0x3001},    // 、
    {L']',  0x3011},    // 】
    {L'^',  0x2026},    // ……
    {L'_',  0x2014},    // ——
    {L'`',  0x00B7},    // ·
    {L'{',  0x300C},    // 「
    {L'}',  0x300D},    // 」
    {L'~',  0xFF5E}     // ～
};

//+---------------------------------------------------------------------------
//
// CheckModifiers
//
//----------------------------------------------------------------------------

#define TF_MOD_ALLALT     (TF_MOD_RALT | TF_MOD_LALT | TF_MOD_ALT)
#define TF_MOD_ALLCONTROL (TF_MOD_RCONTROL | TF_MOD_LCONTROL | TF_MOD_CONTROL)
#define TF_MOD_ALLSHIFT   (TF_MOD_RSHIFT | TF_MOD_LSHIFT | TF_MOD_SHIFT)
#define TF_MOD_RLALT      (TF_MOD_RALT | TF_MOD_LALT)
#define TF_MOD_RLCONTROL  (TF_MOD_RCONTROL | TF_MOD_LCONTROL)
#define TF_MOD_RLSHIFT    (TF_MOD_RSHIFT | TF_MOD_LSHIFT)

#define CheckMod(m0, m1, mod)        \
    if (m1 & TF_MOD_ ## mod ##)      \
{ \
    if (!(m0 & TF_MOD_ ## mod ##)) \
{      \
    return FALSE;   \
}      \
} \
    else       \
{ \
    if ((m1 ^ m0) & TF_MOD_RL ## mod ##)    \
{      \
    return FALSE;   \
}      \
} \



BOOL CheckModifiers(UINT modCurrent, UINT mod)
{
    mod &= ~TF_MOD_ON_KEYUP;

    if (mod & TF_MOD_IGNORE_ALL_MODIFIER)
    {
        return TRUE;
    }

    if (modCurrent == mod)
    {
        return TRUE;
    }

    if (modCurrent && !mod)
    {
        return FALSE;
    }

    CheckMod(modCurrent, mod, ALT);
    CheckMod(modCurrent, mod, SHIFT);
    CheckMod(modCurrent, mod, CONTROL);

    return TRUE;
}

//+---------------------------------------------------------------------------
//
// UpdateModifiers
//
//    wParam - virtual-key code
//    lParam - [0-15]  Repeat count
//  [16-23] Scan code
//  [24]    Extended key
//  [25-28] Reserved
//  [29]    Context code
//  [30]    Previous key state
//  [31]    Transition state
//----------------------------------------------------------------------------

USHORT ModifiersValue = 0;
BOOL   IsShiftKeyDownOnly = FALSE;
BOOL   IsControlKeyDownOnly = FALSE;
BOOL   IsAltKeyDownOnly = FALSE;

BOOL UpdateModifiers(WPARAM wParam, LPARAM lParam)
{
    // high-order bit : key down
    // low-order bit  : toggled
    SHORT sksMenu = GetKeyState(VK_MENU);
    SHORT sksCtrl = GetKeyState(VK_CONTROL);
    SHORT sksShft = GetKeyState(VK_SHIFT);

    switch (wParam & 0xff)
    {
    case VK_MENU:
        // is VK_MENU down?
        if (sksMenu & 0x8000)
        {
            // is extended key?
            if (lParam & 0x01000000)
            {
                ModifiersValue |= (TF_MOD_RALT | TF_MOD_ALT);
            }
            else
            {
                ModifiersValue |= (TF_MOD_LALT | TF_MOD_ALT);
            }

            // is previous key state up?
            if (!(lParam & 0x40000000))
            {
                // is VK_CONTROL and VK_SHIFT up?
                if (!(sksCtrl & 0x8000) && !(sksShft & 0x8000))
                {
                    IsAltKeyDownOnly = TRUE;
                }
                else
                {
                    IsShiftKeyDownOnly = FALSE;
                    IsControlKeyDownOnly = FALSE;
                    IsAltKeyDownOnly = FALSE;
                }
            }
        }
        break;

    case VK_CONTROL:
        // is VK_CONTROL down?
        if (sksCtrl & 0x8000)    
        {
            // is extended key?
            if (lParam & 0x01000000)
            {
                ModifiersValue |= (TF_MOD_RCONTROL | TF_MOD_CONTROL);
            }
            else
            {
                ModifiersValue |= (TF_MOD_LCONTROL | TF_MOD_CONTROL);
            }

            // is previous key state up?
            if (!(lParam & 0x40000000))
            {
                // is VK_SHIFT and VK_MENU up?
                if (!(sksShft & 0x8000) && !(sksMenu & 0x8000))
                {
                    IsControlKeyDownOnly = TRUE;
                }
                else
                {
                    IsShiftKeyDownOnly = FALSE;
                    IsControlKeyDownOnly = FALSE;
                    IsAltKeyDownOnly = FALSE;
                }
            }
        }
        break;

    case VK_SHIFT:
        // is VK_SHIFT down?
        if (sksShft & 0x8000)    
        {
            // is scan code 0x36(right shift)?
            if (((lParam >> 16) & 0x00ff) == 0x36)
            {
                ModifiersValue |= (TF_MOD_RSHIFT | TF_MOD_SHIFT);
            }
            else
            {
                ModifiersValue |= (TF_MOD_LSHIFT | TF_MOD_SHIFT);
            }

            // is previous key state up?
            if (!(lParam & 0x40000000))
            {
                // is VK_MENU and VK_CONTROL up?
                if (!(sksMenu & 0x8000) && !(sksCtrl & 0x8000))
                {
                    IsShiftKeyDownOnly = TRUE;
                }
                else
                {
                    IsShiftKeyDownOnly = FALSE;
                    IsControlKeyDownOnly = FALSE;
                    IsAltKeyDownOnly = FALSE;
                }
            }
        }
        break;

    default:
        IsShiftKeyDownOnly = FALSE;
        IsControlKeyDownOnly = FALSE;
        IsAltKeyDownOnly = FALSE;
        break;
    }

    if (!(sksMenu & 0x8000))
    {
        ModifiersValue &= ~TF_MOD_ALLALT;
    }
    if (!(sksCtrl & 0x8000))
    {
        ModifiersValue &= ~TF_MOD_ALLCONTROL;
    }
    if (!(sksShft & 0x8000))
    {
        ModifiersValue &= ~TF_MOD_ALLSHIFT;
    }

    return TRUE;
}

//---------------------------------------------------------------------
// override CompareElements
//---------------------------------------------------------------------
BOOL CompareElements(LCID locale, const CStringRange* pElement1, const CStringRange* pElement2)
{
    return (CStringRange::Compare(locale, (CStringRange*)pElement1, (CStringRange*)pElement2) == CSTR_EQUAL) ? TRUE : FALSE;
}
}