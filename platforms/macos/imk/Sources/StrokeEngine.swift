// 打字的规则：已经打的码、候选、高亮的位置，以及每个键做什么。与界面无关，自检（--selftest）也用它。
//
// 默认键位（字母）：
//   G H T Y N         横 竖 撇 点 折；F J R U B 是相交的横 竖 撇 点 折
//   小键盘 1–5、6–0   同 G H T Y N、F J R U B
//   空格、小键盘回车   上屏高亮的候选（一开始是首选）
//   主键盘数字 1–9、0  选本页第几个
//   ← →（横排）、↑ ↓（竖排）、小键盘 + -   移动高亮
//   主键盘 - =、PageUp PageDown、横排的 ↑ ↓、竖排的 ← →   翻页
//   退格               删掉最后一笔；删光了就不再打码
//   Esc、回车          清掉已经打的码
// 另一套键位是主键盘数字行：1–5、6–0 打笔画，Shift 加数字选字，其余同上。
// 用简化码时，相交的五个键照样收，并到不相交的五类里（按 F 等于按 G）。
// 打码中按了不是笔画键的字母、大写字母：不收，什么也不发生。没有在打码时，原样交给程序。
// 已经打的码在码表里一个字也对不上，就不收这一笔（可以出提示音）。
// 标点：中文标点，数字后的句号、逗号、冒号保持英文；打码中按标点，先上屏高亮的候选，再出标点。

import Foundation

struct EngineConfig {
    var system: StrokeSystem = .simplified
    var layout: KeyLayout = .letters
    var pageSize = 5
    var vertical = false
    var adjustFrequency = true
    var showHolographic = true
    var beep = false
    var halfWidthPunctuation = false
    var switchCommitsCode = true
}

/// 候选窗上的一个候选：字；提示（码元，1 至 0 的字节），提示截短了没有，相交的码元换不换色。
/// 取用的是六码时，last 是末笔：提示写成“还没打的前几笔…末笔”，省略号表示中间跳过了几笔。
struct PanelItem {
    let text: String
    let hint: [UInt8]
    let more: Bool
    let colorCross: Bool
    var last: UInt8? = nil

    /// 提示写成笔形，交叉的加“+”（自检、日志用；候选窗另按颜色画）。
    var hintText: String {
        StrokeEngine.spell(hint) + (last.map { "…" + StrokeEngine.shape($0) } ?? (more ? "…" : ""))
    }
}

/// 交给打字规则的键。
enum EngineKey: Equatable {
    case letter(Character)            // 小写字母
    case upper(Character)             // 大写字母（按住 Shift 或大写锁定）
    case digit(Int)                   // 主键盘数字
    case shiftDigit(Int, Character)   // 按住 Shift 的主键盘数字，带着它本来出的字符
    case keypadDigit(Int)
    case keypadPlus, keypadMinus, keypadEnter
    case space, returnKey, escape, backspace
    case left, right, up, down, pageUp, pageDown
    case minus, equal                 // 主键盘的 - =
    case symbol(Character)            // 其余看得见的 ASCII 字符
    case other
}

/// 一个键的结果：收没收下，要上屏的字（没收下的键在它之后交给程序）。
struct EngineOutcome: Equatable {
    var handled: Bool
    var commit: String = ""

    static let pass = EngineOutcome(handled: false)
    static let consumed = EngineOutcome(handled: true)
}

final class StrokeEngine {
    private static let letterUnits: [Character: UInt8] = [
        "g": 49, "h": 50, "t": 51, "y": 52, "n": 53,
        "f": 54, "j": 55, "r": 56, "u": 57, "b": 48,
    ]
    private static let shapeNames: [UInt8: String] = [
        49: "一", 50: "丨", 51: "丿", 52: "丶", 53: "乙",
        54: "一+", 55: "丨+", 56: "丿+", 57: "丶+", 48: "乙+",
    ]

    var config = EngineConfig()
    let frequency: UserFrequency
    var beepSound: () -> Void = {}
    var tables: (StrokeSystem) -> StrokeTable = { StrokeTables.table($0) }

    private(set) var code: [UInt8] = []
    private var typed = ""
    private(set) var system: StrokeSystem = .simplified
    private var cands: [StrokeCandidate] = []
    private(set) var page = 0
    private(set) var highlight = 0
    private var afterDigit = false
    private var doubleQuoteOpen = false
    private var singleQuoteOpen = false
    /// 已打开、还没有收的书名号有几层
    private var titleDepth = 0

    init(frequency: UserFrequency) {
        self.frequency = frequency
    }

    var composing: Bool { !code.isEmpty }
    var candidateCount: Int { cands.count }
    private var pageSize: Int { max(1, config.pageSize) }
    var pageCount: Int { max(1, (cands.count + pageSize - 1) / pageSize) }
    var hasPrevious: Bool { page > 0 }
    var hasNext: Bool { page + 1 < pageCount }

    /// 码元 1 至 0（字节）的笔形，相交的加“+”。
    static func shape(_ unit: UInt8) -> String { shapeNames[unit] ?? "?" }

    static func spell<S: Sequence>(_ units: S) -> String where S.Element == UInt8 {
        units.map { shape($0) }.joined()
    }

    static func isCrossing(_ unit: UInt8) -> Bool { unit == 48 || (54...57).contains(unit) }

    /// 预编辑区：已经打的码，写成笔形。
    var preedit: String { Self.spell(code) }

    /// 本页的候选。
    var pageItems: [PanelItem] { items(onPage: page) }

    func items(onPage p: Int) -> [PanelItem] {
        let table = tables(system)
        let start = min(p * pageSize, cands.count), end = min(start + pageSize, cands.count)
        return cands[start..<end].map { c in
            let text = table.text(c.char)
            var hint: [UInt8] = []
            var color = false
            var last: UInt8? = nil
            if system == .simplified && config.showHolographic {
                if let scalar = text.unicodeScalars.first, let main = tables(.holographic).mainCode(of: scalar.value) {
                    hint = Array(main)
                    color = true
                }
            } else if !c.exact {
                let rowCode = table.code(ofRow: c.row)
                let kind = table.kind(ofRow: c.row)
                if (kind == 1 || kind == 3) && rowCode.count == 6 {
                    // 六码（前五笔加末笔）：前五笔里还没打的照写，再写省略号和末笔
                    hint = Array(rowCode.prefix(5).dropFirst(code.count))
                    last = rowCode.last
                } else {
                    hint = Array(rowCode.dropFirst(code.count))
                }
            }
            let more = last == nil && hint.count > 8
            if more { hint = Array(hint.prefix(8)) }
            return PanelItem(text: text, hint: hint, more: more, colorCross: color, last: last)
        }
    }

    /// 全部候选的字和是否正好打完（自检用）。
    var allCandidates: [(text: String, exact: Bool)] {
        let table = tables(system)
        return cands.map { (text: table.text($0.char), exact: $0.exact) }
    }

    // MARK: 按键

    func handle(_ key: EngineKey) -> EngineOutcome {
        let wasAfterDigit = afterDigit
        afterDigit = false
        let vertical = config.vertical
        switch key {
        case .letter(let ch):
            if config.layout == .letters, let unit = Self.letterUnits[ch] { return stroke(unit, raw: String(ch)) }
            return composing ? .consumed : .pass
        case .upper:
            return composing ? .consumed : .pass
        case .digit(let d):
            if config.layout == .digits { return stroke(Self.unit(d), raw: String(d)) }
            if composing { return select(d == 0 ? 10 : d) }
            afterDigit = true
            return .pass
        case .shiftDigit(let d, let produced):
            if config.layout == .digits && composing { return select(d == 0 ? 10 : d) }
            return symbol(produced, afterDigit: wasAfterDigit)
        case .keypadDigit(let d):
            return stroke(Self.unit(d), raw: String(d))
        case .keypadPlus:
            return composing ? move(1) : .pass
        case .keypadMinus:
            return composing ? move(-1) : .pass
        case .keypadEnter, .space:
            return composing ? commitHighlighted() : .pass
        case .returnKey, .escape:
            guard composing else { return .pass }
            reset()
            return .consumed
        case .backspace:
            guard composing else { return .pass }
            code.removeLast()
            if !typed.isEmpty { typed.removeLast() }
            if code.isEmpty { reset() } else { lookUp() }
            return .consumed
        case .left:
            return composing ? (vertical ? turn(-1) : move(-1)) : .pass
        case .right:
            return composing ? (vertical ? turn(1) : move(1)) : .pass
        case .up:
            return composing ? (vertical ? move(-1) : turn(-1)) : .pass
        case .down:
            return composing ? (vertical ? move(1) : turn(1)) : .pass
        case .pageUp:
            return composing ? turn(-1) : .pass
        case .pageDown:
            return composing ? turn(1) : .pass
        case .minus:
            return composing ? turn(-1) : symbol("-", afterDigit: wasAfterDigit)
        case .equal:
            return composing ? turn(1) : symbol("=", afterDigit: wasAfterDigit)
        case .symbol(let ch):
            return symbol(ch, afterDigit: wasAfterDigit)
        case .other:
            return composing ? .consumed : .pass
        }
    }

    /// 不打了：中英文切换时按设置把已打的键作为字母交出去，或者清掉；返回要上屏的字母。
    func endComposition(keepLetters: Bool) -> String {
        guard composing else { return "" }
        let letters = keepLetters ? typed : ""
        reset()
        return letters
    }

    /// 清掉已经打的码，什么也不上屏（组合键、切换程序、点了别处时）。
    func abandon() {
        reset()
    }

    // MARK: 码与候选

    private static func unit(_ digit: Int) -> UInt8 { UInt8(48 + (digit % 10)) }

    /// 简化码：相交的码元并到不相交的（6→1，7→2，8→3，9→4，0→5）。
    private static func merge(_ unit: UInt8) -> UInt8 {
        switch unit {
        case 54...57: return unit - 5
        case 48: return 53
        default: return unit
        }
    }

    private func stroke(_ unit: UInt8, raw: String) -> EngineOutcome {
        if code.isEmpty { system = config.system }   // 设置里换了码，从下一个字起生效
        let u = system == .simplified ? Self.merge(unit) : unit
        let next = code + [u]
        guard tables(system).hasPrefix(next) else {
            if config.beep { beepSound() }
            return .consumed
        }
        code = next
        typed += raw
        lookUp()
        return .consumed
    }

    private func lookUp() {
        cands = tables(system).candidates(code, useFrequency: config.adjustFrequency, page: pageSize)
        page = 0
        highlight = 0
    }

    private func move(_ delta: Int) -> EngineOutcome {
        guard !cands.isEmpty else { return .consumed }
        let index = min(max(page * pageSize + highlight + delta, 0), cands.count - 1)
        page = index / pageSize
        highlight = index % pageSize
        return .consumed
    }

    private func turn(_ delta: Int) -> EngineOutcome {
        let target = page + delta
        if target >= 0 && target < pageCount {
            page = target
            highlight = 0
        }
        return .consumed
    }

    private func select(_ n: Int) -> EngineOutcome {
        let index = page * pageSize + n - 1
        guard n >= 1, n <= pageSize, index < cands.count else { return .consumed }
        return commit(at: index)
    }

    private func commitHighlighted() -> EngineOutcome {
        let index = page * pageSize + highlight
        guard index < cands.count else {
            reset()
            return .consumed
        }
        return commit(at: index)
    }

    private func commit(at index: Int) -> EngineOutcome {
        let text = tables(system).text(cands[index].char)
        if config.adjustFrequency { frequency.bump(text) }
        reset()
        return EngineOutcome(handled: true, commit: text)
    }

    private func reset() {
        code = []
        typed = ""
        cands = []
        page = 0
        highlight = 0
    }

    // MARK: 标点

    private func symbol(_ ch: Character, afterDigit: Bool) -> EngineOutcome {
        let before = composing ? commitHighlighted().commit : ""
        if !config.halfWidthPunctuation, let mark = chinesePunctuation(ch, afterDigit: afterDigit) {
            return EngineOutcome(handled: true, commit: before + mark)
        }
        // 没有对应中文标点的符号原样交给程序；打码中先上屏高亮的候选
        return EngineOutcome(handled: false, commit: before)
    }

    private func chinesePunctuation(_ ch: Character, afterDigit: Bool) -> String? {
        switch ch {
        case ",": return afterDigit ? nil : "，"
        case ".": return afterDigit ? nil : "。"
        case ":": return afterDigit ? nil : "："
        case ";": return "；"
        case "?": return "？"
        case "!": return "！"
        case "\\": return "、"
        case "(": return "（"
        case ")": return "）"
        case "[": return "【"
        case "]": return "】"
        case "{": return "「"
        case "}": return "」"
        case "<":   // 书名号按层次：外层《》，里层〈〉
            titleDepth += 1
            return titleDepth == 1 ? "《" : "〈"
        case ">":   // 没有打过左边的，照外层出
            titleDepth = max(titleDepth - 1, 0)
            return titleDepth == 0 ? "》" : "〉"
        case "^": return "……"
        case "_": return "——"
        case "$": return "￥"
        case "~": return "～"
        case "`": return "·"
        case "\"":
            doubleQuoteOpen.toggle()
            return doubleQuoteOpen ? "“" : "”"
        case "'":
            singleQuoteOpen.toggle()
            return singleQuoteOpen ? "‘" : "’"
        default:
            return nil
        }
    }
}
