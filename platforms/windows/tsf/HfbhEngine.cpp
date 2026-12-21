// 海峰笔画：查码和打字规则在输入法 DLL 里的接口，见 HfbhEngine.h。

#include "HfbhEngine.h"
#include "HfbhData.h"

#include <mutex>
#include <unordered_map>

namespace Hfbh
{
    namespace
    {
        std::recursive_mutex &Mutex()
        {
            static std::recursive_mutex m;
            return m;
        }

        std::string LoadTable(hfbh::StrokeSystem system)
        {
            WCHAR path[MAX_PATH];
            std::string bytes;
            LPCWSTR name = system == hfbh::StrokeSystem::Simplified ? L"stroke-haifeng5.tsv" : L"stroke-haifeng10.tsv";
            if (FindInstallFile(name, path, ARRAYSIZE(path)))
            {
                ReadWholeFile(path, &bytes);
            }
            return bytes;
        }

        ULONGLONG g_frequencyGeneration = 0;
    }

    hfbh::StrokeTables &Tables()
    {
        static hfbh::StrokeTables tables(LoadTable);
        return tables;
    }

    EngineLock::EngineLock()
    {
        Mutex().lock();
    }

    EngineLock::~EngineLock()
    {
        Mutex().unlock();
    }

    void ApplySettings(const HfbhSettings &settings, _Out_ hfbh::EngineConfig *config)
    {
        config->system = settings.system == HFBH_SYSTEM_HOLOGRAPHIC ? hfbh::StrokeSystem::Holographic : hfbh::StrokeSystem::Simplified;
        config->layout = settings.layout == HFBH_LAYOUT_DIGITS ? hfbh::KeyLayout::Digits : hfbh::KeyLayout::Letters;
        config->pageSize = static_cast<int>(settings.pageSize);
        config->vertical = settings.vertical != 0;
        config->adjustFrequency = settings.adjustFrequency != 0;
        config->showHolographic = settings.showHolographic != 0;
        config->beep = settings.noCandidateBeep != 0;
        config->halfWidthPunctuation = settings.halfWidthPunctuation != 0;
        config->switchCommitsCode = settings.switchCommitsCode != 0;
    }

    void SyncFrequency()
    {
        EngineLock lock;
        std::unordered_map<char32_t, int> counts;
        if (FrequencySnapshot(&counts, &g_frequencyGeneration))
        {
            Tables().ApplyUse(counts);
        }
    }

    void RecordCommit(char32_t ch)
    {
        EngineLock lock;
        FrequencyRecord(ch);
        Tables().BumpUse(ch);
    }

    std::wstring ToWide(const std::u32string &s)
    {
        std::u16string u = hfbh::ToUtf16(s);
        return std::wstring(u.begin(), u.end());
    }
}
