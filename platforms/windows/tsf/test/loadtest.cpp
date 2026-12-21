// hfbh-loadtest：在本进程的架构下检查海峰笔画输入法能否载入、创建和激活（照搬海峰五笔的 hfwb-loadtest）。装好输入法后在 CI 里运行，
// 分别以 x86、x64、Arm64 版运行，就能核对 32 位、64 位、Arm 程序里输入法是否可用。
//
//   hfbh-loadtest [DLL 路径]
//
// 依次检查：
//   1. 直接载入 DLL 文件（给了路径时），取 DllGetClassObject 并创建文本服务对象；
//   2. 按注册表经 COM 创建文本服务对象（InprocServer32 指向的文件须能载入本进程）；
//   3. 查键盘配置的注册与启用状态；
//   4. 像用户按 Win+空格 那样，让 TSF 在本进程切换到海峰笔画（由 TSF 调用文本服务的 ActivateEx），
//      再核对它确实已激活；
//   5. 像用户右键单击任务栏上的“中/英”图标那样调用该按钮的 OnClick，核对菜单弹出、里面有“海峰笔画设置…”；
//   6. 经 ITfFnConfigure::Show（系统的输入法“选项”按钮用的接口）打开设置程序，核对设置窗口出现后关掉。
// Windows Server 上 TSF 的键盘配置管理不可用（GetProfile 返回 E_FAIL），3、4、5 项跳过。
// 全部通过返回 0，否则返回 1。

#include <windows.h>
#include <msctf.h>
#include <ctffunc.h>
#include <stdio.h>
#include <wchar.h>
#include <VersionHelpers.h>

static const CLSID kClsid = { 0xe9ef3e59, 0x2f75, 0x4842, { 0xb5, 0xea, 0x5f, 0x05, 0xbf, 0x55, 0x44, 0x33 } };  // {E9EF3E59-2F75-4842-B5EA-5F05BF554433}
static const GUID kProfile = { 0xb97d57c0, 0x1aa9, 0x4b9c, { 0xb8, 0x16, 0x32, 0x7c, 0xe4, 0x52, 0x2a, 0x3b } };  // {B97D57C0-1AA9-4B9C-B816-327CE4522A3B}
static const LANGID kLangid = 0x0804;

static int g_failed = 0;
static const wchar_t *g_dllPath = nullptr;

static void Step(const char *what)
{
    printf("  …%s\n", what);
}

static void Report(bool ok, const char *what, HRESULT hr = S_OK)
{
    if (ok)
    {
        printf("[通过] %s\n", what);
    }
    else
    {
        printf("[失败] %s（0x%08lX）\n", what, static_cast<unsigned long>(hr));
        g_failed++;
    }
}

static const char *ProcessArch()
{
#if defined(_M_ARM64EC)
    return "Arm64EC";
#elif defined(_M_ARM64)
    return "Arm64";
#elif defined(_M_X64)
    return "x64";
#elif defined(_M_IX86)
    return "x86";
#else
    return "?";
#endif
}

static const char *NativeArch()
{
    typedef BOOL (WINAPI *PFN)(HANDLE, USHORT *, USHORT *);
    PFN isWow64Process2 = reinterpret_cast<PFN>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2"));
    USHORT process = 0, native = 0;
    if (!isWow64Process2 || !isWow64Process2(GetCurrentProcess(), &process, &native))
    {
        return "?";
    }
    switch (native)
    {
    case IMAGE_FILE_MACHINE_AMD64: return "x64";
    case IMAGE_FILE_MACHINE_ARM64: return "Arm64";
    case IMAGE_FILE_MACHINE_I386:  return "x86";
    default:                       return "?";
    }
}

static void TestDirectLoad(const wchar_t *path)
{
    Step("LoadLibraryEx");
    HMODULE module = LoadLibraryExW(path, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    Report(module != nullptr, "直接载入 DLL 文件", HRESULT_FROM_WIN32(GetLastError()));
    if (!module)
    {
        return;
    }
    typedef HRESULT (STDAPICALLTYPE *PFN_GETCLASSOBJECT)(REFCLSID, REFIID, void **);
    PFN_GETCLASSOBJECT getClassObject = reinterpret_cast<PFN_GETCLASSOBJECT>(GetProcAddress(module, "DllGetClassObject"));
    Report(getClassObject != nullptr, "找到 DllGetClassObject");
    if (!getClassObject)
    {
        return;
    }
    IClassFactory *factory = nullptr;
    Step("DllGetClassObject");
    HRESULT hr = getClassObject(kClsid, IID_IClassFactory, reinterpret_cast<void **>(&factory));
    Report(SUCCEEDED(hr) && factory, "取得类工厂", hr);
    if (factory)
    {
        ITfTextInputProcessorEx *tip = nullptr;
        Step("IClassFactory::CreateInstance");
        hr = factory->CreateInstance(nullptr, IID_ITfTextInputProcessorEx, reinterpret_cast<void **>(&tip));
        Report(SUCCEEDED(hr) && tip, "由类工厂创建文本服务对象", hr);
        if (tip)
        {
            Step("Release");
            tip->Release();
        }
        factory->Release();
    }
}

static void TestCreate()
{
    ITfTextInputProcessorEx *tip = nullptr;
    Step("CoCreateInstance(海峰笔画)");
    HRESULT hr = CoCreateInstance(kClsid, nullptr, CLSCTX_INPROC_SERVER, IID_ITfTextInputProcessorEx, reinterpret_cast<void **>(&tip));
    Report(SUCCEEDED(hr) && tip, "按注册表经 COM 创建文本服务对象", hr);
    if (tip)
    {
        tip->Release();
    }
}

// 右键菜单测试：另开一个线程等本线程弹出的菜单窗口，读出菜单项后按 Esc 关掉
struct MenuWatch
{
    DWORD threadId;
    HWND menuWindow;
    LONG appeared;
    LONG hasSettings;
    LONG items;
};

static BOOL CALLBACK FindMenuWindow(HWND hwnd, LPARAM param)
{
    MenuWatch *watch = reinterpret_cast<MenuWatch *>(param);
    wchar_t className[16] = {};
    GetClassNameW(hwnd, className, ARRAYSIZE(className));
    if (wcscmp(className, L"#32768") == 0 && IsWindowVisible(hwnd) &&
        GetWindowThreadProcessId(hwnd, nullptr) == watch->threadId)
    {
        watch->menuWindow = hwnd;
        return FALSE;
    }
    return TRUE;
}

static DWORD WINAPI WatchMenu(LPVOID param)
{
    MenuWatch *watch = static_cast<MenuWatch *>(param);
    for (int i = 0; i < 200 && !watch->menuWindow; i++)   // 至多等 10 秒
    {
        EnumWindows(FindMenuWindow, reinterpret_cast<LPARAM>(watch));
        if (!watch->menuWindow)
        {
            Sleep(50);
        }
    }
    if (!watch->menuWindow)
    {
        return 0;
    }
    watch->appeared = 1;
    HMENU menu = reinterpret_cast<HMENU>(SendMessageW(watch->menuWindow, MN_GETHMENU, 0, 0));
    int count = menu ? GetMenuItemCount(menu) : 0;
    watch->items = count;
    for (int k = 0; k < count; k++)
    {
        wchar_t text[128] = {};
        if (GetMenuStringW(menu, k, text, ARRAYSIZE(text), MF_BYPOSITION) > 0)
        {
            char utf8[512] = {};
            WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8), nullptr, nullptr);
            printf("       菜单项：%s\n", utf8);
            if (wcsstr(text, L"海峰笔画设置"))
            {
                watch->hasSettings = 1;
            }
        }
    }
    for (int i = 0; i < 20 && IsWindow(watch->menuWindow) && IsWindowVisible(watch->menuWindow); i++)
    {
        PostMessageW(watch->menuWindow, WM_KEYDOWN, VK_ESCAPE, 0);
        PostMessageW(watch->menuWindow, WM_KEYUP, VK_ESCAPE, 0);
        Sleep(100);
    }
    return 0;
}

static void TestMenu(ITfThreadMgr *threadMgr)
{
    ITfLangBarItemMgr *itemMgr = nullptr;
    HRESULT hr = threadMgr->QueryInterface(IID_ITfLangBarItemMgr, reinterpret_cast<void **>(&itemMgr));
    Report(SUCCEEDED(hr) && itemMgr, "取得语言栏项目管理器", hr);
    if (!itemMgr)
    {
        return;
    }
    ITfLangBarItem *item = nullptr;
    hr = itemMgr->GetItem(GUID_LBI_INPUTMODE, &item);
    Report(SUCCEEDED(hr) && item, "找到任务栏上的“中/英”按钮", hr);
    ITfLangBarItemButton *button = nullptr;
    if (item)
    {
        item->QueryInterface(IID_ITfLangBarItemButton, reinterpret_cast<void **>(&button));
    }
    if (button)
    {
        MenuWatch watch = { GetCurrentThreadId(), nullptr, 0, 0, 0 };
        HANDLE watcher = CreateThread(nullptr, 0, WatchMenu, &watch, 0, nullptr);
        POINT pt = { 300, 300 };
        RECT area = { 290, 290, 310, 310 };
        Step("右键单击“中/英”按钮（OnClick）");
        hr = button->OnClick(TF_LBI_CLK_RIGHT, pt, &area);
        if (watcher)
        {
            WaitForSingleObject(watcher, 15000);
            CloseHandle(watcher);
        }
        Report(SUCCEEDED(hr) && watch.appeared, "右键菜单弹出", hr);
        Report(watch.hasSettings != 0, "菜单里有“海峰笔画设置…”");
        button->Release();
    }
    if (item)
    {
        item->Release();
    }
    itemMgr->Release();
}

static void TestConfigure()
{
    ITfFnConfigure *configure = nullptr;
    HRESULT hr = CoCreateInstance(kClsid, nullptr, CLSCTX_INPROC_SERVER, IID_ITfFnConfigure, reinterpret_cast<void **>(&configure));
    Report(SUCCEEDED(hr) && configure, "取得 ITfFnConfigure（系统“选项”按钮用的接口）", hr);
    if (!configure)
    {
        return;
    }
    Step("ITfFnConfigure::Show");
    hr = configure->Show(nullptr, kLangid, kProfile);
    Report(SUCCEEDED(hr), "ITfFnConfigure::Show", hr);
    HWND settings = nullptr;
    for (int i = 0; i < 100 && !settings; i++)   // 至多等 10 秒
    {
        settings = FindWindowW(nullptr, L"海峰笔画设置");
        if (!settings)
        {
            Sleep(100);
        }
    }
    Report(settings != nullptr, "设置窗口已打开");
    if (settings)
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(settings, &pid);
        HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
        PostMessageW(settings, WM_CLOSE, 0, 0);
        if (process)
        {
            Report(WaitForSingleObject(process, 10000) == WAIT_OBJECT_0, "设置窗口能正常关闭");
            CloseHandle(process);
        }
    }
    configure->Release();
}

static void TestProfile()
{
    ITfInputProcessorProfileMgr *profileMgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr, reinterpret_cast<void **>(&profileMgr));
    Report(SUCCEEDED(hr) && profileMgr, "取得键盘配置管理器", hr);
    if (!profileMgr)
    {
        return;
    }
    TF_INPUTPROCESSORPROFILE profile = {};
    Step("GetProfile");
    hr = profileMgr->GetProfile(TF_PROFILETYPE_INPUTPROCESSOR, kLangid, kClsid, kProfile, nullptr, &profile);
    if (FAILED(hr) && IsWindowsServer())
    {
        printf("[跳过] Windows Server 上 TSF 键盘配置管理不可用（0x%08lX），不测切换\n", static_cast<unsigned long>(hr));
        profileMgr->Release();
        return;
    }
    Report(SUCCEEDED(hr), "键盘配置“海峰笔画”已注册", hr);
    if (SUCCEEDED(hr))
    {
        printf("       键盘配置标志 0x%lX（2 为已启用）\n", static_cast<unsigned long>(profile.dwFlags));
        Report((profile.dwFlags & TF_IPP_FLAG_ENABLED) != 0, "键盘配置已启用");
    }

    // 像用户切换输入法那样，让 TSF 在本进程激活海峰笔画
    ITfThreadMgrEx *threadMgr = nullptr;
    hr = CoCreateInstance(CLSID_TF_ThreadMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfThreadMgrEx, reinterpret_cast<void **>(&threadMgr));
    if (SUCCEEDED(hr) && threadMgr)
    {
        TfClientId clientId = TF_CLIENTID_NULL;
        hr = threadMgr->ActivateEx(&clientId, 0);
        if (SUCCEEDED(hr))
        {
            Step("ActivateProfile");
            hr = profileMgr->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR, kLangid, kClsid, kProfile, nullptr,
                                             TF_IPPMF_FORPROCESS | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
            Report(SUCCEEDED(hr), "切换到海峰笔画（ActivateProfile）", hr);
            TF_INPUTPROCESSORPROFILE active = {};
            hr = profileMgr->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD, &active);
            Report(SUCCEEDED(hr) && IsEqualCLSID(active.clsid, kClsid) && IsEqualGUID(active.guidProfile, kProfile),
                   "当前输入法是海峰笔画", hr);
            ITfFunctionProvider *provider = nullptr;
            Step("GetFunctionProvider");
            hr = threadMgr->GetFunctionProvider(kClsid, &provider);
            Report(SUCCEEDED(hr) && provider, "海峰笔画在本线程已激活（取得其功能接口）", hr);
            if (provider)
            {
                provider->Release();
                TestMenu(threadMgr);
            }
            threadMgr->Deactivate();
        }
        else
        {
            Report(false, "启动线程管理器（切换测试）", hr);
        }
        threadMgr->Release();
    }
    profileMgr->Release();
}

// 每项测试包在结构化异常处理里：输入法崩溃时报告异常码，接着做下一项
static void Guard(void (*test)(), const char *name)
{
    __try
    {
        test();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        printf("[失败] %s时崩溃，异常 0x%08lX\n", name, static_cast<unsigned long>(GetExceptionCode()));
        g_failed++;
    }
}

static void TestDirectLoadGuarded()
{
    TestDirectLoad(g_dllPath);
}

int wmain(int argc, wchar_t **argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetConsoleOutputCP(CP_UTF8);
    printf("本进程 %s，系统 %s\n", ProcessArch(), NativeArch());
    if (argc > 1)
    {
        g_dllPath = argv[1];
        Guard(TestDirectLoadGuarded, "直接载入");
    }
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Report(SUCCEEDED(hr), "初始化 COM", hr);
    Guard(TestCreate, "创建");
    Guard(TestProfile, "切换");
    Guard(TestConfigure, "打开设置");
    CoUninitialize();
    printf(g_failed ? "有 %d 项失败\n" : "全部通过\n", g_failed);
    return g_failed ? 1 : 0;
}
