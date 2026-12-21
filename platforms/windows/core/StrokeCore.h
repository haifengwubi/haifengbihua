// 海峰笔画输入法的查码和打字规则，与界面、与系统无关。Windows 版的文本服务、自检都用它。
// 照 macOS 版的 StrokeTable.swift、StrokeEngine.swift 写，两边逐条对得上；规则的出处是
// tools/lookup_ref.py 的 Table.candidates 和《海峰笔画输入法 Windows、macOS 程序技术规格》。
//
// 码表是 stroke-haifeng5.tsv（简化码）、stroke-haifeng10.tsv（全息码），由 tools/lookup_ref.py app 生成：
// 开头几行以 # 起首，以下每行“码<Tab>字<Tab>名次<Tab>种类<Tab>类别”。码用数字 1 至 0；
// 名次越小越靠前；种类 0 全码，1 六码，2 容错码的全码，3 容错码的六码；类别 1 是部首、笔画和符号。
//
// 文字一律用 UTF-32（std::u32string），一个候选是一个字符；与系统打交道时再换成 UTF-16。

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace hfbh {

enum class StrokeSystem { Simplified, Holographic };   // 简化码表“5”、全息码表“10”
enum class KeyLayout { Letters, Digits };              // 字母、主键盘数字行

// 一个候选：字的序号、取用的那一行、是否正好打完。
struct StrokeCandidate {
    int32_t ch;
    int32_t row;
    bool exact;
};

class StrokeTable {
public:
    // 读入码表文件的全部内容（UTF-8）。读不出任何一行时返回 false。
    bool Load(const std::string &bytes);

    size_t LineCount() const { return _lineCount; }
    size_t RowCount() const { return _rowStart.size(); }
    size_t CharCount() const { return _scalars.size(); }
    size_t LateCount() const;

    // 第 row 行的码（数字字符 '0'–'9'）。
    std::string Code(int32_t row) const { return std::string(_code.data() + _rowStart[row], _rowLen[row]); }
    uint8_t Kind(int32_t row) const { return _rowKind[row]; }
    char32_t Scalar(int32_t ch) const { return _scalars[ch]; }
    bool IsLate(int32_t ch) const { return _late[ch] != 0; }
    int32_t CharIndex(char32_t scalar) const;
    // 这个字的全码（种类为 0 的那一行）；没有时返回 false。
    bool MainCode(char32_t scalar, std::string *code) const;
    // 有没有哪一行的码以 prefix 开头。
    bool HasPrefix(const std::string &prefix) const;

    // 调频：换成一份新的调频记录（字 → 用过的次数），或者给一个字加一。
    void SetUse(const std::unordered_map<char32_t, int> &counts);
    void BumpUse(char32_t scalar);

    // 候选，已排好。useFrequency 为假时不看调频记录；page 是每页的候选个数。
    std::vector<StrokeCandidate> Candidates(const std::string &prefix, bool useFrequency, int page);

private:
    size_t LowerBound(const std::string &prefix) const;
    bool RowStarts(size_t r, const std::string &prefix) const;

    size_t _lineCount = 0;
    std::string _code;                       // 各行的码首尾相接
    std::vector<int32_t> _rowStart;          // 各行，按（码，名次，码位）排好
    std::vector<uint8_t> _rowLen;
    std::vector<int32_t> _rowChar;
    std::vector<int32_t> _rowRank;
    std::vector<uint8_t> _rowKind;
    std::vector<char32_t> _scalars;          // 各字
    std::vector<uint8_t> _late;
    std::unordered_map<char32_t, int32_t> _indexOf;
    std::vector<int32_t> _mainRow;
    std::vector<int32_t> _useCount;          // 调频：各字用过的次数
    std::vector<int32_t> _usedChars;
    std::vector<int32_t> _bestGen;           // 查码时的暂存
    std::vector<uint8_t> _bestExact;
    std::vector<int32_t> _bestRank;
    std::vector<uint8_t> _bestLen;
    std::vector<int32_t> _bestRow;
    int32_t _generation = 0;
};

// 两张码表，首次用到时读入。loader 给出某张表的文件内容，读不到时返回空串。
class StrokeTables {
public:
    explicit StrokeTables(std::function<std::string(StrokeSystem)> loader) : _loader(std::move(loader)) {}
    StrokeTable &Table(StrokeSystem system);
    bool Loaded(StrokeSystem system) const { return _loaded[Index(system)]; }
    void ApplyUse(const std::unordered_map<char32_t, int> &counts);
    void BumpUse(char32_t scalar);

private:
    static int Index(StrokeSystem s) { return s == StrokeSystem::Simplified ? 0 : 1; }
    std::function<std::string(StrokeSystem)> _loader;
    StrokeTable _tables[2];
    bool _loaded[2] = {false, false};
    std::unordered_map<char32_t, int> _use;
};

struct EngineConfig {
    StrokeSystem system = StrokeSystem::Simplified;
    KeyLayout layout = KeyLayout::Letters;
    int pageSize = 9;
    bool vertical = true;
    bool adjustFrequency = true;
    bool showHolographic = true;
    bool beep = false;
    bool halfWidthPunctuation = false;
    bool switchCommitsCode = true;
};

// 候选窗上的一个候选：字；提示（码元，数字字符），提示截短了没有，交叉的码元换不换色。
// 取用的是六码时 last 是末笔（hasLast 为真）：提示写成“还没打的前几笔…末笔”，省略号表示中间跳过了几笔。
struct PanelItem {
    std::u32string text;
    std::string hint;
    bool more = false;
    bool colorCross = false;
    bool hasLast = false;
    char last = 0;

    // 提示写成笔形，交叉的加“+”（自检、日志用；候选窗另按颜色画）。
    std::u32string HintText() const;
};

// 交给打字规则的键。
enum class KeyKind {
    Letter,        // 小写字母 ch
    Upper,         // 大写字母（按住 Shift 或大写锁定）
    Digit,         // 主键盘数字 digit
    ShiftDigit,    // 按住 Shift 的主键盘数字 digit，ch 是它本来出的字符
    KeypadDigit,   // 小键盘数字 digit
    KeypadPlus, KeypadMinus, KeypadEnter,
    Space, Return, Escape, Backspace,
    Left, Right, Up, Down, PageUp, PageDown,
    Minus, Equal,  // 主键盘的 - =
    Symbol,        // 其余看得见的 ASCII 字符 ch
    Other
};

struct EngineKey {
    KeyKind kind = KeyKind::Other;
    char32_t ch = 0;
    int digit = 0;
};

// 一个键的结果：收没收下，要上屏的字（没收下的键在它之后交给程序）。
struct EngineOutcome {
    bool handled = false;
    std::u32string commit;
};

class StrokeEngine {
public:
    StrokeEngine(StrokeTables &tables, std::function<void(char32_t)> onCommitChar);

    EngineConfig config;
    std::function<void()> beepSound;

    bool Composing() const { return !_code.empty(); }
    const std::string &Code() const { return _code; }
    StrokeSystem System() const { return _system; }
    size_t CandidateCount() const { return _cands.size(); }
    int PageSize() const { return config.pageSize < 1 ? 1 : config.pageSize; }
    int PageCount() const;
    int Page() const { return _page; }
    int Highlight() const { return _highlight; }
    bool HasPrevious() const { return _page > 0; }
    bool HasNext() const { return _page + 1 < PageCount(); }

    // 码元（数字字符）的笔形，交叉的加“+”。
    static std::u32string Shape(char unit);
    static std::u32string Spell(const std::string &units);
    static bool IsCrossing(char unit) { return unit == '0' || (unit >= '6' && unit <= '9'); }

    // 预编辑区：已经打的码，写成笔形。
    std::u32string Preedit() const { return Spell(_code); }

    std::vector<PanelItem> PageItems() const { return Items(_page); }
    std::vector<PanelItem> Items(int page) const;
    // 全部候选的字和是否正好打完（自检用）。
    std::vector<std::pair<std::u32string, bool>> AllCandidates() const;

    EngineOutcome Handle(const EngineKey &key);
    // 这个键收不收：Handle 会返回 handled 为真，或者要先上屏候选。不改变任何状态。
    // Windows 的文本服务先问 OnTestKeyDown（只问不做），收的键再交给 OnKeyDown（这时才调 Handle）。
    bool Eats(const EngineKey &key) const;
    // 没收的键直接给了程序，Handle 没有经手：照 Handle 的规矩记下它是不是数字（数字后的句号、逗号、冒号保持英文）。
    void NotePassed(const EngineKey &key);
    // 用鼠标点了本页第 index 个候选（从 0 起）；点了翻页的箭头。
    EngineOutcome Choose(int index);
    EngineOutcome PageBy(int delta);
    // 不打了：中英文切换时按设置把已打的键作为字母交出去，或者清掉；返回要上屏的字母。
    std::u32string EndComposition(bool keepLetters);
    // 清掉已经打的码，什么也不上屏（组合键、切换程序、点了别处时）。
    void Abandon() { Reset(); }

private:
    static char Unit(int digit) { return static_cast<char>('0' + (digit % 10)); }
    static char Merge(char unit);
    EngineOutcome Stroke(char unit, char32_t raw);
    void LookUp();
    EngineOutcome Move(int delta);
    EngineOutcome Turn(int delta);
    EngineOutcome Select(int n);
    EngineOutcome CommitHighlighted();
    EngineOutcome CommitAt(size_t index);
    void Reset();
    EngineOutcome SymbolKey(char32_t ch, bool afterDigit);
    bool SymbolEats(char32_t ch, bool afterDigit) const;
    static bool HasChinesePunctuation(char32_t ch, bool afterDigit);
    bool ChinesePunctuation(char32_t ch, bool afterDigit, std::u32string *mark);

    StrokeTables &_tables;
    std::function<void(char32_t)> _onCommitChar;
    std::string _code;
    std::u32string _typed;
    StrokeSystem _system = StrokeSystem::Simplified;
    std::vector<StrokeCandidate> _cands;
    int _page = 0;
    int _highlight = 0;
    bool _afterDigit = false;
    bool _doubleQuoteOpen = false;
    bool _singleQuoteOpen = false;
    int _titleDepth = 0;   // 已打开、还没有收的书名号有几层
};

// UTF-8、UTF-16 与 UTF-32 之间的换算（码表、设置文件和系统接口用）。
std::u32string FromUtf8(const std::string &s);
std::string ToUtf8(const std::u32string &s);
std::u16string ToUtf16(const std::u32string &s);
std::u32string FromUtf16(const std::u16string &s);

}  // namespace hfbh
