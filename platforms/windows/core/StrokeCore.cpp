// 海峰笔画输入法的查码和打字规则。说明见 StrokeCore.h。

#include "StrokeCore.h"

#include <algorithm>
#include <numeric>

namespace hfbh {

// ---------------------------------------------------------------- 文字换算

std::u32string FromUtf8(const std::string &s)
{
    std::u32string out;
    out.reserve(s.size());
    size_t i = 0, n = s.size();
    while (i < n) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp = 0;
        size_t len = 0;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; len = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; len = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; len = 4; }
        else { ++i; continue; }
        if (i + len > n) break;
        bool ok = true;
        for (size_t k = 1; k < len; ++k) {
            unsigned char d = static_cast<unsigned char>(s[i + k]);
            if ((d & 0xC0) != 0x80) { ok = false; break; }
            cp = (cp << 6) | (d & 0x3F);
        }
        if (ok) out.push_back(cp);
        i += ok ? len : 1;
    }
    return out;
}

std::string ToUtf8(const std::u32string &s)
{
    std::string out;
    out.reserve(s.size() * 3);
    for (char32_t cp : s) {
        if (cp < 0x80) out.push_back(static_cast<char>(cp));
        else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

std::u16string ToUtf16(const std::u32string &s)
{
    std::u16string out;
    out.reserve(s.size());
    for (char32_t cp : s) {
        if (cp >= 0x10000) {
            cp -= 0x10000;
            out.push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
            out.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF)));
        } else {
            out.push_back(static_cast<char16_t>(cp));
        }
    }
    return out;
}

std::u32string FromUtf16(const std::u16string &s)
{
    std::u32string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        char32_t c = s[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) {
            c = 0x10000 + ((c - 0xD800) << 10) + (s[i + 1] - 0xDC00);
            ++i;
        }
        out.push_back(c);
    }
    return out;
}

// ---------------------------------------------------------------- 码表

// 一个 UTF-8 字符（码表的“字”一栏）；不是恰好一个完整字符时返回 0。
static char32_t DecodeOne(const char *p, size_t len)
{
    if (len == 0) return 0;
    unsigned char c = static_cast<unsigned char>(p[0]);
    size_t need = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
    if (need == 0 || need != len) return 0;
    char32_t cp = need == 1 ? c : need == 2 ? (c & 0x1F) : need == 3 ? (c & 0x0F) : (c & 0x07);
    for (size_t k = 1; k < need; ++k) {
        unsigned char d = static_cast<unsigned char>(p[k]);
        if ((d & 0xC0) != 0x80) return 0;
        cp = (cp << 6) | (d & 0x3F);
    }
    return cp;
}

bool StrokeTable::Load(const std::string &bytes)
{
    std::vector<int32_t> starts, chars, ranks;
    std::vector<uint8_t> lens, kinds;
    std::string code;
    starts.reserve(230000);
    chars.reserve(230000);
    ranks.reserve(230000);
    lens.reserve(230000);
    kinds.reserve(230000);
    code.reserve(3000000);
    _indexOf.reserve(110000);
    _scalars.reserve(110000);
    _late.reserve(110000);
    const size_t n = bytes.size();
    size_t i = 0;
    while (i < n) {
        if (bytes[i] == '#') {
            while (i < n && bytes[i] != '\n') ++i;
            ++i;
            continue;
        }
        if (bytes[i] == '\n' || bytes[i] == '\r') { ++i; continue; }
        // 码：只能是数字 0–9
        size_t codeFrom = i;
        bool digits = true;
        while (i < n && bytes[i] != '\t' && bytes[i] != '\n') {
            if (bytes[i] < '0' || bytes[i] > '9') digits = false;
            ++i;
        }
        size_t codeLen = digits ? i - codeFrom : 0;
        if (i >= n || bytes[i] == '\n') { ++i; continue; }   // 没有第二栏的行不要
        ++i;
        // 字（UTF-8，一个字符）
        size_t charFrom = i;
        while (i < n && bytes[i] != '\t') ++i;
        char32_t scalar = DecodeOne(bytes.data() + charFrom, i - charFrom);
        ++i;
        // 名次、种类、类别
        int fields[3] = {0, 0, 0};
        for (int f = 0; f < 3; ++f) {
            int v = 0;
            while (i < n && bytes[i] >= '0' && bytes[i] <= '9') { v = v * 10 + (bytes[i] - '0'); ++i; }
            fields[f] = v;
            if (i < n && bytes[i] == '\t') ++i;
        }
        while (i < n && bytes[i] != '\n') ++i;
        ++i;
        if (codeLen == 0 || codeLen >= 256 || scalar == 0) continue;
        auto it = _indexOf.find(scalar);
        int32_t c;
        if (it == _indexOf.end()) {
            c = static_cast<int32_t>(_scalars.size());
            _indexOf.emplace(scalar, c);
            _scalars.push_back(scalar);
            _late.push_back(fields[2] == 1 ? 1 : 0);
        } else {
            c = it->second;
        }
        starts.push_back(static_cast<int32_t>(code.size()));
        code.append(bytes, codeFrom, codeLen);
        lens.push_back(static_cast<uint8_t>(codeLen));
        chars.push_back(c);
        ranks.push_back(fields[0]);
        kinds.push_back(static_cast<uint8_t>(fields[1]));
    }
    _lineCount = starts.size();
    if (_lineCount == 0) return false;

    // 按（码，名次，码位）排序。码的前 16 位先压成一个 64 位的数（每位 4 比特，1 至 10，不足补 0），
    // 绝大多数比较一次就分出先后；前 16 位相同的再逐位比。
    std::vector<int32_t> order(starts.size());
    std::iota(order.begin(), order.end(), 0);
    const char *buf = code.data();
    std::vector<uint64_t> keys(starts.size());
    for (size_t r = 0; r < starts.size(); ++r) {
        uint64_t k = 0;
        for (int p = 0; p < 16; ++p) {
            uint64_t v = p < lens[r] ? static_cast<uint64_t>(buf[starts[r] + p] - '0' + 1) : 0;
            k = (k << 4) | v;
        }
        keys[r] = k;
    }
    std::sort(order.begin(), order.end(), [&](int32_t a, int32_t b) {
        if (keys[a] != keys[b]) return keys[a] < keys[b];
        int sa = starts[a], sb = starts[b], la = lens[a], lb = lens[b];
        int m = std::min(la, lb);
        for (int k = 0; k < m; ++k) {
            unsigned char x = buf[sa + k], y = buf[sb + k];
            if (x != y) return x < y;
        }
        if (la != lb) return la < lb;
        if (ranks[a] != ranks[b]) return ranks[a] < ranks[b];
        return _scalars[chars[a]] < _scalars[chars[b]];
    });
    _code = std::move(code);
    size_t rows = order.size();
    _rowStart.resize(rows); _rowLen.resize(rows); _rowChar.resize(rows); _rowRank.resize(rows); _rowKind.resize(rows);
    for (size_t r = 0; r < rows; ++r) {
        int32_t o = order[r];
        _rowStart[r] = starts[o]; _rowLen[r] = lens[o]; _rowChar[r] = chars[o]; _rowRank[r] = ranks[o]; _rowKind[r] = kinds[o];
    }
    size_t count = _scalars.size();
    _mainRow.assign(count, -1);
    for (size_t r = 0; r < rows; ++r) {
        if (_rowKind[r] == 0 && _mainRow[_rowChar[r]] < 0) _mainRow[_rowChar[r]] = static_cast<int32_t>(r);
    }
    _useCount.assign(count, 0);
    _bestGen.assign(count, 0);
    _bestExact.assign(count, 0);
    _bestRank.assign(count, 0);
    _bestLen.assign(count, 0);
    _bestRow.assign(count, 0);
    return true;
}

size_t StrokeTable::LateCount() const
{
    return static_cast<size_t>(std::count(_late.begin(), _late.end(), 1));
}

int32_t StrokeTable::CharIndex(char32_t scalar) const
{
    auto it = _indexOf.find(scalar);
    return it == _indexOf.end() ? -1 : it->second;
}

bool StrokeTable::MainCode(char32_t scalar, std::string *code) const
{
    int32_t c = CharIndex(scalar);
    if (c < 0 || _mainRow[c] < 0) return false;
    *code = Code(_mainRow[c]);
    return true;
}

size_t StrokeTable::LowerBound(const std::string &prefix) const
{
    size_t lo = 0, hi = _rowStart.size();
    const char *buf = _code.data();
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        size_t s = _rowStart[mid], l = _rowLen[mid], k = 0;
        int cmp = 0;
        while (k < l && k < prefix.size()) {
            unsigned char x = buf[s + k], y = prefix[k];
            if (x != y) { cmp = x < y ? -1 : 1; break; }
            ++k;
        }
        if (cmp == 0 && k == l && l < prefix.size()) cmp = -1;
        if (cmp < 0) lo = mid + 1; else hi = mid;
    }
    return lo;
}

bool StrokeTable::RowStarts(size_t r, const std::string &prefix) const
{
    size_t l = _rowLen[r];
    if (l < prefix.size()) return false;
    return _code.compare(_rowStart[r], prefix.size(), prefix) == 0;
}

bool StrokeTable::HasPrefix(const std::string &prefix) const
{
    size_t r = LowerBound(prefix);
    return r < _rowStart.size() && RowStarts(r, prefix);
}

void StrokeTable::SetUse(const std::unordered_map<char32_t, int> &counts)
{
    for (int32_t c : _usedChars) _useCount[c] = 0;
    _usedChars.clear();
    for (const auto &kv : counts) {
        if (kv.second <= 0) continue;
        int32_t c = CharIndex(kv.first);
        if (c < 0) continue;
        _useCount[c] = kv.second;
        _usedChars.push_back(c);
    }
}

void StrokeTable::BumpUse(char32_t scalar)
{
    int32_t c = CharIndex(scalar);
    if (c < 0) return;
    if (_useCount[c] == 0) _usedChars.push_back(c);
    if (_useCount[c] < INT32_MAX) _useCount[c] += 1;
}

std::vector<StrokeCandidate> StrokeTable::Candidates(const std::string &prefix, bool useFrequency, int page)
{
    std::vector<StrokeCandidate> result;
    if (prefix.empty() || _rowStart.empty()) return result;
    if (++_generation <= 0) {
        std::fill(_bestGen.begin(), _bestGen.end(), 0);
        _generation = 1;
    }
    const int32_t g = _generation;
    std::vector<int32_t> touched;
    const size_t plen = prefix.size();
    for (size_t r = LowerBound(prefix); r < _rowStart.size() && RowStarts(r, prefix); ++r) {
        int32_t c = _rowChar[r];
        bool exact = _rowLen[r] == plen;
        int32_t rank = _rowRank[r];
        uint8_t len = _rowLen[r];
        if (_bestGen[c] != g) {
            _bestGen[c] = g;
            _bestExact[c] = exact; _bestRank[c] = rank; _bestLen[c] = len; _bestRow[c] = static_cast<int32_t>(r);
            touched.push_back(c);
        } else {
            // 行按码的字典序来，名次、码长都相同的，先来的码在前，不换
            bool better;
            if (exact != (_bestExact[c] != 0)) better = exact;
            else if (rank != _bestRank[c]) better = rank < _bestRank[c];
            else better = len < _bestLen[c];
            if (better) {
                _bestExact[c] = exact; _bestRank[c] = rank; _bestLen[c] = len; _bestRow[c] = static_cast<int32_t>(r);
            }
        }
    }
    std::sort(touched.begin(), touched.end(), [&](int32_t a, int32_t b) {
        if (useFrequency) {
            int32_t ua = _useCount[a], ub = _useCount[b];
            if (ua != ub) return ua > ub;
        }
        if (_bestRank[a] != _bestRank[b]) return _bestRank[a] < _bestRank[b];
        return _scalars[a] < _scalars[b];
    });
    std::vector<StrokeCandidate> first, lateOnes, rest;
    for (int32_t c : touched) {
        StrokeCandidate item{c, _bestRow[c], _bestExact[c] != 0};
        if (!item.exact) rest.push_back(item);
        else if (_late[c]) lateOnes.push_back(item);
        else first.push_back(item);
    }
    size_t want = page > static_cast<int>(first.size()) ? static_cast<size_t>(page) - first.size() : 0;
    size_t fill = std::min(rest.size(), want);
    result.reserve(touched.size());
    result.insert(result.end(), first.begin(), first.end());
    result.insert(result.end(), rest.begin(), rest.begin() + fill);
    result.insert(result.end(), lateOnes.begin(), lateOnes.end());
    result.insert(result.end(), rest.begin() + fill, rest.end());
    return result;
}

StrokeTable &StrokeTables::Table(StrokeSystem system)
{
    int k = Index(system);
    if (!_loaded[k]) {
        _loaded[k] = true;
        _tables[k].Load(_loader ? _loader(system) : std::string());
        _tables[k].SetUse(_use);
    }
    return _tables[k];
}

void StrokeTables::ApplyUse(const std::unordered_map<char32_t, int> &counts)
{
    _use = counts;
    for (int k = 0; k < 2; ++k)
        if (_loaded[k]) _tables[k].SetUse(counts);
}

void StrokeTables::BumpUse(char32_t scalar)
{
    _use[scalar] += 1;
    for (int k = 0; k < 2; ++k)
        if (_loaded[k]) _tables[k].BumpUse(scalar);
}

// ---------------------------------------------------------------- 打字规则

static const char *const kShapes[10] = {"乙+", "一", "丨", "丿", "丶", "乙", "一+", "丨+", "丿+", "丶+"};   // 码元 0–9

std::u32string PanelItem::HintText() const
{
    std::u32string s = StrokeEngine::Spell(hint);
    if (hasLast) s += U"…" + StrokeEngine::Shape(last);
    else if (more) s += U"…";
    return s;
}

StrokeEngine::StrokeEngine(StrokeTables &tables, std::function<void(char32_t)> onCommitChar)
    : _tables(tables), _onCommitChar(std::move(onCommitChar))
{
}

std::u32string StrokeEngine::Shape(char unit)
{
    if (unit < '0' || unit > '9') return U"?";
    return FromUtf8(kShapes[unit - '0']);
}

std::u32string StrokeEngine::Spell(const std::string &units)
{
    std::u32string s;
    for (char u : units) s += Shape(u);
    return s;
}

int StrokeEngine::PageCount() const
{
    int ps = PageSize();
    int n = static_cast<int>(_cands.size());
    return n == 0 ? 1 : (n + ps - 1) / ps;
}

std::vector<PanelItem> StrokeEngine::Items(int page) const
{
    std::vector<PanelItem> items;
    StrokeTable &table = _tables.Table(_system);
    int ps = PageSize();
    size_t start = std::min(static_cast<size_t>(page) * ps, _cands.size());
    size_t end = std::min(start + ps, _cands.size());
    for (size_t k = start; k < end; ++k) {
        const StrokeCandidate &c = _cands[k];
        PanelItem item;
        char32_t scalar = table.Scalar(c.ch);
        item.text = std::u32string(1, scalar);
        if (_system == StrokeSystem::Simplified && config.showHolographic) {
            std::string main;
            if (_tables.Table(StrokeSystem::Holographic).MainCode(scalar, &main)) {
                item.hint = main;
                item.colorCross = true;
            }
        } else if (!c.exact) {
            std::string rowCode = table.Code(c.row);
            uint8_t kind = table.Kind(c.row);
            if ((kind == 1 || kind == 3) && rowCode.size() == 6) {
                // 六码（前五笔加末笔）：前五笔里还没打的照写，再写省略号和末笔
                item.hint = _code.size() < 5 ? rowCode.substr(_code.size(), 5 - _code.size()) : std::string();
                item.hasLast = true;
                item.last = rowCode[5];
            } else {
                item.hint = rowCode.size() > _code.size() ? rowCode.substr(_code.size()) : std::string();
            }
        }
        item.more = !item.hasLast && item.hint.size() > 8;
        if (item.more) item.hint.resize(8);
        items.push_back(std::move(item));
    }
    return items;
}

std::vector<std::pair<std::u32string, bool>> StrokeEngine::AllCandidates() const
{
    std::vector<std::pair<std::u32string, bool>> out;
    StrokeTable &table = _tables.Table(_system);
    for (const auto &c : _cands) out.emplace_back(std::u32string(1, table.Scalar(c.ch)), c.exact);
    return out;
}

static char LetterUnit(char32_t ch)
{
    switch (ch) {
    case U'g': return '1';
    case U'h': return '2';
    case U't': return '3';
    case U'y': return '4';
    case U'n': return '5';
    case U'f': return '6';
    case U'j': return '7';
    case U'r': return '8';
    case U'u': return '9';
    case U'b': return '0';
    default: return 0;
    }
}

EngineOutcome StrokeEngine::Handle(const EngineKey &key)
{
    const EngineOutcome pass{false, U""}, consumed{true, U""};
    bool wasAfterDigit = _afterDigit;
    _afterDigit = false;
    bool vertical = config.vertical;
    bool composing = Composing();
    switch (key.kind) {
    case KeyKind::Letter: {
        char unit = config.layout == KeyLayout::Letters ? LetterUnit(key.ch) : 0;
        if (unit) return Stroke(unit, key.ch);
        return composing ? consumed : pass;
    }
    case KeyKind::Upper:
        return composing ? consumed : pass;
    case KeyKind::Digit:
        if (config.layout == KeyLayout::Digits) return Stroke(Unit(key.digit), static_cast<char32_t>(U'0' + key.digit));
        if (composing) return Select(key.digit == 0 ? 10 : key.digit);
        _afterDigit = true;
        return pass;
    case KeyKind::ShiftDigit:
        if (config.layout == KeyLayout::Digits && composing) return Select(key.digit == 0 ? 10 : key.digit);
        return SymbolKey(key.ch, wasAfterDigit);
    case KeyKind::KeypadDigit:
        return Stroke(Unit(key.digit), static_cast<char32_t>(U'0' + key.digit));
    case KeyKind::KeypadPlus:
        return composing ? Move(1) : pass;
    case KeyKind::KeypadMinus:
        return composing ? Move(-1) : pass;
    case KeyKind::KeypadEnter:
    case KeyKind::Space:
        return composing ? CommitHighlighted() : pass;
    case KeyKind::Return:
    case KeyKind::Escape:
        if (!composing) return pass;
        Reset();
        return consumed;
    case KeyKind::Backspace:
        if (!composing) return pass;
        _code.pop_back();
        if (!_typed.empty()) _typed.pop_back();
        if (_code.empty()) Reset(); else LookUp();
        return consumed;
    case KeyKind::Left:
        return composing ? (vertical ? Turn(-1) : Move(-1)) : pass;
    case KeyKind::Right:
        return composing ? (vertical ? Turn(1) : Move(1)) : pass;
    case KeyKind::Up:
        return composing ? (vertical ? Move(-1) : Turn(-1)) : pass;
    case KeyKind::Down:
        return composing ? (vertical ? Move(1) : Turn(1)) : pass;
    case KeyKind::PageUp:
        return composing ? Turn(-1) : pass;
    case KeyKind::PageDown:
        return composing ? Turn(1) : pass;
    case KeyKind::Minus:
        return composing ? Turn(-1) : SymbolKey(U'-', wasAfterDigit);
    case KeyKind::Equal:
        return composing ? Turn(1) : SymbolKey(U'=', wasAfterDigit);
    case KeyKind::Symbol:
        return SymbolKey(key.ch, wasAfterDigit);
    case KeyKind::Other:
    default:
        return composing ? consumed : pass;
    }
}

bool StrokeEngine::Eats(const EngineKey &key) const
{
    // 与 Handle 逐条对应：Handle 返回 handled 为真或者带着要上屏的字，这里就返回真
    bool composing = Composing();
    switch (key.kind) {
    case KeyKind::Letter:
        if (config.layout == KeyLayout::Letters && LetterUnit(key.ch)) return true;   // 笔画键：没有候选时也收下，不再收这一笔
        return composing;
    case KeyKind::Digit:
        return config.layout == KeyLayout::Digits || composing;
    case KeyKind::ShiftDigit:
        if (config.layout == KeyLayout::Digits && composing) return true;
        return SymbolEats(key.ch, _afterDigit);
    case KeyKind::KeypadDigit:
        return true;
    case KeyKind::Minus:
        return composing || SymbolEats(U'-', _afterDigit);
    case KeyKind::Equal:
        return composing || SymbolEats(U'=', _afterDigit);
    case KeyKind::Symbol:
        return SymbolEats(key.ch, _afterDigit);
    case KeyKind::Upper:
    case KeyKind::KeypadPlus: case KeyKind::KeypadMinus: case KeyKind::KeypadEnter:
    case KeyKind::Space: case KeyKind::Return: case KeyKind::Escape: case KeyKind::Backspace:
    case KeyKind::Left: case KeyKind::Right: case KeyKind::Up: case KeyKind::Down:
    case KeyKind::PageUp: case KeyKind::PageDown:
    case KeyKind::Other:
    default:
        return composing;
    }
}

void StrokeEngine::NotePassed(const EngineKey &key)
{
    _afterDigit = key.kind == KeyKind::Digit && config.layout == KeyLayout::Letters && !Composing();
}

EngineOutcome StrokeEngine::Choose(int index)
{
    if (!Composing()) return EngineOutcome{false, U""};
    return Select(index + 1);
}

EngineOutcome StrokeEngine::PageBy(int delta)
{
    if (!Composing()) return EngineOutcome{false, U""};
    return Turn(delta);
}

std::u32string StrokeEngine::EndComposition(bool keepLetters)
{
    if (!Composing()) return U"";
    std::u32string letters = keepLetters ? _typed : U"";
    Reset();
    return letters;
}

char StrokeEngine::Merge(char unit)
{
    // 简化码：交叉的码元并到不交叉的（6→1，7→2，8→3，9→4，0→5）
    if (unit >= '6' && unit <= '9') return static_cast<char>(unit - 5);
    if (unit == '0') return '5';
    return unit;
}

EngineOutcome StrokeEngine::Stroke(char unit, char32_t raw)
{
    if (_code.empty()) _system = config.system;   // 设置里换了码，从下一个字起生效
    char u = _system == StrokeSystem::Simplified ? Merge(unit) : unit;
    std::string next = _code + u;
    if (!_tables.Table(_system).HasPrefix(next)) {
        if (config.beep && beepSound) beepSound();
        return EngineOutcome{true, U""};
    }
    _code = next;
    _typed.push_back(raw);
    LookUp();
    return EngineOutcome{true, U""};
}

void StrokeEngine::LookUp()
{
    _cands = _tables.Table(_system).Candidates(_code, config.adjustFrequency, PageSize());
    _page = 0;
    _highlight = 0;
}

EngineOutcome StrokeEngine::Move(int delta)
{
    if (_cands.empty()) return EngineOutcome{true, U""};
    int ps = PageSize();
    int index = _page * ps + _highlight + delta;
    index = std::max(0, std::min(index, static_cast<int>(_cands.size()) - 1));
    _page = index / ps;
    _highlight = index % ps;
    return EngineOutcome{true, U""};
}

EngineOutcome StrokeEngine::Turn(int delta)
{
    int target = _page + delta;
    if (target >= 0 && target < PageCount()) {
        _page = target;
        _highlight = 0;
    }
    return EngineOutcome{true, U""};
}

EngineOutcome StrokeEngine::Select(int n)
{
    int ps = PageSize();
    long index = static_cast<long>(_page) * ps + n - 1;
    if (n < 1 || n > ps || index >= static_cast<long>(_cands.size())) return EngineOutcome{true, U""};
    return CommitAt(static_cast<size_t>(index));
}

EngineOutcome StrokeEngine::CommitHighlighted()
{
    size_t index = static_cast<size_t>(_page) * PageSize() + _highlight;
    if (index >= _cands.size()) {
        Reset();
        return EngineOutcome{true, U""};
    }
    return CommitAt(index);
}

EngineOutcome StrokeEngine::CommitAt(size_t index)
{
    char32_t scalar = _tables.Table(_system).Scalar(_cands[index].ch);
    if (config.adjustFrequency && _onCommitChar) _onCommitChar(scalar);
    Reset();
    return EngineOutcome{true, std::u32string(1, scalar)};
}

void StrokeEngine::Reset()
{
    _code.clear();
    _typed.clear();
    _cands.clear();
    _page = 0;
    _highlight = 0;
}

EngineOutcome StrokeEngine::SymbolKey(char32_t ch, bool afterDigit)
{
    std::u32string before = Composing() ? CommitHighlighted().commit : U"";
    std::u32string mark;
    if (!config.halfWidthPunctuation && ChinesePunctuation(ch, afterDigit, &mark)) return EngineOutcome{true, before + mark};
    // 没有对应中文标点的符号原样交给程序；打码中先上屏高亮的候选
    return EngineOutcome{false, before};
}

bool StrokeEngine::SymbolEats(char32_t ch, bool afterDigit) const
{
    if (Composing()) return true;   // 先上屏高亮的候选
    return !config.halfWidthPunctuation && HasChinesePunctuation(ch, afterDigit);
}

bool StrokeEngine::HasChinesePunctuation(char32_t ch, bool afterDigit)
{
    switch (ch) {
    case U',': case U'.': case U':':
        return !afterDigit;
    case U';': case U'?': case U'!': case U'\\': case U'(': case U')': case U'[': case U']': case U'{': case U'}':
    case U'<': case U'>': case U'^': case U'_': case U'$': case U'~': case U'`': case U'"': case U'\'':
        return true;
    default:
        return false;
    }
}

bool StrokeEngine::ChinesePunctuation(char32_t ch, bool afterDigit, std::u32string *mark)
{
    if (!HasChinesePunctuation(ch, afterDigit)) return false;
    switch (ch) {
    case U',': if (afterDigit) return false; *mark = U"，"; return true;
    case U'.': if (afterDigit) return false; *mark = U"。"; return true;
    case U':': if (afterDigit) return false; *mark = U"："; return true;
    case U';': *mark = U"；"; return true;
    case U'?': *mark = U"？"; return true;
    case U'!': *mark = U"！"; return true;
    case U'\\': *mark = U"、"; return true;
    case U'(': *mark = U"（"; return true;
    case U')': *mark = U"）"; return true;
    case U'[': *mark = U"【"; return true;
    case U']': *mark = U"】"; return true;
    case U'{': *mark = U"「"; return true;
    case U'}': *mark = U"」"; return true;
    case U'<':   // 书名号按层次：外层《》，里层〈〉
        ++_titleDepth;
        *mark = _titleDepth == 1 ? U"《" : U"〈";
        return true;
    case U'>':   // 没有打过左边的，照外层出
        if (_titleDepth > 0) --_titleDepth;
        *mark = _titleDepth == 0 ? U"》" : U"〉";
        return true;
    case U'^': *mark = U"……"; return true;
    case U'_': *mark = U"——"; return true;
    case U'$': *mark = U"￥"; return true;
    case U'~': *mark = U"～"; return true;
    case U'`': *mark = U"·"; return true;
    case U'"':
        _doubleQuoteOpen = !_doubleQuoteOpen;
        *mark = _doubleQuoteOpen ? U"“" : U"”";
        return true;
    case U'\'':
        _singleQuoteOpen = !_singleQuoteOpen;
        *mark = _singleQuoteOpen ? U"‘" : U"’";
        return true;
    default:
        return false;
    }
}

}  // namespace hfbh
