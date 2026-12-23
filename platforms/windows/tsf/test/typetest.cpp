// hfbh-typetest：真的打字，核对最后上屏的字（CI 用，不随安装包发布）。与海峰五笔的 hfwb-typetest 同一套做法，只换了要打的字。
// 先装好海峰笔画，再运行：
//
//   hfbh-typetest           经 TSF 直接交键。软件交键的办法有两种，各打一遍
//   hfbh-typetest window    开一个窗口，真的按键，打进普通编辑框和 RichEdit
//
// 软件交键的办法：按微软的规定，软件先问输入法收不收（TestKeyDown），说收才正式交来（KeyDown）；说不收，
// 这个键就归软件自己处理，不再交来（记事本、WPS 表格都是这样）。也有不问就交的（Chrome、Edge）。
//
// 按键的写法：直接写字符；{K0} 至 {K9} 是小键盘的数字，{K.} 是小键盘的小数点，
// 另有 {BS} {ENTER} {ESC} {LEFT} {SHIFT}（单按一下）{FULL}（Shift+空格，切换全半角）。
//
// 全部通过返回 0，有不对的返回 1；测不了的，如取不到前台窗口、打字中途别的窗口跑到了前面，返回 2。

#include <windows.h>
#include <msctf.h>
#include <textstor.h>
#include <stdio.h>
#include <string>
#include <vector>

static const CLSID kClsid = { 0xe9ef3e59, 0x2f75, 0x4842, { 0xb5, 0xea, 0x5f, 0x05, 0xbf, 0x55, 0x44, 0x33 } };
static const GUID kProfile = { 0xb97d57c0, 0x1aa9, 0x4b9c, { 0xb8, 0x16, 0x32, 0x7c, 0xe4, 0x52, 0x2a, 0x3b } };
static const LANGID kLangid = 0x0804;

static int g_failed = 0;

static std::string Utf8(const std::wstring &s)
{
    std::string out(s.size() * 3 + 1, '\0');
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], static_cast<int>(out.size()), nullptr, nullptr);
    out.resize(n > 0 ? n : 0);
    return out;
}

static void Report(bool ok, const std::string &what)
{
    printf("%s %s\n", ok ? "[通过]" : "[失败]", what.c_str());
    if (!ok)
    {
        g_failed++;
    }
}

static void Pump(DWORD ms)
{
    ULONGLONG until = GetTickCount64() + ms;
    do
    {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(1);
    } while (GetTickCount64() < until);
}

//
// 前台窗口。TSF 只把按键交给前台窗口的输入法，别的窗口跑到前面，这一趟就不算
//

static HWND g_window = nullptr;
static bool g_deactivated = false;

static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE)
    {
        g_deactivated = true;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

static bool Interrupted()
{
    return g_deactivated || GetForegroundWindow() != g_window;
}

//
// 按键
//

struct Key
{
    UINT vk;
    bool shift;
    bool extended;
};

static bool ParseKeys(const wchar_t *text, std::vector<Key> *keys)
{
    static const struct { const wchar_t *name; Key key; } kNamed[] = {
        { L"K.", { VK_DECIMAL, false, false } }, { L"BS", { VK_BACK, false, false } }, { L"ENTER", { VK_RETURN, false, false } }, { L"ESC", { VK_ESCAPE, false, false } },
        { L"LEFT", { VK_LEFT, false, true } }, { L"SHIFT", { VK_SHIFT, false, false } }, { L"FULL", { VK_SPACE, true, false } },
    };
    // 美式键盘，每行是一个键上的两个字符：不按 Shift 的、按着 Shift 的
    static const struct { wchar_t plain; wchar_t shifted; UINT vk; } kKeys[] = {
        { L'1', L'!', '1' }, { L'2', L'@', '2' }, { L'3', L'#', '3' }, { L'4', L'$', '4' }, { L'5', L'%', '5' },
        { L'6', L'^', '6' }, { L'7', L'&', '7' }, { L'8', L'*', '8' }, { L'9', L'(', '9' }, { L'0', L')', '0' },
        { L'-', L'_', VK_OEM_MINUS }, { L'=', L'+', VK_OEM_PLUS }, { L'[', L'{', VK_OEM_4 }, { L']', L'}', VK_OEM_6 },
        { L'\\', L'|', VK_OEM_5 }, { L';', L':', VK_OEM_1 }, { L'\'', L'"', VK_OEM_7 }, { L'`', L'~', VK_OEM_3 },
        { L',', L'<', VK_OEM_COMMA }, { L'.', L'>', VK_OEM_PERIOD }, { L'/', L'?', VK_OEM_2 }, { L' ', L' ', VK_SPACE },
    };
    for (const wchar_t *p = text; *p; p++)
    {
        bool found = false;
        if (*p == L'{')
        {
            const wchar_t *close = wcschr(p, L'}');
            if (!close)
            {
                return false;
            }
            std::wstring name(p + 1, close);
            p = close;
            if (name.size() == 2 && name[0] == L'K' && name[1] >= L'0' && name[1] <= L'9')
            {
                keys->push_back(Key{ static_cast<UINT>(VK_NUMPAD0 + (name[1] - L'0')), false, false });
                found = true;
            }
            for (const auto &k : kNamed)
            {
                if (!found && name == k.name)
                {
                    keys->push_back(k.key);
                    found = true;
                }
            }
        }
        else if ((*p >= L'a' && *p <= L'z') || (*p >= L'A' && *p <= L'Z'))
        {
            bool isUpper = *p <= L'Z';
            keys->push_back(Key{ static_cast<UINT>(isUpper ? *p : *p - L'a' + L'A'), isUpper, false });
            found = true;
        }
        else
        {
            for (const auto &k : kKeys)
            {
                if (!found && (*p == k.plain || *p == k.shifted))
                {
                    keys->push_back(Key{ k.vk, *p != k.plain, false });
                    found = true;
                }
            }
        }
        if (!found)
        {
            return false;
        }
    }
    return true;
}

static LPARAM KeyLParam(const Key &key, bool down)
{
    UINT scan = MapVirtualKeyW(key.vk, MAPVK_VK_TO_VSC);
    LPARAM l = 1 | (static_cast<LPARAM>(scan) << 16) | (key.extended ? 0x01000000 : 0);
    return down ? l : (l | static_cast<LPARAM>(0xC0000000u));
}

//
// 要核对的打字
//

struct Case
{
    const wchar_t *keys;
    const wchar_t *expect;
    const char *what;
};

// 默认的设置：五画，字母键 G H T Y N 打横竖撇点折
static const Case kCases[] = {
    { L"g ",                                    L"一",         "空格上屏" },
    { L"gh ",                                   L"十",         "两笔" },
    { L"gh1",                                   L"十",         "数字选字" },
    { L"gh{BS} ",                               L"一",         "退格去掉一笔" },
    { L"gh{ESC}",                               L"",           "Esc 清掉已打的码" },
    { L"gh{ENTER}",                             L"",           "回车清掉已打的码" },
    { L"ghq ",                                  L"十",         "不是笔画键的字母不理会" },
    { L"{K1}{K2} ",                             L"十",         "小键盘的数字打笔画" },
    { L"{SHIFT}abc,.{SHIFT}g ",                 L"abc,.一",    "单按 Shift 切换中英文" },
    { L"19.6",                                  L"19.6",       "数字后的句点出小数点" },
    { L"1,234.50",                              L"1,234.50",   "数字后的逗号、句点保持英文" },
    { L"12:30",                                 L"12:30",      "数字后的冒号保持英文" },
    { L"g .",                                   L"一。",       "汉字后的句点出句号" },
    { L"g 3.5",                                 L"一3.5",      "汉字后面打小数" },
    { L"<<>>",                                  L"《〈〉》",   "书名号按层次出" },
    { L"gh,g.gh!gh/",                           L"十，一。十！十/", "打码中按标点、符号，先上屏首选再出标点" },
    { L"{FULL}gh/1{FULL}2",                     L"十／１2",    "全角状态" },
};

// 逐项打字。type 清空文字、照着按键、交回上屏的字
template <class Type>
static void RunCases(Type type, bool isRealKeys)
{
    for (const Case &c : kCases)
    {
        if (!isRealKeys && wcsstr(c.keys, L"{FULL}"))
        {
            continue;   // 直接交键时，系统认不出 Shift+空格 这样的组合键
        }
        std::vector<Key> keys;
        std::wstring got = ParseKeys(c.keys, &keys) ? type(keys) : L"（看不懂的按键）";
        if (Interrupted())
        {
            return;
        }
        Report(got == c.expect, std::string(c.what) + "：" + Utf8(c.keys) + " 出“" + Utf8(got) + "”"
            + (got == c.expect ? "" : "，应该是“" + Utf8(c.expect) + "”"));
    }
}

//
// 自己处理文字的软件（ITextStoreACP），文字都在内存里
//

class TextStore : public ITextStoreACP, public ITfContextOwnerCompositionSink
{
public:
    std::wstring text;
    LONG start = 0;
    LONG end = 0;

    // 软件自己改文字，改完告诉输入法
    void Replace(LONG from, LONG to, const std::wstring &with)
    {
        TS_TEXTCHANGE change = { from, to, from + static_cast<LONG>(with.size()) };
        text.replace(from, to - from, with);
        start = end = change.acpNewEnd;
        if (_sink)
        {
            _sink->OnTextChange(0, &change);
            _sink->OnSelectionChange();
        }
    }

    void MoveTo(LONG pos)
    {
        start = end = pos;
        if (_sink)
        {
            _sink->OnSelectionChange();
        }
    }

    // IUnknown（对象一直活到程序结束，不计数）
    STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override
    {
        if (!ppv)
        {
            return E_INVALIDARG;
        }
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITextStoreACP))
        {
            *ppv = static_cast<ITextStoreACP *>(this);
        }
        else if (IsEqualIID(riid, IID_ITfContextOwnerCompositionSink))
        {
            *ppv = static_cast<ITfContextOwnerCompositionSink *>(this);
        }
        return *ppv ? S_OK : E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return 2; }
    STDMETHODIMP_(ULONG) Release() override { return 1; }

    // ITfContextOwnerCompositionSink
    STDMETHODIMP OnStartComposition(ITfCompositionView *, BOOL *pfOk) override { *pfOk = TRUE; return S_OK; }
    STDMETHODIMP OnUpdateComposition(ITfCompositionView *, ITfRange *) override { return S_OK; }
    STDMETHODIMP OnEndComposition(ITfCompositionView *) override { return S_OK; }

    // ITextStoreACP
    STDMETHODIMP AdviseSink(REFIID riid, IUnknown *punk, DWORD) override
    {
        if (!IsEqualIID(riid, IID_ITextStoreACPSink) || !punk)
        {
            return E_INVALIDARG;
        }
        if (_sink)
        {
            _sink->Release();
            _sink = nullptr;
        }
        return punk->QueryInterface(IID_ITextStoreACPSink, reinterpret_cast<void **>(&_sink));
    }
    STDMETHODIMP UnadviseSink(IUnknown *) override
    {
        if (_sink)
        {
            _sink->Release();
            _sink = nullptr;
        }
        return S_OK;
    }
    STDMETHODIMP RequestLock(DWORD flags, HRESULT *phrSession) override
    {
        if (!_sink || !phrSession)
        {
            return E_UNEXPECTED;
        }
        if (_lock)
        {
            if ((flags & TS_LF_SYNC) || (_lock & TS_LF_READWRITE) == TS_LF_READWRITE)
            {
                *phrSession = TS_E_SYNCHRONOUS;
            }
            else
            {
                _upgrade = true;
                *phrSession = TS_S_ASYNC;
            }
            return S_OK;
        }
        _lock = flags;
        *phrSession = _sink->OnLockGranted(flags);
        while (_upgrade)
        {
            _upgrade = false;
            _lock = TS_LF_READWRITE;
            _sink->OnLockGranted(TS_LF_READWRITE);
        }
        _lock = 0;
        return S_OK;
    }
    STDMETHODIMP GetStatus(TS_STATUS *pdcs) override
    {
        pdcs->dwDynamicFlags = 0;
        pdcs->dwStaticFlags = TS_SS_NOHIDDENTEXT;
        return S_OK;
    }
    STDMETHODIMP QueryInsert(LONG from, LONG to, ULONG, LONG *pfrom, LONG *pto) override
    {
        *pfrom = from;
        *pto = to;
        return S_OK;
    }
    STDMETHODIMP GetSelection(ULONG, ULONG count, TS_SELECTION_ACP *selection, ULONG *fetched) override
    {
        *fetched = 0;
        if (count == 0)
        {
            return S_OK;
        }
        selection[0].acpStart = start;
        selection[0].acpEnd = end;
        selection[0].style.ase = TS_AE_END;
        selection[0].style.fInterimChar = FALSE;
        *fetched = 1;
        return S_OK;
    }
    STDMETHODIMP SetSelection(ULONG count, const TS_SELECTION_ACP *selection) override
    {
        if (count != 1 || selection[0].acpStart < 0 || selection[0].acpEnd > static_cast<LONG>(text.size()) || selection[0].acpStart > selection[0].acpEnd)
        {
            return TS_E_INVALIDPOS;
        }
        start = selection[0].acpStart;
        end = selection[0].acpEnd;
        return S_OK;
    }
    STDMETHODIMP GetText(LONG from, LONG to, WCHAR *plain, ULONG plainReq, ULONG *plainRet, TS_RUNINFO *runs, ULONG runReq, ULONG *runRet, LONG *next) override
    {
        LONG length = static_cast<LONG>(text.size());
        if (to == -1)
        {
            to = length;
        }
        if (from < 0 || from > to || to > length)
        {
            return TS_E_INVALIDPOS;
        }
        ULONG n = static_cast<ULONG>(to - from);
        if (plainReq > 0 && n > plainReq)
        {
            n = plainReq;
        }
        if (plainReq > 0 && plain)
        {
            memcpy(plain, text.data() + from, n * sizeof(WCHAR));
        }
        if (plainRet)
        {
            *plainRet = plainReq > 0 ? n : 0;
        }
        if (runRet)
        {
            *runRet = 0;
        }
        if (runReq > 0 && runs && n > 0)
        {
            runs[0].uCount = n;
            runs[0].type = TS_RT_PLAIN;
            *runRet = 1;
        }
        if (next)
        {
            *next = from + static_cast<LONG>(n);
        }
        return S_OK;
    }
    STDMETHODIMP SetText(DWORD, LONG from, LONG to, const WCHAR *with, ULONG count, TS_TEXTCHANGE *change) override
    {
        if (from < 0 || from > to || to > static_cast<LONG>(text.size()))
        {
            return TS_E_INVALIDPOS;
        }
        text.replace(from, to - from, std::wstring(with ? with : L"", count));
        start = from;
        end = from + static_cast<LONG>(count);
        if (change)
        {
            change->acpStart = from;
            change->acpOldEnd = to;
            change->acpNewEnd = end;
        }
        return S_OK;
    }
    STDMETHODIMP GetFormattedText(LONG, LONG, IDataObject **) override { return E_NOTIMPL; }
    STDMETHODIMP GetEmbedded(LONG, REFGUID, REFIID, IUnknown **) override { return E_NOTIMPL; }
    STDMETHODIMP QueryInsertEmbedded(const GUID *, const FORMATETC *, BOOL *insertable) override { *insertable = FALSE; return S_OK; }
    STDMETHODIMP InsertEmbedded(DWORD, LONG, LONG, IDataObject *, TS_TEXTCHANGE *) override { return E_NOTIMPL; }
    STDMETHODIMP InsertTextAtSelection(DWORD flags, const WCHAR *with, ULONG count, LONG *pfrom, LONG *pto, TS_TEXTCHANGE *change) override
    {
        LONG from = start, to = end;
        if (flags & TS_IAS_QUERYONLY)
        {
            if (pfrom) *pfrom = from;
            if (pto) *pto = to;
            return S_OK;
        }
        HRESULT hr = SetText(0, from, to, with, count, change);
        if (SUCCEEDED(hr) && !(flags & TS_IAS_NOQUERY))
        {
            if (pfrom) *pfrom = start;
            if (pto) *pto = end;
        }
        return hr;
    }
    STDMETHODIMP InsertEmbeddedAtSelection(DWORD, IDataObject *, LONG *, LONG *, TS_TEXTCHANGE *) override { return E_NOTIMPL; }
    STDMETHODIMP RequestSupportedAttrs(DWORD, ULONG, const TS_ATTRID *) override { return S_OK; }
    STDMETHODIMP RequestAttrsAtPosition(LONG, ULONG, const TS_ATTRID *, DWORD) override { return S_OK; }
    STDMETHODIMP RequestAttrsTransitioningAtPosition(LONG, ULONG, const TS_ATTRID *, DWORD) override { return S_OK; }
    STDMETHODIMP FindNextAttrTransition(LONG, LONG, ULONG, const TS_ATTRID *, DWORD, LONG *, BOOL *, LONG *) override { return E_NOTIMPL; }
    STDMETHODIMP RetrieveRequestedAttrs(ULONG, TS_ATTRVAL *, ULONG *fetched) override { *fetched = 0; return S_OK; }
    STDMETHODIMP GetEndACP(LONG *pos) override { *pos = static_cast<LONG>(text.size()); return S_OK; }
    STDMETHODIMP GetActiveView(TsViewCookie *view) override { *view = 1; return S_OK; }
    STDMETHODIMP GetACPFromPoint(TsViewCookie, const POINT *, DWORD, LONG *) override { return E_NOTIMPL; }
    STDMETHODIMP GetTextExt(TsViewCookie, LONG, LONG, RECT *rect, BOOL *clipped) override
    {
        SetRect(rect, 200, 200, 210, 220);
        *clipped = FALSE;
        return S_OK;
    }
    STDMETHODIMP GetScreenExt(TsViewCookie, RECT *rect) override { SetRect(rect, 100, 100, 700, 500); return S_OK; }
    STDMETHODIMP GetWnd(TsViewCookie, HWND *hwnd) override { *hwnd = g_window; return S_OK; }

private:
    ITextStoreACPSink *_sink = nullptr;
    DWORD _lock = 0;
    bool _upgrade = false;
};

enum Route
{
    ROUTE_CONTRACT,
    ROUTE_NO_ASK,
};

static const struct { Route route; const char *name; } kRoutes[] = {
    { ROUTE_CONTRACT, "先问，说不收就不再交" },
    { ROUTE_NO_ASK, "不问就交" },
};

class DirectTyper
{
public:
    DirectTyper(ITfKeystrokeMgr *mgr, TextStore *store, Route route) : _mgr(mgr), _store(store), _route(route) {}

    void Type(const std::vector<Key> &keys)
    {
        for (const Key &key : keys)
        {
            if (key.shift)
            {
                Stroke(Key{ VK_SHIFT, false, false }, true);
            }
            Stroke(key, true);
            Stroke(key, false);
            if (key.shift)
            {
                Stroke(Key{ VK_SHIFT, false, false }, false);
            }
            Pump(2);
        }
    }

private:
    static void SetKeyState(UINT vk, bool down)
    {
        BYTE state[256] = {};
        GetKeyboardState(state);
        state[vk] = down ? 0x80 : 0;
        if (vk == VK_SHIFT)
        {
            state[VK_LSHIFT] = state[vk];
        }
        SetKeyboardState(state);
    }

    void Stroke(const Key &key, bool down)
    {
        SetKeyState(key.vk, down);
        LPARAM lParam = KeyLParam(key, down);
        BOOL eaten = TRUE;
        if (_route == ROUTE_CONTRACT)
        {
            down ? _mgr->TestKeyDown(key.vk, lParam, &eaten) : _mgr->TestKeyUp(key.vk, lParam, &eaten);
        }
        if (eaten)
        {
            down ? _mgr->KeyDown(key.vk, lParam, &eaten) : _mgr->KeyUp(key.vk, lParam, &eaten);
        }
        if (down && !eaten)
        {
            AppHandles(key);
        }
    }

    // 输入法不收的键，软件自己处理
    void AppHandles(const Key &key)
    {
        LONG pos = _store->start;
        if (key.vk == VK_LEFT || key.vk == VK_RIGHT)
        {
            LONG to = pos + (key.vk == VK_LEFT ? -1 : 1);
            if (to >= 0 && to <= static_cast<LONG>(_store->text.size()))
            {
                _store->MoveTo(to);
            }
            return;
        }
        BYTE state[256] = {};
        GetKeyboardState(state);
        WCHAR ch[4] = {};
        if (ToUnicode(key.vk, MapVirtualKeyW(key.vk, MAPVK_VK_TO_VSC), state, ch, 4, 0) != 1)
        {
            return;
        }
        if (ch[0] == L'\b')
        {
            if (pos > 0)
            {
                _store->Replace(pos - 1, pos, L"");
            }
        }
        else if (ch[0] >= 0x20)
        {
            _store->Replace(_store->start, _store->end, std::wstring(1, ch[0]));
        }
    }

    ITfKeystrokeMgr *_mgr;
    TextStore *_store;
    Route _route;
};

//
// 真的按键
//

static void SendStroke(UINT vk, bool extended, bool down)
{
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = static_cast<WORD>(vk);
    input.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    input.ki.dwFlags = (extended ? KEYEVENTF_EXTENDEDKEY : 0) | (down ? 0 : KEYEVENTF_KEYUP);
    SendInput(1, &input, sizeof(input));
}

static void SendKeys(const std::vector<Key> &keys)
{
    for (const Key &key : keys)
    {
        if (key.shift) SendStroke(VK_SHIFT, false, true);
        SendStroke(key.vk, key.extended, true);
        Pump(10);
        SendStroke(key.vk, key.extended, false);
        if (key.shift) SendStroke(VK_SHIFT, false, false);
        Pump(20);
    }
}

static std::wstring WindowText(HWND hwnd)
{
    int n = GetWindowTextLengthW(hwnd);
    std::wstring s(n + 1, L'\0');
    n = GetWindowTextW(hwnd, &s[0], n + 1);
    s.resize(n);
    return s;
}

//
// 切换到海峰笔画
//

static HRESULT ActivateHaifengBihua(DWORD flags)
{
    ITfInputProcessorProfileMgr *profileMgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER, IID_ITfInputProcessorProfileMgr, reinterpret_cast<void **>(&profileMgr));
    if (FAILED(hr))
    {
        return hr;
    }
    hr = profileMgr->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR, kLangid, kClsid, kProfile, nullptr, flags | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
    profileMgr->Release();
    return hr;
}

static bool HaifengBihuaActive(ITfThreadMgrEx *threadMgr)
{
    ITfFunctionProvider *provider = nullptr;
    HRESULT hr = threadMgr->GetFunctionProvider(kClsid, &provider);
    if (provider)
    {
        provider->Release();
    }
    return SUCCEEDED(hr) && provider;
}

static long CompartmentValue(IUnknown *owner, REFGUID guid)
{
    long value = -1;
    ITfCompartmentMgr *mgr = nullptr;
    if (owner && SUCCEEDED(owner->QueryInterface(IID_ITfCompartmentMgr, reinterpret_cast<void **>(&mgr))))
    {
        ITfCompartment *compartment = nullptr;
        if (SUCCEEDED(mgr->GetCompartment(guid, &compartment)))
        {
            VARIANT var;
            VariantInit(&var);
            if (compartment->GetValue(&var) == S_OK && var.vt == VT_I4)
            {
                value = var.lVal;
            }
            compartment->Release();
        }
        mgr->Release();
    }
    return value;
}

// 开一个窗口，放到最前面。给了文档的，窗口拿到焦点时，系统就把焦点交给这个文档
static HWND CreateFrontWindow(ITfThreadMgr *threadMgr, ITfDocumentMgr *docMgr)
{
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"hfbh-typetest";
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"hfbh-typetest", WS_OVERLAPPEDWINDOW, 100, 100, 640, 360, nullptr, nullptr, wc.hInstance, nullptr);
    g_window = hwnd;
    if (docMgr)
    {
        ITfDocumentMgr *previous = nullptr;
        threadMgr->AssociateFocus(hwnd, docMgr, &previous);
        if (previous)
        {
            previous->Release();
        }
    }
    ShowWindow(hwnd, SW_SHOWNORMAL);
    for (int i = 0; i < 20 && GetForegroundWindow() != hwnd; i++)
    {
        SendStroke(VK_ESCAPE, false, true);     // 开始菜单开着的话，先收起来
        SendStroke(VK_ESCAPE, false, false);
        // 系统不让后台程序抢前台；先按一下 Alt，就让了
        SendStroke(VK_MENU, false, true);
        SendStroke(VK_MENU, false, false);
        SetForegroundWindow(hwnd);
        Pump(100);
    }
    if (GetForegroundWindow() == hwnd)
    {
        g_deactivated = false;
        return hwnd;
    }
    HWND front = GetForegroundWindow();
    wchar_t cls[100] = {};
    if (front)
    {
        GetClassNameW(front, cls, ARRAYSIZE(cls));
    }
    printf("取不到前台窗口，打字测不了。现在的前台：类 %s，标题 %s\n", Utf8(cls).c_str(), front ? Utf8(WindowText(front)).c_str() : "");
    DestroyWindow(hwnd);
    return nullptr;
}

static int TestDirect()
{
    // 照 Chrome 的次序：先激活 TSF 和输入法，再出窗口。窗口刚拿到焦点时，系统会把转换模式清成 0，输入法不该跟着变成英文
    ITfThreadMgrEx *threadMgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_ThreadMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfThreadMgrEx, reinterpret_cast<void **>(&threadMgr));
    TfClientId clientId = TF_CLIENTID_NULL;
    if (FAILED(hr) || FAILED(threadMgr->ActivateEx(&clientId, 0)))
    {
        printf("取不到 TSF 线程管理器（0x%08lX）\n", static_cast<unsigned long>(hr));
        return 2;
    }
    ITfTextInputProcessorEx *tip = nullptr;
    hr = ActivateHaifengBihua(TF_IPPMF_FORSESSION);    // 只换本进程的，窗口拿到焦点时又会被系统换回去
    Pump(500);
    if (FAILED(hr) || !HaifengBihuaActive(threadMgr))
    {
        // 键盘配置管理不可用，就自己建一个文本服务对象来激活
        printf("键盘配置切换不了（0x%08lX），直接激活文本服务\n", static_cast<unsigned long>(hr));
        hr = CoCreateInstance(kClsid, nullptr, CLSCTX_INPROC_SERVER, IID_ITfTextInputProcessorEx, reinterpret_cast<void **>(&tip));
        if (SUCCEEDED(hr))
        {
            hr = tip->ActivateEx(threadMgr, clientId, 0);
        }
        if (FAILED(hr))
        {
            printf("激活不了海峰笔画（0x%08lX）\n", static_cast<unsigned long>(hr));
            return 2;
        }
        Pump(200);
    }

    TextStore store;
    ITfDocumentMgr *docMgr = nullptr;
    ITfContext *context = nullptr;
    TfEditCookie cookie = 0;
    hr = threadMgr->CreateDocumentMgr(&docMgr);
    if (SUCCEEDED(hr))
    {
        hr = docMgr->CreateContext(clientId, 0, static_cast<ITextStoreACP *>(&store), &context, &cookie);
    }
    if (SUCCEEDED(hr))
    {
        hr = docMgr->Push(context);
    }
    if (FAILED(hr))
    {
        printf("建不起文档（0x%08lX）\n", static_cast<unsigned long>(hr));
        return 2;
    }
    HWND hwnd = CreateFrontWindow(threadMgr, docMgr);
    if (!hwnd)
    {
        return 2;
    }
    Pump(500);

    ITfKeystrokeMgr *keystrokes = nullptr;
    threadMgr->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void **>(&keystrokes));
    CLSID foreground = {};
    hr = keystrokes->GetForeground(&foreground);
    if (FAILED(hr) || !IsEqualCLSID(foreground, kClsid))
    {
        printf("按键交不到海峰笔画手里（0x%08lX），打字测不了\n", static_cast<unsigned long>(hr));
        return 2;
    }

    Report(CompartmentValue(threadMgr, GUID_COMPARTMENT_KEYBOARD_OPENCLOSE) == 1, "先激活输入法、后出窗口，一开始也是中文状态");

    for (const auto &route : kRoutes)
    {
        if (Interrupted())
        {
            break;
        }
        printf("----- 软件交键的办法：%s -----\n", route.name);
        DirectTyper typer(keystrokes, &store, route.route);
        RunCases([&](const std::vector<Key> &keys)
        {
            typer.Type(std::vector<Key>{ Key{ VK_ESCAPE, false, false }, Key{ VK_LEFT, false, true } });    // 每项从头开始
            store.Replace(0, static_cast<LONG>(store.text.size()), L"");
            typer.Type(keys);
            Pump(10);
            return store.text;
        }, false);
    }
    bool isInterrupted = Interrupted();

    if (tip)
    {
        tip->Deactivate();
        tip->Release();
    }
    keystrokes->Release();
    docMgr->Pop(TF_POPF_ALL);
    context->Release();
    docMgr->Release();
    threadMgr->Deactivate();
    threadMgr->Release();
    DestroyWindow(hwnd);
    return isInterrupted ? 2 : 0;
}

static int TestWindow()
{
    LoadLibraryW(L"msftedit.dll");
    HWND hwnd = CreateFrontWindow(nullptr, nullptr);
    if (!hwnd)
    {
        return 2;
    }
    HINSTANCE instance = GetModuleHandleW(nullptr);
    struct { const char *name; HWND hwnd; } boxes[] = {
        { "普通编辑框", CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 10, 10, 600, 30, hwnd, nullptr, instance, nullptr) },
        { "RichEdit", CreateWindowExW(WS_EX_CLIENTEDGE, L"RICHEDIT50W", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 10, 60, 600, 40, hwnd, nullptr, instance, nullptr) },
    };
    HRESULT hr = ActivateHaifengBihua(TF_IPPMF_FORPROCESS);
    if (FAILED(hr))
    {
        printf("键盘配置切换不了（0x%08lX），打字测不了\n", static_cast<unsigned long>(hr));
        return 2;
    }
    Pump(1000);
    for (const auto &box : boxes)
    {
        if (Interrupted())
        {
            break;
        }
        printf("----- %s -----\n", box.name);
        if (!box.hwnd)
        {
            Report(false, "建不起输入框");
            continue;
        }
        SetFocus(box.hwnd);
        Pump(300);
        RunCases([&](const std::vector<Key> &keys)
        {
            SendKeys(std::vector<Key>{ Key{ VK_ESCAPE, false, false }, Key{ VK_LEFT, false, true } });     // 每项从头开始
            SetWindowTextW(box.hwnd, L"");
            SendKeys(keys);
            Pump(60);
            return WindowText(box.hwnd);
        }, true);
    }
    bool isInterrupted = Interrupted();
    DestroyWindow(hwnd);
    return isInterrupted ? 2 : 0;
}

int wmain(int argc, wchar_t **argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetConsoleOutputCP(CP_UTF8);
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr))
    {
        printf("COM 初始化不了（0x%08lX）\n", static_cast<unsigned long>(hr));
        return 2;
    }
    int code = (argc > 1 && wcscmp(argv[1], L"window") == 0) ? TestWindow() : TestDirect();
    if (code == 2 && g_deactivated)
    {
        printf("打字中途别的窗口跑到了前面，这一趟不算\n");
    }
    if (code == 0)
    {
        printf(g_failed ? "有 %d 项失败\n" : "全部通过\n", g_failed);
        code = g_failed ? 1 : 0;
    }
    CoUninitialize();
    return code;
}
