// THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF
// ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE IMPLIED WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A
// PARTICULAR PURPOSE.
//
// Copyright (c) Microsoft Corporation. All rights reserved
//
// 海峰笔画：按键交给打字规则（hfbh::StrokeEngine）以后，在编辑会话里先上屏它给出的字，再按它当前的状态
// 写预编辑区、开关候选窗。会话可能稍后才执行，所以上屏的字随会话带着，显示的总是执行时打字规则的状态。

#pragma once

#include <string>

#include "EditSession.h"
#include "Globals.h"

class CKeyHandlerEditSession : public CEditSessionBase
{
public:
    CKeyHandlerEditSession(CSampleIME *pTextService, ITfContext *pContext, const std::wstring &commit, BOOL cancel)
        : CEditSessionBase(pTextService, pContext), _commit(commit), _cancel(cancel)
    {
    }

    // ITfEditSession
    STDMETHODIMP DoEditSession(TfEditCookie ec);

private:
    std::wstring _commit;   // 先上屏的字（可以为空）
    BOOL _cancel;           // 清掉预编辑区和候选窗，什么也不上屏（组合键、点了别处）
};
