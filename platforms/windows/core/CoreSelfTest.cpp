// 查码和打字规则的自检，与 macOS 版的 --selftest 同样的项目：
// 读入两张码表核对行数，量第一键的用时，跑完 tests/lookup_cases.tsv，再按规格第八节的例子逐个按键。
// 用法：hfbh-coretest <码表目录> <lookup_cases.tsv>；全部通过时退出码为 0。
// 只用标准 C++，Windows 上随程序一起编译，也可以在别的系统上编译了先跑。

#include "StrokeCore.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>

#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int codePage);
#endif

using namespace hfbh;

static bool g_failed = false;

static void Check(bool ok, const std::string &text)
{
    std::printf("%s %s\n", ok ? "✓" : "✗", text.c_str());
    if (!ok) g_failed = true;
}

static std::string ReadFile(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static std::string U8(const std::u32string &s) { return ToUtf8(s); }

static std::vector<std::string> Split(const std::string &s, char sep)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) { out.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    out.push_back(cur);
    return out;
}

static std::string Join(const std::vector<std::string> &v)
{
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) { if (i) s += ' '; s += v[i]; }
    return s;
}

// 按键脚本：空格隔开；␣ 空格，⌫ 退格，⎋ Esc，⏎ 回车，K⏎ 小键盘回车，K数字 小键盘，!数字 Shift 加数字，
// 数字 主键盘数字，大写字母，逗号和 < >，其余小写字母。
static std::vector<EngineKey> Keys(const std::string &script)
{
    std::vector<EngineKey> keys;
    for (const std::string &tok : Split(script, ' ')) {
        EngineKey k;
        std::u32string t = FromUtf8(tok);
        if (tok == "␣") k.kind = KeyKind::Space;
        else if (tok == "⌫") k.kind = KeyKind::Backspace;
        else if (tok == "⎋") k.kind = KeyKind::Escape;
        else if (tok == "⏎") k.kind = KeyKind::Return;
        else if (tok == "K⏎") k.kind = KeyKind::KeypadEnter;
        else if (tok == "," || tok == "<" || tok == ">") { k.kind = KeyKind::Symbol; k.ch = t[0]; }
        else if (tok.size() == 2 && tok[0] == 'K' && tok[1] >= '0' && tok[1] <= '9') { k.kind = KeyKind::KeypadDigit; k.digit = tok[1] - '0'; }
        else if (tok.size() == 2 && tok[0] == '!' && tok[1] >= '0' && tok[1] <= '9') {
            k.kind = KeyKind::ShiftDigit; k.digit = tok[1] - '0';
            static const char32_t shifted[10] = {U')', U'!', U'@', U'#', U'$', U'%', U'^', U'&', U'*', U'('};
            k.ch = shifted[k.digit];
        }
        else if (tok.size() == 1 && tok[0] >= '0' && tok[0] <= '9') { k.kind = KeyKind::Digit; k.digit = tok[0] - '0'; }
        else if (tok.size() == 1 && tok[0] >= 'A' && tok[0] <= 'Z') { k.kind = KeyKind::Upper; k.ch = static_cast<char32_t>(tok[0]); }
        else if (t.size() == 1) { k.kind = KeyKind::Letter; k.ch = t[0]; }
        keys.push_back(k);
    }
    return keys;
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(65001);   // 输出是 UTF-8
#endif
    if (argc < 3) {
        std::fprintf(stderr, "用法：hfbh-coretest <码表目录> <lookup_cases.tsv>\n");
        return 2;
    }
    std::string dir = argv[1];
    auto ms = [](std::chrono::steady_clock::time_point t) {
        return static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t).count());
    };
    StrokeTables tables([&](StrokeSystem s) {
        return ReadFile(dir + (s == StrokeSystem::Simplified ? "/stroke-haifeng5.tsv" : "/stroke-haifeng10.tsv"));
    });

    // 码表
    auto t0 = std::chrono::steady_clock::now();
    StrokeTable &t5 = tables.Table(StrokeSystem::Simplified), &t10 = tables.Table(StrokeSystem::Holographic);
    Check(t5.LineCount() == 221573 && t10.LineCount() == 225373,
          "读入两张码表：简化码 " + std::to_string(t5.LineCount()) + " 行，全息码 " + std::to_string(t10.LineCount()) + " 行（用时 " + std::to_string(ms(t0)) + " 毫秒）");
    Check(t5.CharCount() == 102379 && t10.CharCount() == 102379 && t5.LateCount() == 381 && t10.LateCount() == 381,
          "两张表各 " + std::to_string(t5.CharCount()) + "、" + std::to_string(t10.CharCount()) + " 个字符，部首、笔画和符号各 " +
              std::to_string(t5.LateCount()) + "、" + std::to_string(t10.LateCount()) + " 个");

    // 速度：打第一键时对得上的行最多
    struct Probe { StrokeTable *table; const char *first; size_t want; const char *name; };
    for (const Probe &p : {Probe{&t5, "1", 29581, "简化码打横"}, Probe{&t10, "3", 23246, "全息码打撇"}}) {
        long best = 1L << 30; size_t count = 0;
        for (int i = 0; i < 5; ++i) {
            auto t = std::chrono::steady_clock::now();
            count = p.table->Candidates(p.first, true, 5).size();
            best = std::min(best, ms(t));
        }
        Check(count == p.want, std::string(p.name) + "：" + std::to_string(count) + " 个候选，用时 " + std::to_string(best) + " 毫秒" + (best > 30 ? "（超过 30 毫秒）" : ""));
    }

    // 检验用例
    std::string cases = ReadFile(argv[2]);
    if (cases.empty()) {
        Check(false, std::string("读不到检验用例 ") + argv[2]);
    } else {
        int total = 0, bad = 0;
        for (const std::string &line : Split(cases, '\n')) {
            if (line.empty() || line[0] == '#') continue;
            std::vector<std::string> f = Split(line, '\t');
            if (f.size() != 6) { ++bad; continue; }
            ++total;
            StrokeTable &table = f[0] == "5" ? t5 : t10;
            std::unordered_map<char32_t, int> use;
            if (!f[2].empty()) {
                for (const std::string &item : Split(f[2], ',')) {
                    std::vector<std::string> kv = Split(item, '=');
                    std::u32string ch = FromUtf8(kv[0]);
                    if (kv.size() == 2 && !ch.empty()) use[ch[0]] = std::atoi(kv[1].c_str());
                }
            }
            table.SetUse(use);
            std::vector<StrokeCandidate> cands = table.Candidates(f[1], true, std::atoi(f[3].c_str()));
            std::vector<std::string> got;
            for (size_t i = 0; i < cands.size() && i < 12; ++i)
                got.push_back(U8(std::u32string(1, table.Scalar(cands[i].ch))) + ":" + table.Code(cands[i].row) + (cands[i].exact ? "=" : ""));
            if (static_cast<int>(cands.size()) != std::atoi(f[4].c_str()) || Join(got) != f[5]) {
                if (++bad <= 5) std::printf("  用例不符：%s %s %s：%zu 个 %s；应为 %s 个 %s\n", f[0].c_str(), f[1].c_str(), f[2].c_str(), cands.size(), Join(got).c_str(), f[4].c_str(), f[5].c_str());
            }
        }
        t5.SetUse({});
        t10.SetUse({});
        Check(total > 5000 && bad == 0, "检验用例 " + std::to_string(total) + " 条，不符 " + std::to_string(bad) + " 条");
    }

    // 按键：规格第八节的例子（默认键位、每页 5 个，调频关闭，除非另说）
    auto engine = [&](StrokeSystem system, KeyLayout layout = KeyLayout::Letters, bool frequency = false, int pageSize = 5) {
        tables.ApplyUse({});
        StrokeEngine e(tables, [&](char32_t s) { tables.BumpUse(s); });
        e.config.system = system; e.config.layout = layout; e.config.pageSize = pageSize; e.config.vertical = false;
        e.config.adjustFrequency = frequency; e.config.beep = false;
        e.config.halfWidthPunctuation = false; e.config.switchCommitsCode = true;
        return e;
    };
    auto type = [](StrokeEngine &e, const std::string &script) {
        EngineOutcome last;
        for (const EngineKey &k : Keys(script)) last = e.Handle(k);
        return last;
    };
    auto texts = [](const StrokeEngine &e, int page = -1) {
        std::vector<std::string> v;
        for (const PanelItem &it : e.Items(page < 0 ? e.Page() : page)) v.push_back(U8(it.text));
        return v;
    };
    auto exacts = [](const StrokeEngine &e) {
        std::vector<bool> v;
        auto all = e.AllCandidates();
        for (size_t i = 0; i < all.size() && i < 5; ++i) v.push_back(all[i].second);
        return v;
    };
    auto head = [](std::vector<std::string> v, size_t n) { if (v.size() > n) v.resize(n); return v; };
    auto allText = [](const StrokeEngine &e) {
        std::vector<std::string> v;
        for (const auto &c : e.AllCandidates()) v.push_back(U8(c.first));
        return Join(v);
    };
    using VB = std::vector<bool>;
    using VS = std::vector<std::string>;

    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "f j");
        Check(U8(e.Preedit()) == "一+丨+" && Join(texts(e)) == "十 𬂛 𬺰 地 去" && exacts(e) == VB{true, true, true, false, false} &&
                  head(texts(e, 1), 2) == VS{"⼗", "〸"},
              "全息码 F J：预编辑区“" + U8(e.Preedit()) + "”，第一页 " + Join(texts(e)) + "，第二页开头 " + Join(head(texts(e, 1), 2)));
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        auto o = type(e, "f j ␣");
        Check(U8(o.commit) == "十", "全息码 F J 空格：上屏“" + U8(o.commit) + "”");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        auto o = type(e, "f j 3");
        Check(U8(o.commit) == "𬺰", "全息码 F J 3：上屏“" + U8(o.commit) + "”");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "h b f j");
        Check(!e.AllCandidates().empty() && e.AllCandidates()[0].second && Join(texts(e)) == "中 由 虫 贵 曲", "全息码 H B F J：" + Join(texts(e)) + "，第一个正好打完");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "h b f j g g t");
        std::string four = allText(e);
        auto o = type(e, "3");
        Check(four == "𬱖 畁 頔 𲅨" && U8(o.commit) == "頔", "全息码 H B F J G G T：候选 " + four + "；按 3 上屏“" + U8(o.commit) + "”");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "n");
        Check(Join(texts(e)) == "乙 〇 乚 乛 𠃉" && exacts(e) == VB{true, true, true, true, true}, "全息码 N：第一页 " + Join(texts(e)) + "，都正好打完");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        auto o = type(e, "u");
        Check(o.handled && !e.Composing(), "全息码 U：没有候选，不收");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "y y n n j f");
        auto all = e.AllCandidates();
        Check(!all.empty() && U8(all[0].first) == "字" && all[0].second, "全息码 Y Y N N J F：第一个是“" + (all.empty() ? std::string() : U8(all[0].first)) + "”");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "h");
        Check(Join(texts(e)) == "丨 亅 是 上 里" && head(VS{}, 0).empty() && exacts(e)[0] && exacts(e)[1] && head(texts(e, 1), 3) == VS{"⼁", "⼅", "〡"},
              "全息码 H：第一页 " + Join(texts(e)) + "，第二页开头 " + Join(head(texts(e, 1), 3)));
    }
    {
        auto e = engine(StrokeSystem::Simplified);
        type(e, "g");
        Check(Join(texts(e)) == "一 不 在 有 来" && head(texts(e, 1), 3) == VS{"⼀", "㇀", "㇐"}, "简化码 G：第一页 " + Join(texts(e)) + "，第二页开头 " + Join(head(texts(e, 1), 3)));
    }
    std::string ghFirst, ghSecond;
    {
        auto e = engine(StrokeSystem::Simplified);
        type(e, "g h");
        ghFirst = Join(texts(e)); ghSecond = Join(texts(e, 1));
        Check(ghFirst == "十 丁 丅 𬂛 𬺰" && exacts(e) == VB{true, true, true, true, true} && ghSecond == "𠃎 ⼗ 〸 地 要", "简化码 G H：第一页 " + ghFirst + "，第二页 " + ghSecond);
    }
    // 用简化码时 F J R U B、6 至 0 不是笔画键：没有在打码时交给程序，打码中不收
    {
        auto e = engine(StrokeSystem::Simplified);
        bool passes = true;
        for (const char *k : {"f", "j", "r", "u", "b", "K6", "K7", "K8", "K9", "K0"}) {
            EngineOutcome o = type(e, k);
            passes = passes && !o.handled && o.commit.empty() && !e.Composing();
        }
        type(e, "g h f j r u b K7");
        Check(passes && U8(e.Preedit()) == "一丨" && Join(texts(e)) == ghFirst && Join(texts(e, 1)) == ghSecond,
              "简化码 F J R U B、小键盘 6 至 0 不是笔画键：G H 之后再按，预编辑区仍是“" + U8(e.Preedit()) + "”，候选不变");
    }
    {
        auto e = engine(StrokeSystem::Simplified, KeyLayout::Digits);
        EngineOutcome six = type(e, "6");
        type(e, "1 2 7 0");
        Check(!six.handled && U8(e.Preedit()) == "一丨", "简化码、主键盘数字行：没有在打码时 6 就是数字，1 2 之后按 7、0 不收");
    }
    {
        auto e = engine(StrokeSystem::Simplified);
        type(e, "h n g h");
        auto ex = exacts(e);
        Check(Join(texts(e)) == "中 𠮝 𭁟 同 路" && ex.size() >= 4 && ex[0] && ex[1] && ex[2] && !ex[3], "简化码 H N G H：" + Join(texts(e)));
    }
    {
        auto e = engine(StrokeSystem::Simplified);
        type(e, "g h t y");
        Check(!texts(e).empty() && texts(e)[0] == "木", "简化码 G H T Y：第一个是“" + (texts(e).empty() ? std::string() : texts(e)[0]) + "”");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "h b f j ⌫");
        std::string afterBack = allText(e);
        auto fresh = engine(StrokeSystem::Holographic);
        type(fresh, "h b f");
        Check(U8(e.Preedit()) == "丨乙+一+" && afterBack == allText(fresh), "打码中按退格：删最后一笔，候选跟着变");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        auto o = type(e, "f j ⎋");
        Check(!e.Composing() && o.commit.empty(), "打码中按 Esc：清空，什么也不上屏");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "f j");
        std::string before = Join(texts(e));
        auto o = type(e, "d");
        Check(o.handled && o.commit.empty() && e.Composing() && Join(texts(e)) == before, "打码中按 D：什么也不发生");
        o = type(e, "D");
        Check(o.handled && o.commit.empty() && e.Composing(), "打码中按大写字母：什么也不发生");
        o = type(e, "⏎");
        Check(o.handled && o.commit.empty() && !e.Composing(), "打码中按回车：清掉已打的码");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        auto o = type(e, "f j ,");
        Check(U8(o.commit) == "十，", "打码中按逗号：上屏“" + U8(o.commit) + "”");
    }
    {
        // 书名号按层次出，与海峰五笔相同；没有打过左边的，右书名号照外层出，不影响后面的
        auto marks = [&](const std::string &script) {
            auto e = engine(StrokeSystem::Holographic);
            std::string all;
            for (const EngineKey &k : Keys(script)) all += U8(e.Handle(k).commit);
            return all;
        };
        VS titles{marks("< >"), marks("< < > >"), marks("< < < > > >"), marks("> < < > >"), marks("f j < f j < > >")};
        Check(titles == VS{"《》", "《〈〉》", "《〈〈〉〉》", "》《〈〉》", "十《十〈〉》"}, "书名号的层次：" + Join(titles));
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        auto o = type(e, "d");
        Check(!o.handled && o.commit.empty(), "没有在打码时按 D：交给程序");
    }
    {
        auto e = engine(StrokeSystem::Holographic, KeyLayout::Letters, true);
        auto o = type(e, "h b f j g g t 3");
        type(e, "h");
        Check(U8(o.commit) == "頔" && Join(texts(e)) == "丨 亅 頔 是 上", "调频：上屏“頔”后再按 H，第一页 " + Join(texts(e)));
    }
    {
        auto e = engine(StrokeSystem::Holographic, KeyLayout::Digits);
        type(e, "6 7");
        std::string first = texts(e).empty() ? std::string() : texts(e)[0];
        auto o = type(e, "!1");
        Check(first == "十" && U8(o.commit) == "十", "主键盘数字行：6 7 第一个是“" + first + "”，Shift 加 1 上屏“" + U8(o.commit) + "”");
    }
    {
        auto e = engine(StrokeSystem::Holographic, KeyLayout::Digits);
        auto o = type(e, "!1");
        Check(U8(o.commit) == "！", "主键盘数字行：没有在打码时 Shift 加 1 出“" + U8(o.commit) + "”");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        auto o = type(e, "K6 K7 K⏎");
        Check(U8(o.commit) == "十", "小键盘 6 7 回车：上屏“" + U8(o.commit) + "”");
    }

    // 提示的写法（规格第五节第 3 条）：六码在末笔前加省略号
    auto hintOf = [](const StrokeEngine &e, const std::string &ch) -> std::string {
        for (int p = 0; p < e.PageCount(); ++p)
            for (const PanelItem &it : e.Items(p))
                if (U8(it.text) == ch) return U8(it.HintText());
        return "（不在候选里）";
    };
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "h");
        Check(hintOf(e, "上") == "一一" && hintOf(e, "是") == "乙一一一…丶", "全息码 H：“上”旁边写“" + hintOf(e, "上") + "”，“是”旁边写“" + hintOf(e, "是") + "”");
        auto items = e.PageItems();
        Check(!items.empty() && items[0].hint.empty(), "全息码 H：正好打完的“丨”旁边不写");
    }
    {
        auto e = engine(StrokeSystem::Holographic);
        type(e, "y y");
        Check(hintOf(e, "海") == "一丿一…丶", "全息码 Y Y：“海”旁边写“" + hintOf(e, "海") + "”");
    }
    {
        auto e = engine(StrokeSystem::Simplified);
        type(e, "g h");
        Check(hintOf(e, "十") == "" && hintOf(e, "地") == "一乙丨乙" && hintOf(e, "画") == "乙一丨…丨",
              "简化码 G H：“十”正好打完，不写；“地”旁边写“" + hintOf(e, "地") + "”，“画”旁边写“" + hintOf(e, "画") + "”，都只有五画");
    }

    // 每页 9 个（默认）的例子（规格第八节第 2 条）
    auto nine = [&](StrokeSystem system, const std::string &keys) {
        auto e = engine(system, KeyLayout::Letters, false, 9);
        type(e, keys);
        return e;
    };
    {
        auto e = nine(StrokeSystem::Simplified, "g");
        Check(Join(texts(e)) == "一 不 在 有 来 地 大 到 要" && head(texts(e, 1), 3) == VS{"⼀", "㇀", "㇐"}, "每页 9 个，简化码 G：第一页 " + Join(texts(e)) + "，第二页开头 " + Join(head(texts(e, 1), 3)));
    }
    {
        auto e = nine(StrokeSystem::Simplified, "g h");
        Check(Join(texts(e)) == "十 丁 丅 𬂛 𬺰 𠃎 地 要 去" && head(texts(e, 1), 2) == VS{"⼗", "〸"}, "每页 9 个，简化码 G H：第一页 " + Join(texts(e)) + "，第二页开头 " + Join(head(texts(e, 1), 2)));
    }
    {
        auto e = nine(StrokeSystem::Holographic, "f j");
        Check(Join(texts(e)) == "十 𬂛 𬺰 地 去 过 都 起 把" && head(texts(e, 1), 2) == VS{"⼗", "〸"}, "每页 9 个，全息码 F J：第一页 " + Join(texts(e)) + "，第二页开头 " + Join(head(texts(e, 1), 2)));
    }
    {
        auto e = nine(StrokeSystem::Holographic, "h");
        Check(Join(texts(e)) == "丨 亅 是 上 里 时 国 小 中" && head(texts(e, 1), 3) == VS{"⼁", "⼅", "〡"}, "每页 9 个，全息码 H：第一页 " + Join(texts(e)) + "，第二页开头 " + Join(head(texts(e, 1), 3)));
    }
    {
        auto e = nine(StrokeSystem::Simplified, "t g n y");
        Check(allText(e) == "长 迄 𢖴 𨑞 𱝾 𲈤 ⻓" && Join(texts(e)) == "长 迄 𢖴 𨑞 𱝾 𲈤 ⻓", "每页 9 个，简化码 T G N Y：候选 " + allText(e) + "，都在第一页");
    }

    // Windows 的文本服务先问 OnTestKeyDown（Eats，只问不做），收的键才交给 Handle：两边对每个键的回答要一致。
    // 各种状态（没在打码、刚打完数字、打码中、翻到第二页、移过高亮、开着引号）下把所有的键逐个试一遍。
    {
        static const char32_t shifted[10] = {U')', U'!', U'@', U'#', U'$', U'%', U'^', U'&', U'*', U'('};
        std::vector<EngineKey> keys;
        for (char32_t c = U'a'; c <= U'z'; ++c) keys.push_back(EngineKey{KeyKind::Letter, c, 0});
        for (char32_t c = U'A'; c <= U'Z'; ++c) keys.push_back(EngineKey{KeyKind::Upper, c, 0});
        for (int d = 0; d < 10; ++d) {
            keys.push_back(EngineKey{KeyKind::Digit, static_cast<char32_t>(U'0' + d), d});
            keys.push_back(EngineKey{KeyKind::ShiftDigit, shifted[d], d});
            keys.push_back(EngineKey{KeyKind::KeypadDigit, static_cast<char32_t>(U'0' + d), d});
        }
        for (KeyKind k : {KeyKind::KeypadPlus, KeyKind::KeypadMinus, KeyKind::KeypadEnter, KeyKind::Space, KeyKind::Return,
                          KeyKind::Escape, KeyKind::Backspace, KeyKind::Left, KeyKind::Right, KeyKind::Up, KeyKind::Down,
                          KeyKind::PageUp, KeyKind::PageDown, KeyKind::Minus, KeyKind::Equal, KeyKind::Other})
            keys.push_back(EngineKey{k, 0, 0});
        for (char32_t c = 0x21; c <= 0x7E; ++c) {
            bool alnum = (c >= U'0' && c <= U'9') || (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z');
            if (!alnum) keys.push_back(EngineKey{KeyKind::Symbol, c, 0});
        }
        const EngineKey g{KeyKind::Letter, U'g', 0}, h{KeyKind::Letter, U'h', 0}, n{KeyKind::Letter, U'n', 0};
        const EngineKey k1{KeyKind::KeypadDigit, U'1', 1}, k2{KeyKind::KeypadDigit, U'2', 2};
        const EngineKey five{KeyKind::Digit, U'5', 5}, quote{KeyKind::Symbol, U'"', 0};
        const EngineKey pageDown{KeyKind::PageDown, 0, 0}, down{KeyKind::Down, 0, 0};
        const std::vector<std::vector<EngineKey>> states = {
            {}, {five}, {g}, {h, n}, {k1, k2}, {k1, pageDown}, {k2, down, down}, {quote}, {five, g},
        };
        int tried = 0, bad = 0;
        for (KeyLayout layout : {KeyLayout::Letters, KeyLayout::Digits})
            for (StrokeSystem system : {StrokeSystem::Simplified, StrokeSystem::Holographic})
                for (bool half : {false, true})
                    for (const auto &state : states) {
                        auto e = engine(system, layout);
                        e.config.halfWidthPunctuation = half;
                        for (const EngineKey &k : state) e.Handle(k);
                        for (const EngineKey &k : keys) {
                            StrokeEngine ask(e), act(e);
                            bool eats = ask.Eats(k);
                            EngineOutcome o = act.Handle(k);
                            bool took = o.handled || !o.commit.empty();
                            ++tried;
                            if (eats != took && ++bad <= 5)
                                std::printf("  不一致：键 %d 字 U+%04X，Eats %d，Handle %d\n", static_cast<int>(k.kind), static_cast<unsigned>(k.ch), eats, took);
                        }
                    }
        Check(tried > 9000 && bad == 0, "OnTestKeyDown 与 OnKeyDown 的回答一致：试了 " + std::to_string(tried) + " 次，不一致 " + std::to_string(bad) + " 次");
    }
    {
        // 没收的数字直接给了程序（Handle 没经手）：NotePassed 记下，接着的句号保持英文；再下一个句号出中文
        auto e = engine(StrokeSystem::Simplified);
        const EngineKey five{KeyKind::Digit, U'5', 5}, dot{KeyKind::Symbol, U'.', 0};
        bool digitPasses = !e.Eats(five);
        e.NotePassed(five);
        bool dotPasses = !e.Eats(dot);
        e.NotePassed(dot);
        EngineOutcome o = e.Handle(dot);
        Check(digitPasses && dotPasses && U8(o.commit) == "。", "数字后的句号保持英文：数字、句号都交给程序，再按句号出“" + U8(o.commit) + "”");
    }
    {
        // 候选窗上点翻页箭头、点候选
        auto e = engine(StrokeSystem::Holographic);
        type(e, "f j");
        e.PageBy(1);
        int page = e.Page();
        EngineOutcome o = e.Choose(0);
        Check(page == 1 && U8(o.commit) == "⼗" && !e.Composing(), "点翻页箭头到第 " + std::to_string(page + 1) + " 页，点第一个候选上屏“" + U8(o.commit) + "”");
    }

    tables.ApplyUse({});
    std::printf("%s\n", g_failed ? "自检没有通过" : "自检全部通过");
    return g_failed ? 1 : 0;
}
