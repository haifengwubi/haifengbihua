// 海峰笔画：查码和打字规则（core/StrokeCore）在输入法 DLL 里的接口。
// 两张码表每个进程只读一份，各线程的输入法共用；查码要改码表里的暂存，用码表以前都要拿 EngineLock。

#pragma once

#include <windows.h>

#include "StrokeCore.h"
#include "HfbhSettings.h"

namespace Hfbh
{
    // 进程里的两张码表，首次用到时从安装目录读入（stroke-haifeng5.tsv、stroke-haifeng10.tsv）。
    hfbh::StrokeTables &Tables();

    // 用码表、调打字规则时拿着这把锁（可以重入）。
    class EngineLock
    {
    public:
        EngineLock();
        ~EngineLock();
        EngineLock(const EngineLock &) = delete;
        EngineLock &operator=(const EngineLock &) = delete;
    };

    // 设置换成打字规则的配置。
    void ApplySettings(const HfbhSettings &settings, _Out_ hfbh::EngineConfig *config);

    // 开始打一个新字以前调用：别的进程记了调频、清空了调频记录，就同步过来（至多每两秒查一次文件）。
    void SyncFrequency();

    // 上屏了一个字：记进调频记录（文件和码表里的次数）。打字规则的回调，调用时已拿着 EngineLock。
    void RecordCommit(char32_t ch);

    // UTF-32 与 Windows 的 UTF-16 互换
    std::wstring ToWide(const std::u32string &s);
}
