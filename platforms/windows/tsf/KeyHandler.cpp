// THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF
// ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE IMPLIED WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A
// PARTICULAR PURPOSE.
//
// Copyright (c) Microsoft Corporation. All rights reserved
//
// 海峰笔画：把打字规则（hfbh::StrokeEngine）的结果写进文档：先上屏它给出的字，再按它当前的状态
// 写预编辑区（已打的码写成笔形）、开关候选窗。候选窗只放本页的候选，翻页、高亮都由打字规则管。

#include "Private.h"
#include "HfbhSettings.h"
#include "HfbhEngine.h"
#include "Globals.h"
#include "EditSession.h"
#include "SampleIME.h"
#include "CandidateListUIPresenter.h"
#include "CompositionProcessorEngine.h"
#include "KeyHandlerEditSession.h"

//////////////////////////////////////////////////////////////////////
//
// CSampleIME class
//
//////////////////////////////////////////////////////////////////////

//+---------------------------------------------------------------------------
//
// _IsRangeCovered
//
// Returns TRUE if pRangeTest is entirely contained within pRangeCover.
//
//----------------------------------------------------------------------------

BOOL CSampleIME::_IsRangeCovered(TfEditCookie ec, _In_ ITfRange *pRangeTest, _In_ ITfRange *pRangeCover)
{
    LONG lResult = 0;;

    if (FAILED(pRangeCover->CompareStart(ec, pRangeTest, TF_ANCHOR_START, &lResult))
        || (lResult > 0))
    {
        return FALSE;
    }

    if (FAILED(pRangeCover->CompareEnd(ec, pRangeTest, TF_ANCHOR_END, &lResult))
        || (lResult < 0))
    {
        return FALSE;
    }

    return TRUE;
}

//+---------------------------------------------------------------------------
//
// _DeleteCandidateList
//
//----------------------------------------------------------------------------

VOID CSampleIME::_DeleteCandidateList(BOOL isForce, _In_opt_ ITfContext *pContext)
{
    isForce;pContext;

    if (_pCandidateListUIPresenter)
    {
        _pCandidateListUIPresenter->_EndCandidateList();
    }
    _candidateMode = CANDIDATE_NONE;
}

//+---------------------------------------------------------------------------
//
// _HandleComplete：已经写进组合里的字就此上屏
//
//----------------------------------------------------------------------------

HRESULT CSampleIME::_HandleComplete(TfEditCookie ec, _In_ ITfContext *pContext)
{
    _DeleteCandidateList(FALSE, pContext);

    // just terminate the composition
    _TerminateComposition(ec, pContext);

    return S_OK;
}

//+---------------------------------------------------------------------------
//
// _HandleCancel：清掉预编辑区和候选窗，什么也不上屏
//
//----------------------------------------------------------------------------

HRESULT CSampleIME::_HandleCancel(TfEditCookie ec, _In_ ITfContext *pContext)
{
    _RemoveDummyCompositionForComposing(ec, _pComposition);

    _DeleteCandidateList(FALSE, pContext);

    _TerminateComposition(ec, pContext);

    return S_OK;
}

//+---------------------------------------------------------------------------
//
// _ApplyStroke（编辑会话里）
//
//----------------------------------------------------------------------------

namespace
{
    // 本页的候选换成候选窗的条目：提示写成笔形，交叉的加“+”；要换色的段记下起点和长度。
    void BuildViewItems(const std::vector<hfbh::PanelItem> &items, _Out_ std::vector<CandidateViewItem> *out)
    {
        out->clear();
        for (const hfbh::PanelItem &item : items)
        {
            CandidateViewItem v;
            v.text = Hfbh::ToWide(item.text);
            for (char unit : item.hint)
            {
                std::wstring shape = Hfbh::ToWide(hfbh::StrokeEngine::Shape(unit));
                if (item.colorCross && hfbh::StrokeEngine::IsCrossing(unit))
                {
                    v.cross.push_back({ static_cast<UINT32>(v.hint.size()), static_cast<UINT32>(shape.size()) });
                }
                v.hint += shape;
            }
            if (item.more || item.hasLast)
            {
                v.hint += L"\x2026";   // …
            }
            if (item.hasLast)
            {
                v.hint += Hfbh::ToWide(hfbh::StrokeEngine::Shape(item.last));
            }
            out->push_back(std::move(v));
        }
    }
}

HRESULT CSampleIME::_ApplyStroke(TfEditCookie ec, _In_ ITfContext *pContext, const std::wstring &commit)
{
    if (!commit.empty())
    {
        CStringRange text;
        text.Set(commit.c_str(), commit.size());
        if (_IsComposing())
        {
            _AddComposingAndChar(ec, pContext, &text);
            _HandleComplete(ec, pContext);
        }
        else
        {
            _AddCharAndFinalize(ec, pContext, &text);
        }
    }

    // 按打字规则当前的状态显示（会话可能晚于按键执行，以执行时为准）
    BOOL composing = FALSE;
    std::wstring preedit;
    std::vector<CandidateViewItem> items;
    int highlight = 0;
    BOOL hasPrevious = FALSE, hasNext = FALSE;
    if (_pEngine)
    {
        Hfbh::EngineLock lock;
        composing = _pEngine->Composing();
        if (composing)
        {
            preedit = Hfbh::ToWide(_pEngine->Preedit());
            BuildViewItems(_pEngine->PageItems(), &items);
            highlight = _pEngine->Highlight();
            hasPrevious = _pEngine->HasPrevious();
            hasNext = _pEngine->HasNext();
        }
    }

    if (!composing)
    {
        if (_IsComposing() || _candidateMode != CANDIDATE_NONE)
        {
            _HandleCancel(ec, pContext);
        }
        return S_OK;
    }

    if (!_IsComposing())
    {
        _StartComposition(pContext);
    }
    if (!_IsComposing())
    {
        return S_OK;   // 这里开不了组合（只读等），什么也不显示
    }

    CStringRange text;
    text.Set(preedit.c_str(), preedit.size());
    _AddComposingAndChar(ec, pContext, &text);

    return _ShowStrokeCandidates(ec, pContext, items, highlight, hasPrevious, hasNext);
}

//+---------------------------------------------------------------------------
//
// _ShowStrokeCandidates：候选窗没开就开，再换上本页的候选
//
//----------------------------------------------------------------------------

HRESULT CSampleIME::_ShowStrokeCandidates(TfEditCookie ec, _In_ ITfContext *pContext, const std::vector<CandidateViewItem> &items,
                                          int highlight, BOOL hasPrevious, BOOL hasNext)
{
    HRESULT hr = S_OK;

    if ((_candidateMode == CANDIDATE_NONE) && (_pCandidateListUIPresenter))
    {
        // 上一次的候选窗已经收起：重建
        _pCandidateListUIPresenter->_EndCandidateList();
        delete _pCandidateListUIPresenter;
        _pCandidateListUIPresenter = nullptr;
    }

    if (_pCandidateListUIPresenter == nullptr)
    {
        _pCandidateListUIPresenter = new (std::nothrow) CCandidateListUIPresenter(this, Global::AtomCandidateWindow,
            CATEGORY_CANDIDATE,
            _pCompositionProcessorEngine->GetCandidateListIndexRange(),
            FALSE);
        if (!_pCandidateListUIPresenter)
        {
            return E_OUTOFMEMORY;
        }

        _candidateMode = CANDIDATE_INCREMENTAL;

        // we don't cache the document manager object. So get it from pContext.
        ITfDocumentMgr* pDocumentMgr = nullptr;
        if (SUCCEEDED(pContext->GetDocumentMgr(&pDocumentMgr)))
        {
            // get the composition range.
            ITfRange* pRange = nullptr;
            if (SUCCEEDED(_pComposition->GetRange(&pRange)))
            {
                hr = _pCandidateListUIPresenter->_StartCandidateList(_tfClientId, pDocumentMgr, pContext, ec, pRange, _pCompositionProcessorEngine->GetCandidateWindowWidth());
                pRange->Release();
            }
            pDocumentMgr->Release();
        }
    }

    if (_pCandidateListUIPresenter)
    {
        _pCandidateListUIPresenter->_SetItems(items, highlight, hasPrevious, hasNext);
    }
    return hr;
}

//+---------------------------------------------------------------------------
//
// _InvokeStroke：请求编辑会话，上屏 commit 并按打字规则的状态显示；cancel 为真时清掉预编辑区和候选窗
//
//----------------------------------------------------------------------------

HRESULT CSampleIME::_InvokeStroke(_In_ ITfContext *pContext, const std::wstring &commit, BOOL cancel)
{
    if (pContext == nullptr)
    {
        return E_INVALIDARG;
    }

    CKeyHandlerEditSession* pEditSession = new (std::nothrow) CKeyHandlerEditSession(this, pContext, commit, cancel);
    if (pEditSession == nullptr)
    {
        return E_OUTOFMEMORY;
    }

    // Do not specify TF_ES_SYNC so edit session is not invoked on WinWord
    HRESULT hrSession = S_OK;
    HRESULT hr = pContext->RequestEditSession(_tfClientId, pEditSession, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hrSession);

    pEditSession->Release();
    return hr;
}

//+---------------------------------------------------------------------------
//
// _AbandonStroke：清掉已经打的码，不上屏（组合键、点了别处、换了焦点、切换输入法）
//
//----------------------------------------------------------------------------

void CSampleIME::_AbandonStroke(_In_opt_ ITfContext *pContext)
{
    if (_pEngine)
    {
        Hfbh::EngineLock lock;
        _pEngine->Abandon();
    }
    ITfContext *target = _pContext ? _pContext : pContext;   // 组合所在的文档
    if (target && (_IsComposing() || _candidateMode != CANDIDATE_NONE))
    {
        _InvokeStroke(target, std::wstring(), TRUE);
    }
    else if (_candidateMode != CANDIDATE_NONE)
    {
        _DeleteCandidateList(FALSE, nullptr);
    }
}

//+---------------------------------------------------------------------------
//
// _OnCandidateAction：候选窗上点了候选，或点了翻页的箭头
//
//----------------------------------------------------------------------------

HRESULT CSampleIME::_OnCandidateAction(int action, int index)
{
    if (_pEngine == nullptr || _pThreadMgr == nullptr)
    {
        return E_FAIL;
    }

    hfbh::EngineOutcome outcome;
    {
        Hfbh::EngineLock lock;
        if (!_pEngine->Composing())
        {
            return S_OK;
        }
        if (action == CAND_ITEM_SELECT)
        {
            outcome = _pEngine->Choose(index);
        }
        else
        {
            outcome = _pEngine->PageBy(action == CAND_PAGE_NEXT ? 1 : -1);
        }
    }

    ITfContext *pContext = _pContext;
    ITfDocumentMgr *pDocumentMgr = nullptr;
    BOOL release = FALSE;
    if (pContext == nullptr)
    {
        if (FAILED(_pThreadMgr->GetFocus(&pDocumentMgr)) || pDocumentMgr == nullptr)
        {
            return E_FAIL;
        }
        if (FAILED(pDocumentMgr->GetTop(&pContext)) || pContext == nullptr)
        {
            pDocumentMgr->Release();
            return E_FAIL;
        }
        release = TRUE;
    }

    HRESULT hr = E_OUTOFMEMORY;
    CKeyHandlerEditSession *pEditSession = new (std::nothrow) CKeyHandlerEditSession(this, pContext, Hfbh::ToWide(outcome.commit), FALSE);
    if (nullptr != pEditSession)
    {
        HRESULT hrSession = S_OK;
        hr = pContext->RequestEditSession(_tfClientId, pEditSession, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
        if (hrSession == TF_E_SYNCHRONOUS || hrSession == TS_E_READONLY)
        {
            hr = pContext->RequestEditSession(_tfClientId, pEditSession, TF_ES_ASYNC | TF_ES_READWRITE, &hrSession);
        }
        pEditSession->Release();
    }

    if (release)
    {
        pContext->Release();
        pDocumentMgr->Release();
    }
    return hr;
}
