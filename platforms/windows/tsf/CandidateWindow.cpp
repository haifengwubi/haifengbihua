// THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF
// ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE IMPLIED WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A
// PARTICULAR PURPOSE.
//
// Copyright (c) Microsoft Corporation. All rights reserved
//
// 海峰五笔的候选窗，海峰笔画只放本页的候选，见 CandidateWindow.h。

#include "Private.h"
#include "Globals.h"
#include "BaseWindow.h"
#include "CandidateWindow.h"

#include <dwmapi.h>

namespace
{
    const DWORD kDwmCornerPreference = 33;   // DWMWA_WINDOW_CORNER_PREFERENCE（Windows 11）
    const DWORD kDwmBorderColor = 34;        // DWMWA_BORDER_COLOR（Windows 11）
    const int kDwmRound = 2;                 // DWMWCP_ROUND

    UINT WindowDpi(HWND hwnd)
    {
        typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
        static GetDpiForWindowFn getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
        if (getDpiForWindow && hwnd)
        {
            UINT dpi = getDpiForWindow(hwnd);
            if (dpi)
            {
                return dpi;
            }
        }
        HDC dc = GetDC(hwnd);
        UINT dpi = dc ? static_cast<UINT>(GetDeviceCaps(dc, LOGPIXELSY)) : 96;
        if (dc)
        {
            ReleaseDC(hwnd, dc);
        }
        return dpi ? dpi : 96;
    }
}

//+---------------------------------------------------------------------------
//
// ctor / dtor
//
//----------------------------------------------------------------------------

CCandidateWindow::CCandidateWindow(_In_ CANDWNDCALLBACK pfnCallback, _In_ void *pv, _In_ CCandidateRange *pIndexRange, _In_ BOOL isStoreAppMode)
{
    _selection = 0;
    _hasPrevious = FALSE;
    _hasNext = FALSE;
    _pIndexRange = pIndexRange;
    _pfnCallback = pfnCallback;
    _pObj = pv;
    _isStoreAppMode = isStoreAppMode;
    _size.cx = _size.cy = 0;
    SetRectEmpty(&_anchor);
    _hasAnchor = FALSE;
    _wantShow = FALSE;
    _shown = FALSE;
    _roundedByDwm = FALSE;
    _hover = CANDIDATE_HIT_NONE;
    _trackingMouse = FALSE;
}

CCandidateWindow::~CCandidateWindow()
{
    _ClearList();
}

//+---------------------------------------------------------------------------
//
// _Create
//
//----------------------------------------------------------------------------

BOOL CCandidateWindow::_Create(ATOM atom, _In_ UINT wndWidth, _In_opt_ HWND parentWndHandle)
{
    wndWidth;
    _SetUIWnd(this);
    if (!CBaseWindow::_Create(atom, WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, WS_POPUP,
                              NULL, 0, 0, parentWndHandle))
    {
        return FALSE;
    }
    // Windows 11：系统画圆角、细边框和阴影；Windows 10 不认这一项，改由自己画边框。
    int preference = kDwmRound;
    _roundedByDwm = SUCCEEDED(DwmSetWindowAttribute(_GetWnd(), kDwmCornerPreference, &preference, sizeof(preference)));
    return TRUE;
}

void CCandidateWindow::_Move(int x, int y)
{
    CBaseWindow::_Move(x, y);
}

void CCandidateWindow::_Show(BOOL isShowWnd)
{
    _wantShow = isShowWnd;
    _ApplyVisibility();
}

void CCandidateWindow::_SetAnchorRect(_In_ const RECT *prcTextExtent)
{
    if (!prcTextExtent)
    {
        return;
    }
    _anchor = *prcTextExtent;
    if (IsRectEmpty(&_anchor) && _anchor.left == 0 && _anchor.top == 0)
    {
        // 有的程序报不出编码的位置，退而用本线程的插入符位置
        GUITHREADINFO info = { sizeof(info) };
        if (GetGUIThreadInfo(GetCurrentThreadId(), &info) && info.hwndCaret)
        {
            POINT topLeft = { info.rcCaret.left, info.rcCaret.top };
            POINT bottomRight = { info.rcCaret.right, info.rcCaret.bottom };
            ClientToScreen(info.hwndCaret, &topLeft);
            ClientToScreen(info.hwndCaret, &bottomRight);
            SetRect(&_anchor, topLeft.x, topLeft.y, bottomRight.x, bottomRight.y);
        }
    }
    _hasAnchor = TRUE;
    _Relayout();
}

void CCandidateWindow::_InvalidateRect()
{
    _Relayout();
    CBaseWindow::_InvalidateRect();
}

//+---------------------------------------------------------------------------
//
// 排版与位置
//
//----------------------------------------------------------------------------

void CCandidateWindow::_BuildView(_Out_ CandidateView *pView)
{
    pView->items = _items;
    for (size_t i = 0; i < pView->items.size(); i++)
    {
        UINT label = (_pIndexRange && i < static_cast<size_t>(_pIndexRange->Count())) ? *_pIndexRange->GetAt(static_cast<int>(i)) : static_cast<UINT>(i + 1);
        StringCchPrintf(pView->items[i].index, ARRAYSIZE(pView->items[i].index), L"%u", label % 10);
    }
    pView->selected = (_selection >= 0 && static_cast<size_t>(_selection) < _items.size()) ? _selection : -1;
    pView->hasPrevious = _hasPrevious;
    pView->hasNext = _hasNext;
}

void CCandidateWindow::_Relayout()
{
    HWND hwnd = _GetWnd();
    if (!hwnd)
    {
        return;
    }
    HfbhSettings settings;
    HfbhSettingsGet(&settings);
    _BuildView(&_view);
    if (_view.items.empty())
    {
        _ApplyVisibility();
        return;
    }
    // 先按窗口当前所在显示器的 DPI 排一次；挪到编码处后若 DPI 变了（换了显示器），再排一次。
    for (int pass = 0; pass < 2; pass++)
    {
        UINT dpi = WindowDpi(hwnd);
        _renderer.Prepare(settings, dpi);
        _renderer.SetDrawBorder(!_roundedByDwm);
        _size = _renderer.Layout(_view);
        _PlaceWindow(dpi);
        if (WindowDpi(hwnd) == dpi)
        {
            break;
        }
    }
    if (_roundedByDwm)
    {
        COLORREF border = _renderer.BorderColor();
        DwmSetWindowAttribute(hwnd, kDwmBorderColor, &border, sizeof(border));
    }
    _hover = CANDIDATE_HIT_NONE;
    _ApplyVisibility();
}

void CCandidateWindow::_PlaceWindow(UINT dpi)
{
    HWND hwnd = _GetWnd();
    if (!hwnd || _size.cx <= 0 || _size.cy <= 0)
    {
        return;
    }
    int x = 0, y = 0;
    if (_hasAnchor)
    {
        int gap = MulDiv(2, dpi, 96);
        RECT work = {};
        MONITORINFO mi = { sizeof(mi) };
        if (GetMonitorInfo(MonitorFromRect(&_anchor, MONITOR_DEFAULTTONEAREST), &mi))
        {
            work = mi.rcWork;
        }
        else
        {
            SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
        }
        x = _anchor.left;
        y = _anchor.bottom + gap;
        if (y + _size.cy > work.bottom)
        {
            int above = _anchor.top - gap - _size.cy;
            y = above >= work.top ? above : max(static_cast<int>(work.top), static_cast<int>(work.bottom) - _size.cy);
        }
        if (x + _size.cx > work.right)
        {
            x = work.right - _size.cx;
        }
        if (x < work.left)
        {
            x = work.left;
        }
    }
    else
    {
        RECT rc;
        GetWindowRect(hwnd, &rc);
        x = rc.left;
        y = rc.top;
    }
    SetWindowPos(hwnd, HWND_TOPMOST, x, y, _size.cx, _size.cy, SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

void CCandidateWindow::_ApplyVisibility()
{
    HWND hwnd = _GetWnd();
    if (!hwnd)
    {
        return;
    }
    BOOL show = _wantShow && _hasAnchor && !_items.empty() && _size.cx > 0;
    if (show != _shown)
    {
        _shown = show;
        ShowWindow(hwnd, show ? SW_SHOWNA : SW_HIDE);
    }
}

//+---------------------------------------------------------------------------
//
// _WindowProcCallback
//
//----------------------------------------------------------------------------

LRESULT CALLBACK CCandidateWindow::_WindowProcCallback(_In_ HWND wndHandle, UINT uMsg, _In_ WPARAM wParam, _In_ LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_CREATE:
        return 0;

    case WM_ERASEBKGND:
        return 1;   // 整个客户区由 _OnPaint 画，免得闪

    case WM_WINDOWPOSCHANGED:
        _FireMessageToLightDismiss(wndHandle, (WINDOWPOS*)lParam);
        break;

    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dcHandle = BeginPaint(wndHandle, &ps);
            _OnPaint(dcHandle, &ps);
            EndPaint(wndHandle, &ps);
        }
        return 0;

    case WM_SETCURSOR:
        {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(wndHandle, &pt);
            int hit = _renderer.HitTest(pt);
            BOOL clickable = hit >= 0 || (hit == CANDIDATE_HIT_PREVIOUS && _view.hasPrevious) || (hit == CANDIDATE_HIT_NEXT && _view.hasNext);
            SetCursor(LoadCursor(NULL, clickable ? IDC_HAND : IDC_ARROW));
        }
        return 1;

    case WM_MOUSEMOVE:
        {
            POINT point;
            POINTSTOPOINT(point, MAKEPOINTS(lParam));
            _OnMouseMove(point);
        }
        return 0;

    case WM_MOUSELEAVE:
        _trackingMouse = FALSE;
        if (_hover != CANDIDATE_HIT_NONE)
        {
            _hover = CANDIDATE_HIT_NONE;
            InvalidateRect(wndHandle, NULL, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN:
        {
            POINT point;
            POINTSTOPOINT(point, MAKEPOINTS(lParam));
            _OnLButtonDown(point);
        }
        return 0;

    case WM_LBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        return 0;

    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_POINTERACTIVATE:
        return PA_NOACTIVATE;
    }

    return DefWindowProc(wndHandle, uMsg, wParam, lParam);
}

void CCandidateWindow::_OnPaint(_In_ HDC dcHandle, _In_ PAINTSTRUCT *pPaintStruct)
{
    pPaintStruct;
    RECT client = {};
    GetClientRect(_GetWnd(), &client);
    _renderer.Paint(dcHandle, client, _view, _hover);
}

void CCandidateWindow::_OnMouseMove(POINT pt)
{
    HWND hwnd = _GetWnd();
    if (!_trackingMouse)
    {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        _trackingMouse = TrackMouseEvent(&tme);
    }
    int hit = _renderer.HitTest(pt);
    if (hit != _hover)
    {
        _hover = hit;
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

void CCandidateWindow::_OnLButtonDown(POINT pt)
{
    int hit = _renderer.HitTest(pt);
    if (!_pfnCallback)
    {
        return;
    }
    // 回调会上屏或翻页，并可能销毁本窗口，之后不能再碰成员。
    if (hit >= 0 && static_cast<size_t>(hit) < _items.size())
    {
        _pfnCallback(_pObj, CAND_ITEM_SELECT, hit);
    }
    else if (hit == CANDIDATE_HIT_PREVIOUS && _view.hasPrevious)
    {
        _pfnCallback(_pObj, CAND_PAGE_PREVIOUS, 0);
    }
    else if (hit == CANDIDATE_HIT_NEXT && _view.hasNext)
    {
        _pfnCallback(_pObj, CAND_PAGE_NEXT, 0);
    }
}

//+---------------------------------------------------------------------------
//
// 本页的候选
//
//----------------------------------------------------------------------------

void CCandidateWindow::_SetItems(const std::vector<CandidateViewItem> &items, int selection, BOOL hasPrevious, BOOL hasNext)
{
    _items = items;
    _selection = selection;
    _hasPrevious = hasPrevious;
    _hasNext = hasNext;
    _hover = CANDIDATE_HIT_NONE;
}

void CCandidateWindow::_ClearList()
{
    _items.clear();
    _selection = 0;
    _hasPrevious = FALSE;
    _hasNext = FALSE;
    _view.items.clear();
    _hover = CANDIDATE_HIT_NONE;
}

void CCandidateWindow::_SetSelection(_In_ int nIndex)
{
    if (nIndex >= 0 && static_cast<size_t>(nIndex) < _items.size())
    {
        _selection = nIndex;
    }
}

DWORD CCandidateWindow::_GetCandidateString(_In_ int iIndex, _Outptr_result_maybenull_z_ const WCHAR **ppwchCandidateString)
{
    if (iIndex < 0 || static_cast<size_t>(iIndex) >= _items.size())
    {
        *ppwchCandidateString = nullptr;
        return 0;
    }
    *ppwchCandidateString = _items[iIndex].text.c_str();
    return static_cast<DWORD>(_items[iIndex].text.size());
}

HRESULT CCandidateWindow::_GetPageIndex(UINT *pIndex, _In_ UINT uSize, _Inout_ UINT *puPageCnt)
{
    if (pIndex && uSize > 0)
    {
        *pIndex = 0;
    }
    *puPageCnt = 1;
    return uSize >= 1 ? S_OK : S_FALSE;
}

HRESULT CCandidateWindow::_SetPageIndex(UINT *pIndex, _In_ UINT uPageCnt)
{
    pIndex;
    uPageCnt;
    return S_OK;
}

HRESULT CCandidateWindow::_GetCurrentPage(_Inout_ UINT *pCurrentPage)
{
    if (pCurrentPage == nullptr)
    {
        return E_INVALIDARG;
    }
    *pCurrentPage = 0;
    return S_OK;
}

//+---------------------------------------------------------------------------
//
// _FireMessageToLightDismiss：通知辅助技术候选窗的显示、隐藏和变化
//
//----------------------------------------------------------------------------

void CCandidateWindow::_FireMessageToLightDismiss(_In_ HWND wndHandle, _In_ WINDOWPOS *pWndPos)
{
    if (nullptr == pWndPos)
    {
        return;
    }
    BOOL isShowWnd = ((pWndPos->flags & SWP_SHOWWINDOW) != 0);
    BOOL isHide = ((pWndPos->flags & SWP_HIDEWINDOW) != 0);
    BOOL needResize = ((pWndPos->flags & SWP_NOSIZE) == 0);
    BOOL needMove = ((pWndPos->flags & SWP_NOMOVE) == 0);
    BOOL needRedraw = ((pWndPos->flags & SWP_NOREDRAW) == 0);

    if (isShowWnd)
    {
        NotifyWinEvent(EVENT_OBJECT_IME_SHOW, wndHandle, OBJID_CLIENT, CHILDID_SELF);
    }
    else if (isHide)
    {
        NotifyWinEvent(EVENT_OBJECT_IME_HIDE, wndHandle, OBJID_CLIENT, CHILDID_SELF);
    }
    else if (needResize || needMove || needRedraw)
    {
        if (IsWindowVisible(wndHandle))
        {
            NotifyWinEvent(EVENT_OBJECT_IME_CHANGE, wndHandle, OBJID_CLIENT, CHILDID_SELF);
        }
    }
}
