// THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF
// ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE IMPLIED WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A
// PARTICULAR PURPOSE.
//
// Copyright (c) Microsoft Corporation. All rights reserved

#include "Private.h"
#include "Globals.h"
#include "SampleIME.h"
#include "CompositionProcessorEngine.h"

BOOL CSampleIME::VerifySampleIMECLSID(_In_ REFCLSID clsid)
{
    if (IsEqualCLSID(clsid, Global::SampleIMECLSID))
    {
        return TRUE;
    }
    return FALSE;
}

//+---------------------------------------------------------------------------
//
// ITfActiveLanguageProfileNotifySink::OnActivated
//
// Sink called by the framework when changes activate language profile.
//----------------------------------------------------------------------------

STDAPI CSampleIME::OnActivated(_In_ REFCLSID clsid, _In_ REFGUID guidProfile, _In_ BOOL isActivated)
{
	guidProfile;

    if (FALSE == VerifySampleIMECLSID(clsid))
    {
        return S_OK;
    }

    if (isActivated)
    {
        _AddTextProcessorEngine(guidProfile);
    }

    if (nullptr == _pCompositionProcessorEngine)
    {
        return S_OK;
    }

    if (isActivated)
    {
        _pCompositionProcessorEngine->ShowAllLanguageBarIcons();

        _pCompositionProcessorEngine->ConversionModeCompartmentUpdated(_pThreadMgr);
    }
    else
    {
        _AbandonStroke(_pContext);
        _DeleteCandidateList(FALSE, nullptr);

        _pCompositionProcessorEngine->HideAllLanguageBarIcons();
    }

    return S_OK;
}

//+---------------------------------------------------------------------------
//
// _InitActiveLanguageProfileNotifySink
//
// Advise a active language profile notify sink.
//----------------------------------------------------------------------------

BOOL CSampleIME::_InitActiveLanguageProfileNotifySink()
{
    ITfSource* pSource = nullptr;
    BOOL ret = FALSE;

    if (_pThreadMgr->QueryInterface(IID_ITfSource, (void **)&pSource) != S_OK)
    {
        return ret;
    }

    if (pSource->AdviseSink(IID_ITfActiveLanguageProfileNotifySink, (ITfActiveLanguageProfileNotifySink *)this, &_activeLanguageProfileNotifySinkCookie) != S_OK)
    {
        _activeLanguageProfileNotifySinkCookie = TF_INVALID_COOKIE;
        goto Exit;
    }

    ret = TRUE;

Exit:
    pSource->Release();
    return ret;
}

//+---------------------------------------------------------------------------
//
// _UninitActiveLanguageProfileNotifySink
//
// Unadvise a active language profile notify sink.  Assumes we have advised one already.
//----------------------------------------------------------------------------

void CSampleIME::_UninitActiveLanguageProfileNotifySink()
{
    ITfSource* pSource = nullptr;

    if (_activeLanguageProfileNotifySinkCookie == TF_INVALID_COOKIE)
    {
        return; // never Advised
    }

    if (_pThreadMgr->QueryInterface(IID_ITfSource, (void **)&pSource) == S_OK)
    {
        pSource->UnadviseSink(_activeLanguageProfileNotifySinkCookie);
        pSource->Release();
    }

    _activeLanguageProfileNotifySinkCookie = TF_INVALID_COOKIE;
}


//+---------------------------------------------------------------------------
//
// ITfInputProcessorProfileActivationSink::OnActivated
//
// 旧式的 ITfActiveLanguageProfileNotifySink 在新版 Windows 上不一定通知，键盘配置激活时
// 在这里显示语言栏图标、同步输入状态。
//----------------------------------------------------------------------------

STDAPI CSampleIME::OnActivated(DWORD dwProfileType, LANGID langid, _In_ REFCLSID clsid, _In_ REFGUID catid, _In_ REFGUID guidProfile, HKL hkl, DWORD dwFlags)
{
    langid;
    catid;
    hkl;

    if (dwProfileType != TF_PROFILETYPE_INPUTPROCESSOR || !VerifySampleIMECLSID(clsid))
    {
        return S_OK;
    }
    if ((dwFlags & TF_IPSINK_FLAG_ACTIVE) == 0)
    {
        return S_OK;
    }

    _AddTextProcessorEngine(guidProfile);
    if (_pCompositionProcessorEngine)
    {
        _pCompositionProcessorEngine->ShowAllLanguageBarIcons();
        _pCompositionProcessorEngine->ConversionModeCompartmentUpdated(_pThreadMgr);
    }
    return S_OK;
}

BOOL CSampleIME::_InitProfileActivationSink()
{
    ITfSource* pSource = nullptr;
    if (_pThreadMgr->QueryInterface(IID_ITfSource, (void **)&pSource) != S_OK)
    {
        return FALSE;
    }
    BOOL ret = TRUE;
    if (pSource->AdviseSink(IID_ITfInputProcessorProfileActivationSink, (ITfInputProcessorProfileActivationSink *)this, &_profileActivationSinkCookie) != S_OK)
    {
        _profileActivationSinkCookie = TF_INVALID_COOKIE;
        ret = FALSE;
    }
    pSource->Release();
    return ret;
}

void CSampleIME::_UninitProfileActivationSink()
{
    if (_profileActivationSinkCookie == TF_INVALID_COOKIE)
    {
        return;
    }
    ITfSource* pSource = nullptr;
    if (_pThreadMgr && _pThreadMgr->QueryInterface(IID_ITfSource, (void **)&pSource) == S_OK)
    {
        pSource->UnadviseSink(_profileActivationSinkCookie);
        pSource->Release();
    }
    _profileActivationSinkCookie = TF_INVALID_COOKIE;
}
