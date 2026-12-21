// 输入法用到的文件：
//   安装目录   stroke-haifeng5.tsv（简化码表）、stroke-haifeng10.tsv（全息码表）、hfbh-settings.exe
//   用户目录   %APPDATA%\HaifengBihua\ 下的 freq.txt、freq.log（调频记录）
// 输入法 DLL 与设置程序共用。不依赖 TSF 头文件。照搬海峰五笔的 HfwbData，字符集、联想、自定义短语都去掉，
// 调频改成按字记（不分码、不分表）。

#pragma once

#include <windows.h>

#include <string>
#include <unordered_map>

namespace Hfbh
{
    // ---------------------------------------------------------------- 文件位置

    // DLL 在载入时调用一次，用来定位安装目录；设置程序不必调用（默认用 exe 所在目录）。
    void SetModule(HMODULE module);

    // 安装目录里的文件：先找本模块所在目录，再找上一级（x64、x86、arm64x 几个子目录里的 DLL 共用上一级的码表）。
    BOOL FindInstallFile(_In_z_ LPCWSTR name, _Out_writes_(cch) WCHAR *path, DWORD cch);

    // 用户数据目录 %APPDATA%\HaifengBihua；createDir 为真时不存在就建。
    BOOL UserDataFile(_In_z_ LPCWSTR name, _Out_writes_(cch) WCHAR *path, DWORD cch, BOOL createDir);

    // 读出整个文件（码表等）。
    BOOL ReadWholeFile(_In_z_ LPCWSTR path, _Out_ std::string *out);

    // ---------------------------------------------------------------- 调频记录

    // 记的是字和它用过的次数，不分是用哪个码、哪张表打出来的。存在用户目录，多个进程同时打字时互相可见：
    // freq.txt 是汇总（每行“字<Tab>次数”），freq.log 是流水（每上屏一个字追加一行“字”）；流水满 256 KB 时并入汇总。
    // 读写都在一个具名互斥量里进行。

    // 记录有变化（本进程或别的进程记了新的字、清空了）时返回 TRUE，并给出全部记录；*generation 随之更新。
    // 至多每两秒查一次文件。
    BOOL FrequencySnapshot(_Out_ std::unordered_map<char32_t, int> *counts, _Inout_ ULONGLONG *generation);

    // 上屏了一个字。
    void FrequencyRecord(char32_t ch);

    // 清空调频记录。
    BOOL FrequencyReset();

    // ---------------------------------------------------------------- 打开设置、主页

    BOOL LaunchSettings();          // 运行安装目录里的 hfbh-settings.exe
    BOOL OpenHomepage();

    // 主页地址
    extern const WCHAR kHomepage[];

    // ---------------------------------------------------------------- 杂项

    std::wstring Utf8ToWide(const char *data, size_t len);
    std::string WideToUtf8(const WCHAR *data, size_t len);
}
