// THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF
// ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE IMPLIED WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A
// PARTICULAR PURPOSE.
//
// Copyright (c) Microsoft Corporation. All rights reserved
//
// 海峰笔画：按键。系统送来的键换成 hfbh::EngineKey，交给打字规则（core/StrokeCore）：
//   OnTestKeyDown 只问收不收（StrokeEngine::Eats，不改变状态）；收的键再到 OnKeyDown，这时才调 Handle，
//   然后请求编辑会话上屏、写预编辑区、开关候选窗（CSampleIME::_ApplyStroke）。
//   按下时收了的键，松开时也收；没收的键，打字规则记下它是不是数字（NotePassed）。
//   修饰键本身一概不收；带 Ctrl、Alt、Win 的组合键交给程序，打码中先清掉已经打的码，不上屏。
//   全角（Shift+空格）时，打字规则不收、又不在打码的可见 ASCII 字符换成全角上屏，照海峰五笔。

#include "Private.h"
#include "HfbhSettings.h"
#include "HfbhEngine.h"
#include "Globals.h"
#include "SampleIME.h"
#include "CandidateListUIPresenter.h"
#include "CompositionProcessorEngine.h"
#include "KeyHandlerEditSession.h"
#include "Compartment.h"

// 0xF003, 0xF004 are the keys that the touch keyboard sends for next/previous
#define THIRDPARTY_NEXTPAGE  static_cast<WORD>(0xF003)
#define THIRDPARTY_PREVPAGE  static_cast<WORD>(0xF004)

namespace
{
    BOOL IsDown(int vk)
    {
        return (GetKeyState(vk) & 0x8000) != 0;
    }

    BOOL IsModifierKey(UINT vk)
    {
        switch (vk)
        {
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
        case VK_MENU: case VK_LMENU: case VK_RMENU:
        case VK_LWIN: case VK_RWIN:
        case VK_CAPITAL: case VK_NUMLOCK: case VK_SCROLL:
        case VK_PROCESSKEY:
            return TRUE;
        }
        return FALSE;
    }

    // 系统的键换成打字规则的键。wch 是这个键按当前键盘状态打出的字符（没有时为 0）。
    hfbh::EngineKey ToEngineKey(UINT vk, LPARAM lParam, WCHAR wch)
    {
        using hfbh::KeyKind;
        hfbh::EngineKey key;
        BOOL shift = IsDown(VK_SHIFT);
        if (vk == VK_PACKET)
        {
            // 触摸键盘等直接送来的字符
            if (wch == THIRDPARTY_NEXTPAGE) { key.kind = KeyKind::PageDown; return key; }
            if (wch == THIRDPARTY_PREVPAGE) { key.kind = KeyKind::PageUp; return key; }
            if (wch == L' ') { key.kind = KeyKind::Space; return key; }
            if (wch >= L'a' && wch <= L'z') { key.kind = KeyKind::Letter; key.ch = wch; return key; }
            if (wch >= L'A' && wch <= L'Z') { key.kind = KeyKind::Upper; key.ch = wch; return key; }
            if (wch >= L'0' && wch <= L'9') { key.kind = KeyKind::Digit; key.digit = wch - L'0'; key.ch = wch; return key; }
            if (wch > 0x20 && wch < 0x7F) { key.kind = KeyKind::Symbol; key.ch = wch; return key; }
            key.kind = KeyKind::Other;
            return key;
        }
        switch (vk)
        {
        case VK_SPACE:  key.kind = KeyKind::Space; return key;
        case VK_RETURN: key.kind = (lParam & 0x01000000) ? KeyKind::KeypadEnter : KeyKind::Return; return key;   // 扩展键是小键盘的回车
        case VK_ESCAPE: key.kind = KeyKind::Escape; return key;
        case VK_BACK:   key.kind = KeyKind::Backspace; return key;
        case VK_LEFT:   key.kind = KeyKind::Left; return key;
        case VK_RIGHT:  key.kind = KeyKind::Right; return key;
        case VK_UP:     key.kind = KeyKind::Up; return key;
        case VK_DOWN:   key.kind = KeyKind::Down; return key;
        case VK_PRIOR:  key.kind = KeyKind::PageUp; return key;
        case VK_NEXT:   key.kind = KeyKind::PageDown; return key;
        case VK_ADD:    key.kind = KeyKind::KeypadPlus; return key;
        case VK_SUBTRACT: key.kind = KeyKind::KeypadMinus; return key;
        }
        if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
        {
            // 数字锁定打开时才送这几个键；关着时是方向键等
            key.kind = KeyKind::KeypadDigit;
            key.digit = static_cast<int>(vk - VK_NUMPAD0);
            key.ch = static_cast<char32_t>(L'0' + key.digit);
            return key;
        }
        if (vk >= '0' && vk <= '9')
        {
            key.digit = static_cast<int>(vk - '0');
            if (shift)
            {
                key.kind = KeyKind::ShiftDigit;
                key.ch = wch;
            }
            else
            {
                key.kind = KeyKind::Digit;
                key.ch = static_cast<char32_t>(L'0' + key.digit);
            }
            return key;
        }
        if (vk >= 'A' && vk <= 'Z')
        {
            if (wch >= L'a' && wch <= L'z') { key.kind = KeyKind::Letter; key.ch = wch; return key; }
            if (wch >= L'A' && wch <= L'Z') { key.kind = KeyKind::Upper; key.ch = wch; return key; }
            key.kind = KeyKind::Other;
            return key;
        }
        if (!shift && wch == L'-') { key.kind = KeyKind::Minus; return key; }
        if (!shift && wch == L'=') { key.kind = KeyKind::Equal; return key; }
        if (wch > 0x20 && wch < 0x7F) { key.kind = KeyKind::Symbol; key.ch = wch; return key; }
        key.kind = KeyKind::Other;
        return key;
    }

    BOOL IsPrintableAscii(WCHAR wch)
    {
        return wch >= 0x20 && wch <= 0x7E;
    }
}

//+---------------------------------------------------------------------------
//
// ConvertVKey
//
//----------------------------------------------------------------------------

WCHAR CSampleIME::ConvertVKey(UINT code)
{
    //
    // Map virtual key to scan code
    //
    UINT scanCode = 0;
    scanCode = MapVirtualKey(code, 0);

    //
    // Keyboard state
    //
    BYTE abKbdState[256] = {'\0'};
    if (!GetKeyboardState(abKbdState))
    {
        return 0;
    }

    //
    // Map virtual key to character code
    //
    WCHAR wch = '\0';
    if (ToUnicode(code, scanCode, abKbdState, &wch, 1, 0) == 1)
    {
        return wch;
    }

    return 0;
}

//+---------------------------------------------------------------------------
//
// _IsKeyboardDisabled
//
//----------------------------------------------------------------------------

BOOL CSampleIME::_IsKeyboardDisabled()
{
    ITfDocumentMgr* pDocMgrFocus = nullptr;
    ITfContext* pContext = nullptr;
    BOOL isDisabled = FALSE;

    if ((_pThreadMgr->GetFocus(&pDocMgrFocus) != S_OK) ||
        (pDocMgrFocus == nullptr))
    {
        // if there is no focus document manager object, the keyboard
        // is disabled.
        isDisabled = TRUE;
    }
    else if ((pDocMgrFocus->GetTop(&pContext) != S_OK) ||
        (pContext == nullptr))
    {
        // if there is no context object, the keyboard is disabled.
        isDisabled = TRUE;
    }
    else
    {
        CCompartment CompartmentKeyboardDisabled(_pThreadMgr, _tfClientId, GUID_COMPARTMENT_KEYBOARD_DISABLED);
        CompartmentKeyboardDisabled._GetCompartmentBOOL(isDisabled);

        CCompartment CompartmentEmptyContext(_pThreadMgr, _tfClientId, GUID_COMPARTMENT_EMPTYCONTEXT);
        CompartmentEmptyContext._GetCompartmentBOOL(isDisabled);
    }

    if (pContext)
    {
        pContext->Release();
    }

    if (pDocMgrFocus)
    {
        pDocMgrFocus->Release();
    }

    return isDisabled;
}

//+---------------------------------------------------------------------------
//
// _StrokeKey
//
// 一个键按下。act 为假时只问收不收（OnTestKeyDown），为真时照着做（OnKeyDown）。
//----------------------------------------------------------------------------

BOOL CSampleIME::_StrokeKey(_In_ ITfContext *pContext, UINT vk, LPARAM lParam, BOOL act)
{
    if (_pEngine == nullptr || _IsKeyboardDisabled() || IsModifierKey(vk))
    {
        return FALSE;
    }

    // 英文状态下所有键原样交给程序
    BOOL isOpen = FALSE;
    CCompartment CompartmentKeyboardOpen(_pThreadMgr, _tfClientId, GUID_COMPARTMENT_KEYBOARD_OPENCLOSE);
    CompartmentKeyboardOpen._GetCompartmentBOOL(isOpen);
    if (!isOpen)
    {
        return FALSE;
    }

    BOOL composing = FALSE;
    {
        Hfbh::EngineLock lock;
        composing = _pEngine->Composing();
    }

    // 带 Ctrl、Alt、Win 的组合键交给程序；打码中先清掉已经打的码，不上屏（OnTestKeyDown 就做，没收的键不会再到 OnKeyDown）
    if (IsDown(VK_CONTROL) || IsDown(VK_MENU) || IsDown(VK_LWIN) || IsDown(VK_RWIN))
    {
        if (composing)
        {
            _AbandonStroke(pContext);
        }
        return FALSE;
    }

    WCHAR wch = ConvertVKey(vk);
    hfbh::EngineKey key = ToEngineKey(vk, lParam, wch);

    BOOL isFullWidth = FALSE;
    CCompartment CompartmentDoubleSingleByte(_pThreadMgr, _tfClientId, Global::SampleIMEGuidCompartmentDoubleSingleByte);
    CompartmentDoubleSingleByte._GetCompartmentBOOL(isFullWidth);
    BOOL fullWidthChar = isFullWidth && !composing && IsPrintableAscii(wch) && vk != VK_PACKET
        && _pCompositionProcessorEngine && _pCompositionProcessorEngine->IsDoubleSingleByte(wch);

    HfbhSettings settings;
    HfbhSettingsGet(&settings);

    if (!act)
    {
        Hfbh::EngineLock lock;
        Hfbh::ApplySettings(settings, &_pEngine->config);
        if (_pEngine->Eats(key))
        {
            return TRUE;
        }
        if (fullWidthChar)
        {
            return TRUE;   // OnKeyDown 里换成全角
        }
        _pEngine->NotePassed(key);
        return FALSE;
    }

    if (!composing && _pCompositionProcessorEngine)
    {
        // 开始打一个新字：每页个数改了就换候选序号，别的进程记了调频就同步过来
        _pCompositionProcessorEngine->RefreshCandidateListRange();
        Hfbh::SyncFrequency();
    }

    hfbh::EngineOutcome outcome;
    {
        Hfbh::EngineLock lock;
        Hfbh::ApplySettings(settings, &_pEngine->config);
        outcome = _pEngine->Handle(key);
    }
    std::wstring commit = Hfbh::ToWide(outcome.commit);
    if (!outcome.handled && !commit.empty() && IsPrintableAscii(wch))
    {
        // 打码中按了没有中文标点的符号：先上屏高亮的候选，符号自己随后照常交出去（这里一并上屏，免得先后颠倒）
        commit.push_back(isFullWidth ? Global::FullWidthCharTable[wch - 0x20] : wch);
    }
    else if (!outcome.handled && commit.empty())
    {
        if (!fullWidthChar)
        {
            return FALSE;
        }
        commit.push_back(Global::FullWidthCharTable[wch - 0x20]);
    }
    _InvokeStroke(pContext, commit, FALSE);
    return TRUE;
}

//+---------------------------------------------------------------------------
//
// ITfKeyEventSink::OnSetFocus
//
// Called by the system whenever this service gets the keystroke device focus.
//----------------------------------------------------------------------------

STDAPI CSampleIME::OnSetFocus(BOOL fForeground)
{
	fForeground;

    return S_OK;
}

//+---------------------------------------------------------------------------
//
// ITfKeyEventSink::OnTestKeyDown
//
// Called by the system to query this service wants a potential keystroke.
//----------------------------------------------------------------------------

STDAPI CSampleIME::OnTestKeyDown(ITfContext *pContext, WPARAM wParam, LPARAM lParam, BOOL *pIsEaten)
{
    Global::UpdateModifiers(wParam, lParam);
    *pIsEaten = _StrokeKey(pContext, static_cast<UINT>(wParam), lParam, FALSE);
    return S_OK;
}

//+---------------------------------------------------------------------------
//
// ITfKeyEventSink::OnKeyDown
//
// Called by the system to offer this service a keystroke.  If *pIsEaten == TRUE
// on exit, the application will not handle the keystroke.
//----------------------------------------------------------------------------

STDAPI CSampleIME::OnKeyDown(ITfContext *pContext, WPARAM wParam, LPARAM lParam, BOOL *pIsEaten)
{
    Global::UpdateModifiers(wParam, lParam);
    UINT vk = static_cast<UINT>(wParam);
    *pIsEaten = _StrokeKey(pContext, vk, lParam, TRUE);
    if (vk < ARRAYSIZE(_eatenDown))
    {
        _eatenDown[vk] = *pIsEaten ? 1 : 0;
    }
    return S_OK;
}

//+---------------------------------------------------------------------------
//
// ITfKeyEventSink::OnTestKeyUp / OnKeyUp
//
// 按下时收了的键，松开时也收，程序不会收到只有松开、没有按下的键。
//----------------------------------------------------------------------------

STDAPI CSampleIME::OnTestKeyUp(ITfContext *pContext, WPARAM wParam, LPARAM lParam, BOOL *pIsEaten)
{
    pContext;
    if (pIsEaten == nullptr)
    {
        return E_INVALIDARG;
    }
    Global::UpdateModifiers(wParam, lParam);
    UINT vk = static_cast<UINT>(wParam);
    *pIsEaten = vk < ARRAYSIZE(_eatenDown) && _eatenDown[vk];
    return S_OK;
}

STDAPI CSampleIME::OnKeyUp(ITfContext *pContext, WPARAM wParam, LPARAM lParam, BOOL *pIsEaten)
{
    pContext;
    if (pIsEaten == nullptr)
    {
        return E_INVALIDARG;
    }
    Global::UpdateModifiers(wParam, lParam);
    UINT vk = static_cast<UINT>(wParam);
    *pIsEaten = vk < ARRAYSIZE(_eatenDown) && _eatenDown[vk];
    if (vk < ARRAYSIZE(_eatenDown))
    {
        _eatenDown[vk] = 0;
    }
    return S_OK;
}

//+---------------------------------------------------------------------------
//
// ITfKeyEventSink::OnPreservedKey
//
// Called when a hotkey (registered by us, or by the system) is typed.
//----------------------------------------------------------------------------

STDAPI CSampleIME::OnPreservedKey(ITfContext *pContext, REFGUID rguid, BOOL *pIsEaten)
{
    CCompositionProcessorEngine *pCompositionProcessorEngine;
    pCompositionProcessorEngine = _pCompositionProcessorEngine;
    if (pCompositionProcessorEngine == nullptr)
    {
        *pIsEaten = FALSE;
        return S_OK;
    }

    // 切换中英文时，已打的码按设置作为字母上屏或清掉
    if (pContext && _pEngine && pCompositionProcessorEngine->IsImeModeToggleKey(rguid))
    {
        HfbhSettings settings;
        HfbhSettingsGet(&settings);
        BOOL composing = FALSE;
        std::u32string letters;
        {
            Hfbh::EngineLock lock;
            composing = _pEngine->Composing();
            letters = _pEngine->EndComposition(settings.switchCommitsCode != 0);
        }
        if (composing || _IsComposing())
        {
            _InvokeStroke(pContext, Hfbh::ToWide(letters), letters.empty());
        }
    }

    pCompositionProcessorEngine->OnPreservedKey(rguid, pIsEaten, _GetThreadMgr(), _GetClientId());

    return S_OK;
}

//+---------------------------------------------------------------------------
//
// _InitKeyEventSink
//
// Advise a keystroke sink.
//----------------------------------------------------------------------------

BOOL CSampleIME::_InitKeyEventSink()
{
    ITfKeystrokeMgr* pKeystrokeMgr = nullptr;
    HRESULT hr = S_OK;

    if (FAILED(_pThreadMgr->QueryInterface(IID_ITfKeystrokeMgr, (void **)&pKeystrokeMgr)))
    {
        return FALSE;
    }

    hr = pKeystrokeMgr->AdviseKeyEventSink(_tfClientId, (ITfKeyEventSink *)this, TRUE);

    pKeystrokeMgr->Release();

    return (hr == S_OK);
}

//+---------------------------------------------------------------------------
//
// _UninitKeyEventSink
//
// Unadvise a keystroke sink.  Assumes we have advised one already.
//----------------------------------------------------------------------------

void CSampleIME::_UninitKeyEventSink()
{
    ITfKeystrokeMgr* pKeystrokeMgr = nullptr;

    if (FAILED(_pThreadMgr->QueryInterface(IID_ITfKeystrokeMgr, (void **)&pKeystrokeMgr)))
    {
        return;
    }

    pKeystrokeMgr->UnadviseKeyEventSink(_tfClientId);

    pKeystrokeMgr->Release();
}
