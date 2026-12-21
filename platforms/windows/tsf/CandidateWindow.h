// THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF
// ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE IMPLIED WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A
// PARTICULAR PURPOSE.
//
// Copyright (c) Microsoft Corporation. All rights reserved
//
// 候选窗照搬海峰五笔：系统输入法样式（可横排、竖排），排版绘制见 CandidateRenderer。
// 没有候选时自动隐藏；位置跟随编码所在处，贴近屏幕边缘时改到上方。
// 海峰笔画：只放本页的候选；翻页、高亮由打字规则（hfbh::StrokeEngine）管，点了候选或翻页箭头都回调给输入法。

#pragma once

#include "private.h"
#include "BaseWindow.h"
#include "CandidateRenderer.h"
#include "SampleIMEBaseStructure.h"

enum CANDWND_ACTION
{
    CAND_ITEM_SELECT,       // 点了本页第 index 个候选
    CAND_PAGE_PREVIOUS,     // 点了往前翻的箭头
    CAND_PAGE_NEXT          // 点了往后翻的箭头
};

typedef HRESULT (*CANDWNDCALLBACK)(void *pv, enum CANDWND_ACTION action, int index);

class CCandidateWindow : public CBaseWindow
{
public:
    CCandidateWindow(_In_ CANDWNDCALLBACK pfnCallback, _In_ void *pv, _In_ CCandidateRange *pIndexRange, _In_ BOOL isStoreAppMode);
    virtual ~CCandidateWindow();

    BOOL _Create(ATOM atom, _In_ UINT wndWidth, _In_opt_ HWND parentWndHandle);

    void _Move(int x, int y);
    void _Show(BOOL isShowWnd);
    virtual void _InvalidateRect();

    // 编码在屏幕上的位置（屏幕坐标），候选窗放在它下方。
    void _SetAnchorRect(_In_ const RECT *prcTextExtent);

    VOID _SetTextColor(_In_ COLORREF crColor, _In_ COLORREF crBkColor) { crColor; crBkColor; }
    VOID _SetFillColor(_In_ HBRUSH hBrush) { hBrush; }

    LRESULT CALLBACK _WindowProcCallback(_In_ HWND wndHandle, UINT uMsg, _In_ WPARAM wParam, _In_ LPARAM lParam);
    void _OnPaint(_In_ HDC dcHandle, _In_ PAINTSTRUCT *pps);
    void _OnLButtonDown(POINT pt);
    void _OnLButtonUp(POINT pt) { pt; }
    void _OnMouseMove(POINT pt);

    // 换上本页的候选、高亮的序号和两个翻页箭头能不能点。
    void _SetItems(const std::vector<CandidateViewItem> &items, int selection, BOOL hasPrevious, BOOL hasNext);
    void _ClearList();
    UINT _GetCount()
    {
        return static_cast<UINT>(_items.size());
    }
    UINT _GetSelection()
    {
        return _selection < 0 ? 0 : static_cast<UINT>(_selection);
    }
    void _SetSelection(_In_ int nIndex);

    DWORD _GetCandidateString(_In_ int iIndex, _Outptr_result_maybenull_z_ const WCHAR **ppwchCandidateString);

    // 只有本页一页
    HRESULT _GetPageIndex(UINT *pIndex, _In_ UINT uSize, _Inout_ UINT *puPageCnt);
    HRESULT _SetPageIndex(UINT *pIndex, _In_ UINT uPageCnt);
    HRESULT _GetCurrentPage(_Inout_ UINT *pCurrentPage);

private:
    void _BuildView(_Out_ CandidateView *pView);
    void _Relayout();
    void _PlaceWindow(UINT dpi);
    void _ApplyVisibility();
    void _FireMessageToLightDismiss(_In_ HWND wndHandle, _In_ WINDOWPOS *pWndPos);

private:
    std::vector<CandidateViewItem> _items;
    int _selection;
    BOOL _hasPrevious;
    BOOL _hasNext;

    CCandidateRange* _pIndexRange;
    CANDWNDCALLBACK _pfnCallback;
    void* _pObj;
    BOOL _isStoreAppMode;

    CCandidateRenderer _renderer;
    CandidateView _view;
    SIZE _size;
    RECT _anchor;
    BOOL _hasAnchor;
    BOOL _wantShow;
    BOOL _shown;
    BOOL _roundedByDwm;
    int _hover;
    BOOL _trackingMouse;
};
