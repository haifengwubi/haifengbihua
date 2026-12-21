// 输入法用到的文件，见 HfbhData.h。

#include "HfbhData.h"

#include <shellapi.h>
#include <shlobj.h>

#include <string.h>
#include <wchar.h>

namespace Hfbh
{
    const WCHAR kHomepage[] = L"https://okuc.net/haifengbihua/";

    namespace
    {
        HMODULE g_module = nullptr;

        BOOL FileExists(LPCWSTR path)
        {
            DWORD attr = GetFileAttributesW(path);
            return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
        }

        // 去掉路径最后一段（含分隔符）。没有分隔符时返回 FALSE。
        BOOL StripLastComponent(WCHAR *path)
        {
            WCHAR *slash = wcsrchr(path, L'\\');
            if (!slash)
            {
                return FALSE;
            }
            *slash = L'\0';
            return TRUE;
        }

        BOOL JoinPath(WCHAR *out, DWORD cch, LPCWSTR dir, LPCWSTR name)
        {
            return _snwprintf_s(out, cch, _TRUNCATE, L"%s\\%s", dir, name) > 0;
        }

        // 一个字（UTF-16，一或两个码元）换成码位；不是恰好一个字符时返回 0。
        char32_t ScalarOf(const std::wstring &s)
        {
            if (s.size() == 1 && !(s[0] >= 0xD800 && s[0] <= 0xDFFF))
            {
                return s[0];
            }
            if (s.size() == 2 && s[0] >= 0xD800 && s[0] <= 0xDBFF && s[1] >= 0xDC00 && s[1] <= 0xDFFF)
            {
                return 0x10000 + ((static_cast<char32_t>(s[0]) - 0xD800) << 10) + (s[1] - 0xDC00);
            }
            return 0;
        }

        std::wstring WideOf(char32_t ch)
        {
            std::wstring s;
            if (ch >= 0x10000 && ch <= 0x10FFFF)
            {
                ch -= 0x10000;
                s.push_back(static_cast<WCHAR>(0xD800 + (ch >> 10)));
                s.push_back(static_cast<WCHAR>(0xDC00 + (ch & 0x3FF)));
            }
            else if (ch && !(ch >= 0xD800 && ch <= 0xDFFF) && ch < 0x10000)
            {
                s.push_back(static_cast<WCHAR>(ch));
            }
            return s;
        }
    }

    BOOL ReadWholeFile(_In_z_ LPCWSTR path, _Out_ std::string *out)
    {
        out->clear();
        HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            return FALSE;
        }
        LARGE_INTEGER size = {};
        BOOL ok = GetFileSizeEx(file, &size) && size.QuadPart < 64LL * 1024 * 1024;
        if (ok)
        {
            out->resize(static_cast<size_t>(size.QuadPart));
            DWORD read = 0;
            ok = size.QuadPart == 0 || (ReadFile(file, &(*out)[0], static_cast<DWORD>(size.QuadPart), &read, nullptr)
                                        && read == static_cast<DWORD>(size.QuadPart));
        }
        CloseHandle(file);
        if (!ok)
        {
            out->clear();
        }
        return ok;
    }

    std::wstring Utf8ToWide(const char *data, size_t len)
    {
        if (len == 0)
        {
            return std::wstring();
        }
        int n = MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(len), nullptr, 0);
        std::wstring out(n > 0 ? n : 0, L'\0');
        if (n > 0)
        {
            MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(len), &out[0], n);
        }
        return out;
    }

    std::string WideToUtf8(const WCHAR *data, size_t len)
    {
        if (len == 0)
        {
            return std::string();
        }
        int n = WideCharToMultiByte(CP_UTF8, 0, data, static_cast<int>(len), nullptr, 0, nullptr, nullptr);
        std::string out(n > 0 ? n : 0, '\0');
        if (n > 0)
        {
            WideCharToMultiByte(CP_UTF8, 0, data, static_cast<int>(len), &out[0], n, nullptr, nullptr);
        }
        return out;
    }

    // ---------------------------------------------------------------- 文件位置

    void SetModule(HMODULE module)
    {
        g_module = module;
    }

    BOOL FindInstallFile(_In_z_ LPCWSTR name, _Out_writes_(cch) WCHAR *path, DWORD cch)
    {
        WCHAR dir[MAX_PATH] = {};
        DWORD n = GetModuleFileNameW(g_module, dir, ARRAYSIZE(dir));
        if (n == 0 || n >= ARRAYSIZE(dir) || !StripLastComponent(dir))
        {
            return FALSE;
        }
        for (int level = 0; level < 2; level++)
        {
            if (JoinPath(path, cch, dir, name) && FileExists(path))
            {
                return TRUE;
            }
            if (!StripLastComponent(dir))
            {
                break;
            }
        }
        return FALSE;
    }

    BOOL UserDataFile(_In_z_ LPCWSTR name, _Out_writes_(cch) WCHAR *path, DWORD cch, BOOL createDir)
    {
        PWSTR appData = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_DEFAULT, nullptr, &appData)))
        {
            return FALSE;
        }
        WCHAR dir[MAX_PATH] = {};
        BOOL ok = _snwprintf_s(dir, ARRAYSIZE(dir), _TRUNCATE, L"%s\\HaifengBihua", appData) > 0;
        CoTaskMemFree(appData);
        if (!ok)
        {
            return FALSE;
        }
        if (createDir)
        {
            CreateDirectoryW(dir, nullptr);
        }
        return JoinPath(path, cch, dir, name);
    }

    // ---------------------------------------------------------------- 调频记录
    //
    // 照搬海峰五笔的办法：freq.txt 是汇总（每行“字<Tab>次数”），freq.log 是流水（每上屏一个字追加一行“字”）。
    // 各进程读汇总再读流水得到当前次数，之后只读流水新增的部分；流水满 256 KB 时并入汇总。
    // 读写文件都在一个具名互斥量里进行，多个程序同时打字也不会互相覆盖。

    namespace
    {
        const ULONGLONG kCompactThreshold = 256 * 1024;

        struct FileStamp
        {
            FILETIME time = {};
            ULONGLONG size = 0;
            BOOL exists = FALSE;
            bool operator==(const FileStamp &o) const
            {
                return exists == o.exists && size == o.size && CompareFileTime(&time, &o.time) == 0;
            }
        };

        FileStamp Stat(LPCWSTR path)
        {
            FileStamp s;
            WIN32_FILE_ATTRIBUTE_DATA info = {};
            if (GetFileAttributesExW(path, GetFileExInfoStandard, &info))
            {
                s.exists = TRUE;
                s.time = info.ftLastWriteTime;
                s.size = (static_cast<ULONGLONG>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
            }
            return s;
        }

        class CrossProcessLock
        {
        public:
            CrossProcessLock()
            {
                _mutex = CreateMutexW(nullptr, FALSE, L"Local\\HaifengBihua.UserFrequency");
                if (_mutex)
                {
                    DWORD r = WaitForSingleObject(_mutex, 3000);
                    _held = (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED);
                }
            }
            ~CrossProcessLock()
            {
                if (_mutex)
                {
                    if (_held) ReleaseMutex(_mutex);
                    CloseHandle(_mutex);
                }
            }
            BOOL Held() const { return _held; }
        private:
            HANDLE _mutex = nullptr;
            BOOL _held = FALSE;
        };

        class FrequencyStore
        {
        public:
            FrequencyStore()
            {
                UserDataFile(L"freq.txt", _snapshotPath, ARRAYSIZE(_snapshotPath), FALSE);
                UserDataFile(L"freq.log", _logPath, ARRAYSIZE(_logPath), FALSE);
            }

            BOOL Snapshot(std::unordered_map<char32_t, int> *counts, ULONGLONG *generation)
            {
                AcquireSRWLockExclusive(&_lock);
                ULONGLONG now = GetTickCount64();
                if (!_loaded || now - _checkedAt >= 2000)
                {
                    CrossProcessLock guard;
                    if (guard.Held())
                    {
                        Sync();
                    }
                    _checkedAt = now;
                }
                BOOL changed = *generation != _generation;
                if (changed)
                {
                    counts->clear();
                    for (const auto &kv : _counts)
                    {
                        char32_t ch = ScalarOf(kv.first);
                        if (ch)
                        {
                            (*counts)[ch] = static_cast<int>(kv.second > 0x7FFFFFFF ? 0x7FFFFFFF : kv.second);
                        }
                    }
                    *generation = _generation;
                }
                ReleaseSRWLockExclusive(&_lock);
                return changed;
            }

            void Record(const std::wstring &key)
            {
                if (!_logPath[0] || key.empty())
                {
                    return;
                }
                AcquireSRWLockExclusive(&_lock);
                {
                    CrossProcessLock guard;
                    if (guard.Held())
                    {
                        Sync();
                        WCHAR dir[MAX_PATH];
                        UserDataFile(L"", dir, ARRAYSIZE(dir), TRUE);   // 确保目录存在
                        std::string line = WideToUtf8(key.data(), key.size());
                        line.push_back('\n');
                        HANDLE file = CreateFileW(_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                                  nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                        if (file != INVALID_HANDLE_VALUE)
                        {
                            DWORD written = 0;
                            WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
                            CloseHandle(file);
                        }
                        Sync();
                        if (_logOffset >= kCompactThreshold)
                        {
                            Compact();
                        }
                    }
                    else
                    {
                        _counts[key]++;   // 拿不到锁时只记在本进程里
                        _generation++;
                    }
                }
                _checkedAt = GetTickCount64();
                ReleaseSRWLockExclusive(&_lock);
            }

            BOOL Reset()
            {
                AcquireSRWLockExclusive(&_lock);
                CrossProcessLock guard;
                BOOL ok = TRUE;
                for (LPCWSTR path : { static_cast<LPCWSTR>(_snapshotPath), static_cast<LPCWSTR>(_logPath) })
                {
                    if (path[0] && FileExists(path) && !DeleteFileW(path))
                    {
                        ok = FALSE;
                    }
                }
                if (guard.Held())
                {
                    Sync();
                }
                ReleaseSRWLockExclusive(&_lock);
                return ok;
            }

        private:
            // 调用方持有 _lock 和跨进程锁。
            void Sync()
            {
                FileStamp snap = Stat(_snapshotPath);
                FileStamp log = Stat(_logPath);
                ULONGLONG logSize = log.exists ? log.size : 0;
                if (!_loaded || !(snap == _snapshotStamp) || logSize < _logOffset)
                {
                    _counts.clear();
                    LoadSnapshot();
                    _snapshotStamp = snap;
                    _logOffset = 0;
                    _loaded = TRUE;
                    _generation++;
                }
                if (logSize > _logOffset)
                {
                    ReadLog();
                }
            }

            void LoadSnapshot()
            {
                std::string bytes;
                if (!ReadWholeFile(_snapshotPath, &bytes))
                {
                    return;
                }
                std::wstring text = Utf8ToWide(bytes.data(), bytes.size());
                size_t pos = 0;
                while (pos < text.size())
                {
                    size_t end = text.find(L'\n', pos);
                    if (end == std::wstring::npos)
                    {
                        end = text.size();
                    }
                    size_t tab = text.rfind(L'\t', end);
                    if (tab != std::wstring::npos && tab > pos)
                    {
                        UINT32 n = static_cast<UINT32>(wcstoul(text.c_str() + tab + 1, nullptr, 10));
                        if (n)
                        {
                            _counts[text.substr(pos, tab - pos)] = n;
                        }
                    }
                    pos = end + 1;
                }
            }

            void ReadLog()
            {
                HANDLE file = CreateFileW(_logPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (file == INVALID_HANDLE_VALUE)
                {
                    return;
                }
                LARGE_INTEGER offset;
                offset.QuadPart = static_cast<LONGLONG>(_logOffset);
                std::string bytes;
                if (SetFilePointerEx(file, offset, nullptr, FILE_BEGIN))
                {
                    char buffer[16384];
                    DWORD read = 0;
                    while (ReadFile(file, buffer, sizeof(buffer), &read, nullptr) && read > 0)
                    {
                        bytes.append(buffer, read);
                    }
                }
                CloseHandle(file);
                size_t complete = bytes.rfind('\n');
                if (complete == std::string::npos)
                {
                    return;
                }
                std::wstring text = Utf8ToWide(bytes.data(), complete + 1);
                size_t pos = 0;
                while (pos < text.size())
                {
                    size_t end = text.find(L'\n', pos);
                    if (end == std::wstring::npos)
                    {
                        end = text.size();
                    }
                    if (end > pos)
                    {
                        _counts[text.substr(pos, end - pos)]++;
                    }
                    pos = end + 1;
                }
                _logOffset += complete + 1;
                _generation++;
            }

            void Compact()
            {
                std::string out;
                out.reserve(_counts.size() * 12);
                for (const auto &kv : _counts)
                {
                    out += WideToUtf8(kv.first.data(), kv.first.size());
                    char number[16];
                    _snprintf_s(number, sizeof(number), _TRUNCATE, "\t%u\n", kv.second);
                    out += number;
                }
                WCHAR temp[MAX_PATH];
                _snwprintf_s(temp, ARRAYSIZE(temp), _TRUNCATE, L"%s.tmp", _snapshotPath);
                HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (file == INVALID_HANDLE_VALUE)
                {
                    return;
                }
                DWORD written = 0;
                BOOL ok = WriteFile(file, out.data(), static_cast<DWORD>(out.size()), &written, nullptr) && written == out.size();
                CloseHandle(file);
                if (!ok || !MoveFileExW(temp, _snapshotPath, MOVEFILE_REPLACE_EXISTING))
                {
                    DeleteFileW(temp);
                    return;
                }
                HANDLE log = CreateFileW(_logPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                         nullptr, TRUNCATE_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (log != INVALID_HANDLE_VALUE)
                {
                    CloseHandle(log);
                }
                _snapshotStamp = Stat(_snapshotPath);
                _logOffset = 0;
            }

            SRWLOCK _lock = SRWLOCK_INIT;
            WCHAR _snapshotPath[MAX_PATH] = {};
            WCHAR _logPath[MAX_PATH] = {};
            std::unordered_map<std::wstring, UINT32> _counts;
            FileStamp _snapshotStamp;
            ULONGLONG _logOffset = 0;
            ULONGLONG _checkedAt = 0;
            ULONGLONG _generation = 1;   // 从 1 起，调用方的初值 0 第一次一定算“有变化”
            BOOL _loaded = FALSE;
        };

        FrequencyStore &Store()
        {
            static FrequencyStore store;
            return store;
        }
    }

    BOOL FrequencySnapshot(_Out_ std::unordered_map<char32_t, int> *counts, _Inout_ ULONGLONG *generation)
    {
        return Store().Snapshot(counts, generation);
    }

    void FrequencyRecord(char32_t ch)
    {
        Store().Record(WideOf(ch));
    }

    BOOL FrequencyReset()
    {
        return Store().Reset();
    }

    // ---------------------------------------------------------------- 打开设置、主页

    BOOL LaunchSettings()
    {
        WCHAR path[MAX_PATH];
        if (!FindInstallFile(L"hfbh-settings.exe", path, ARRAYSIZE(path)))
        {
            return FALSE;
        }
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path, nullptr, nullptr, SW_SHOWNORMAL)) > 32;
    }

    BOOL OpenHomepage()
    {
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", kHomepage, nullptr, nullptr, SW_SHOWNORMAL)) > 32;
    }
}
