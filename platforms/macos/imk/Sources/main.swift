// 海峰笔画 macOS 输入法：程序入口。
//
// 平时由系统的输入法服务启动，建立 IMKServer 后进入事件循环。
// 从输入法文件夹以外的地方（例如解压在“下载”里）双击打开时，把自己装进 ~/Library/Input Methods，
// 见 SelfInstall.swift。
// 在终端里带参数运行时只做注册工作：
//   --install        向系统注册本输入法，启用输入模式，并尽量切换过去
//   --status         列出系统里登记的海峰笔画输入模式及其状态
//   --uninstall      停用海峰笔画（删除程序包后注销重新登录即彻底移除）
//   --selftest [用例文件]  读入两张码表核对行数，跑完检验用例（默认用程序包里的 lookup_cases.tsv）
//                    和规格里的按键例子，供构建时检查
//   --self-install   把这一份装进 ~/Library/Input Methods 并注册（与双击安装相同，只是不弹窗）

import Carbon
import Cocoa
import InputMethodKit

let bundleID = Bundle.main.bundleIdentifier ?? "com.haifengbihua.inputmethod.HaifengBihua"
let modeIDs = ["\(bundleID).stroke"]

func sourceID(_ source: TISInputSource) -> String {
    guard let raw = TISGetInputSourceProperty(source, kTISPropertyInputSourceID) else { return "" }
    return Unmanaged<CFString>.fromOpaque(raw).takeUnretainedValue() as String
}

func boolProperty(_ source: TISInputSource, _ key: CFString) -> Bool {
    guard let raw = TISGetInputSourceProperty(source, key) else { return false }
    return CFBooleanGetValue(Unmanaged<CFBoolean>.fromOpaque(raw).takeUnretainedValue())
}

/// 系统里登记的海峰笔画输入模式。
func modeSources() -> [(String, TISInputSource)] {
    guard let list = TISCreateInputSourceList(nil, true)?.takeRetainedValue() as? [TISInputSource] else { return [] }
    var found: [String: TISInputSource] = [:]
    for source in list {
        let id = sourceID(source)
        if modeIDs.contains(id) { found[id] = source }
    }
    return modeIDs.compactMap { id in found[id].map { (id, $0) } }
}

func describe(_ source: TISInputSource) -> String {
    let enabled = boolProperty(source, kTISPropertyInputSourceIsEnabled) ? "已启用" : "未启用"
    let selected = boolProperty(source, kTISPropertyInputSourceIsSelected) ? "，当前使用中" : ""
    return enabled + selected
}

func status() -> Int32 {
    print("程序位置：\(Bundle.main.bundlePath)")
    let sources = modeSources()
    if sources.isEmpty {
        print("系统里还没有登记海峰笔画的输入模式。")
        return 1
    }
    for (id, source) in sources { print("\(id)：\(describe(source))") }
    return 0
}

func modeInUse() -> Bool {
    modeSources().contains { boolProperty($0.1, kTISPropertyInputSourceIsSelected) }
}

/// 切换到海峰笔画。刚注册、刚启用的输入模式，系统有时要过一会儿才肯切换；
/// 从“终端”这类没有窗口的程序里切换，系统也可能不答应。所以多试几次，不成也不算出错。
func selectFirstMode() -> Bool {
    for attempt in 0..<5 {
        if attempt > 0 { Thread.sleep(forTimeInterval: 0.4) }
        guard let (_, source) = modeSources().first,
              boolProperty(source, kTISPropertyInputSourceIsSelectCapable) else { continue }
        if TISSelectInputSource(source) == noErr { return true }
    }
    return false
}

func install() -> Int32 {
    print("程序位置：\(Bundle.main.bundlePath)")
    let status = TISRegisterInputSource(Bundle.main.bundleURL as CFURL)
    print(status == noErr ? "向系统注册：成功" : "向系统注册：失败，错误码 \(status)")
    if status != noErr { return 1 }

    let sources = modeSources()
    if sources.isEmpty {
        print("系统暂时还没列出海峰笔画的输入模式。请注销后重新登录，再到“\(inputSourcesSettingsPath)”里点“+”，在简体中文下添加。")
        return 0
    }
    for (id, source) in sources where !boolProperty(source, kTISPropertyInputSourceIsEnabled) {
        let result = TISEnableInputSource(source)
        print("启用 \(id)：\(result == noErr ? "成功" : "失败，错误码 \(result)")")
    }
    if !modeInUse() { _ = selectFirstMode() }
    for (id, source) in modeSources() { print("\(id)：\(describe(source))") }
    if modeInUse() {
        print("装好了，现在用的就是“海峰笔画”。简化码、全息码和键位在“海峰笔画设置…”里选。")
    } else {
        print("装好了。请在菜单栏的输入法菜单里选“海峰笔画”；简化码、全息码和键位在“海峰笔画设置…”里选。如果菜单里没有，请注销后重新登录。")
    }
    return 0
}

func uninstall() -> Int32 {
    for (id, source) in modeSources() {
        let result = TISDisableInputSource(source)
        print("停用 \(id)：\(result == noErr ? "成功" : "失败，错误码 \(result)")")
    }
    print("删除 ~/Library/Input Methods/HaifengBihua.app 后注销重新登录，即可彻底移除。")
    return 0
}

// MARK: 自检

func selftest(_ casesPath: String?) -> Int32 {
    var failed = false
    func check(_ ok: Bool, _ text: String) {
        print((ok ? "✓ " : "✗ ") + text)
        if !ok { failed = true }
    }
    func digits(_ s: String) -> [UInt8] { Array(s.utf8) }
    func ms(_ since: Date) -> Int { Int(Date().timeIntervalSince(since) * 1000) }

    // 码表
    let started = Date()
    let t5 = StrokeTables.table(.simplified), t10 = StrokeTables.table(.holographic)
    check(t5.lineCount == 221_573 && t10.lineCount == 225_373,
          "读入两张码表：简化码 \(t5.lineCount) 行，全息码 \(t10.lineCount) 行（用时 \(ms(started)) 毫秒）")
    check(t5.charCount == 102_379 && t10.charCount == 102_379 && t5.lateCount == 381 && t10.lateCount == 381,
          "两张表各 \(t5.charCount)、\(t10.charCount) 个字符，部首、笔画和符号各 \(t5.lateCount)、\(t10.lateCount) 个")

    // 速度：打第一键时对得上的行最多
    for (table, first, want, name) in [(t5, "1", 29_581, "简化码打横"), (t10, "3", 23_246, "全息码打撇")] {
        var best = Int.max, count = 0
        for _ in 0..<5 {
            let t = Date()
            count = table.candidates(digits(first), useFrequency: true, page: 5).count
            best = min(best, ms(t))
        }
        check(count == want, "\(name)：\(count) 个候选，用时 \(best) 毫秒\(best > 30 ? "（超过 30 毫秒）" : "")")
    }

    // 检验用例
    let path = casesPath ?? Bundle.main.path(forResource: "lookup_cases", ofType: "tsv")
    if let path = path, let text = try? String(contentsOfFile: path, encoding: .utf8) {
        var total = 0, bad = 0
        for line in text.split(separator: "\n") where !line.hasPrefix("#") {
            let f = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard f.count == 6, let page = Int(f[3]), let want = Int(f[4]) else {
                bad += 1
                continue
            }
            total += 1
            let table = f[0] == "5" ? t5 : t10
            var use: [UInt32: Int] = [:]
            for item in f[2].split(separator: ",") {
                let kv = item.split(separator: "=")
                if kv.count == 2, let s = kv[0].unicodeScalars.first, let n = Int(kv[1]) { use[s.value] = n }
            }
            table.setUse(use)
            let cands = table.candidates(digits(f[1]), useFrequency: true, page: page)
            let got = cands.prefix(12).map {
                "\(table.text($0.char)):\(String(decoding: table.code(ofRow: $0.row), as: UTF8.self))\($0.exact ? "=" : "")"
            }.joined(separator: " ")
            if cands.count != want || got != f[5] {
                bad += 1
                if bad <= 5 { print("  用例不符：\(f[0]) \(f[1]) \(f[2])：\(cands.count) 个 \(got)；应为 \(want) 个 \(f[5])") }
            }
        }
        t5.setUse([:])
        t10.setUse([:])
        check(total > 5_000 && bad == 0, "检验用例 \(total) 条，不符 \(bad) 条")
    } else {
        check(false, "读不到检验用例 \(path ?? "lookup_cases.tsv")")
    }

    // 按键：规格第八节的例子（默认键位、每页 5 个，调频关闭，除非另说）
    let memory = UserFrequency(directory: nil)
    func engine(_ system: StrokeSystem, layout: KeyLayout = .letters, frequency: Bool = false,
                pageSize: Int = 5) -> StrokeEngine {
        StrokeTables.applyUse([:])
        let e = StrokeEngine(frequency: memory)
        e.config = EngineConfig(system: system, layout: layout, pageSize: pageSize, vertical: false, adjustFrequency: frequency,
                                beep: false, halfWidthPunctuation: false, switchCommitsCode: true)
        return e
    }
    func keys(_ script: String) -> [EngineKey] {
        script.split(separator: " ").map { token -> EngineKey in
            switch token {
            case "␣": return .space
            case "⌫": return .backspace
            case "⎋": return .escape
            case "⏎": return .returnKey
            case "K⏎": return .keypadEnter
            case ",", "<", ">": return .symbol(Character(String(token)))
            default:
                if token.hasPrefix("K"), let d = Int(token.dropFirst()) { return .keypadDigit(d) }
                if token.hasPrefix("!"), let d = Int(token.dropFirst()) { return .shiftDigit(d, "!") }
                if let d = Int(token) { return .digit(d) }
                if token.count == 1, let c = token.first, c.isUppercase { return .upper(c) }
                return .letter(token.first ?? "?")
            }
        }
    }
    func type(_ e: StrokeEngine, _ script: String) -> EngineOutcome {
        var last = EngineOutcome.pass
        for key in keys(script) { last = e.handle(key) }
        return last
    }
    func texts(_ e: StrokeEngine, page: Int = 0) -> [String] { e.items(onPage: page).map { $0.text } }
    func exacts(_ e: StrokeEngine) -> [Bool] { e.allCandidates.prefix(5).map { $0.exact } }
    func list(_ a: [String]) -> String { a.joined(separator: " ") }

    var e = engine(.holographic)
    _ = type(e, "f j")
    check(e.preedit == "一+丨+" && list(texts(e)) == "十 𬂛 𬺰 地 去" && exacts(e) == [true, true, true, false, false]
          && Array(texts(e, page: 1).prefix(2)) == ["⼗", "〸"],
          "全息码 F J：预编辑区“\(e.preedit)”，第一页 \(list(texts(e)))，第二页开头 \(list(Array(texts(e, page: 1).prefix(2))))")
    e = engine(.holographic)
    var o = type(e, "f j ␣")
    check(o.commit == "十", "全息码 F J 空格：上屏“\(o.commit)”")
    e = engine(.holographic)
    o = type(e, "f j 3")
    check(o.commit == "𬺰", "全息码 F J 3：上屏“\(o.commit)”")
    e = engine(.holographic)
    _ = type(e, "h b f j")
    check(e.allCandidates.first?.exact == true && list(texts(e)) == "中 由 虫 贵 曲", "全息码 H B F J：\(list(texts(e)))，第一个正好打完")
    e = engine(.holographic)
    _ = type(e, "h b f j g g t")
    let fourShown = list(e.allCandidates.map { $0.text })
    o = type(e, "3")
    check(fourShown == "𬱖 畁 頔 𲅨" && o.commit == "頔", "全息码 H B F J G G T：候选 \(fourShown)；按 3 上屏“\(o.commit)”")
    e = engine(.holographic)
    _ = type(e, "n")
    check(list(texts(e)) == "乙 〇 乚 乛 𠃉" && exacts(e) == [true, true, true, true, true], "全息码 N：第一页 \(list(texts(e)))，都正好打完")
    e = engine(.holographic)
    o = type(e, "u")
    check(o.handled && !e.composing, "全息码 U：没有候选，不收")
    e = engine(.holographic)
    _ = type(e, "y y n n j f")
    check(e.allCandidates.first?.text == "字" && e.allCandidates.first?.exact == true, "全息码 Y Y N N J F：第一个是“\(e.allCandidates.first?.text ?? "")”")
    e = engine(.holographic)
    _ = type(e, "h")
    check(list(texts(e)) == "丨 亅 是 上 里" && Array(exacts(e).prefix(2)) == [true, true]
          && Array(texts(e, page: 1).prefix(3)) == ["⼁", "⼅", "〡"],
          "全息码 H：第一页 \(list(texts(e)))，第二页开头 \(list(Array(texts(e, page: 1).prefix(3))))")

    e = engine(.simplified)
    _ = type(e, "g")
    check(list(texts(e)) == "一 不 在 有 来" && Array(texts(e, page: 1).prefix(3)) == ["⼀", "㇀", "㇐"],
          "简化码 G：第一页 \(list(texts(e)))，第二页开头 \(list(Array(texts(e, page: 1).prefix(3))))")
    e = engine(.simplified)
    _ = type(e, "g h")
    let ghFirst = list(texts(e)), ghSecond = list(texts(e, page: 1))
    check(ghFirst == "十 丁 丅 𬂛 𬺰" && exacts(e) == [true, true, true, true, true] && ghSecond == "𠃎 ⼗ 〸 地 要",
          "简化码 G H：第一页 \(ghFirst)，第二页 \(ghSecond)")
    // 用简化码时 F J R U B、6 至 0 不是笔画键：没有在打码时交给程序，打码中不收
    e = engine(.simplified)
    let idle = [type(e, "f"), type(e, "b"), type(e, "K6"), type(e, "K0")]
    _ = type(e, "g h f j r u b K7")
    check(idle.allSatisfy { $0 == .pass } && e.preedit == "一丨" && list(texts(e)) == ghFirst && list(texts(e, page: 1)) == ghSecond,
          "简化码 F J R U B、小键盘 6 至 0 不是笔画键：G H 之后再按，预编辑区仍是“\(e.preedit)”，候选不变")
    e = engine(.simplified, layout: .digits)
    let sixIdle = type(e, "6")
    _ = type(e, "1 2 7 0")
    check(sixIdle == .pass && e.preedit == "一丨", "简化码、主键盘数字行：没有在打码时 6 就是数字，1 2 之后按 7、0 不收")
    e = engine(.simplified)
    _ = type(e, "h n g h")
    check(list(texts(e)) == "中 𠮝 𭁟 同 路" && Array(exacts(e).prefix(4)) == [true, true, true, false], "简化码 H N G H：\(list(texts(e)))")
    e = engine(.simplified)
    _ = type(e, "g h t y")
    check(texts(e).first == "木", "简化码 G H T Y：第一个是“\(texts(e).first ?? "")”")

    e = engine(.holographic)
    _ = type(e, "h b f j ⌫")
    let afterBack = list(e.allCandidates.map { $0.text })
    let fresh = engine(.holographic)
    _ = type(fresh, "h b f")
    check(e.preedit == "丨乙+一+" && afterBack == list(fresh.allCandidates.map { $0.text }), "打码中按退格：删最后一笔，候选跟着变")
    e = engine(.holographic)
    o = type(e, "f j ⎋")
    check(!e.composing && o.commit.isEmpty, "打码中按 Esc：清空，什么也不上屏")
    e = engine(.holographic)
    _ = type(e, "f j")
    let before = list(texts(e))
    o = type(e, "d")
    check(o.handled && o.commit.isEmpty && e.composing && list(texts(e)) == before, "打码中按 D：什么也不发生")
    o = type(e, "D")
    check(o.handled && o.commit.isEmpty && e.composing, "打码中按大写字母：什么也不发生")
    o = type(e, "⏎")
    check(o.handled && o.commit.isEmpty && !e.composing, "打码中按回车：清掉已打的码")
    e = engine(.holographic)
    o = type(e, "f j ,")
    check(o.commit == "十，", "打码中按逗号：上屏“\(o.commit)”")
    // 书名号按层次出，与海峰五笔相同；没有打过左边的，右书名号照外层出，不影响后面的
    func marks(_ e: StrokeEngine, _ script: String) -> String { keys(script).map { e.handle($0).commit }.joined() }
    e = engine(.holographic)
    let titles = [marks(e, "< >"), marks(e, "< < > >"), marks(e, "< < < > > >"), marks(e, "> < < > >"), marks(e, "f j < f j < > >")]
    check(titles == ["《》", "《〈〉》", "《〈〈〉〉》", "》《〈〉》", "十《十〈〉》"], "书名号的层次：\(list(titles))")
    e = engine(.holographic)
    o = type(e, "d")
    check(o == .pass, "没有在打码时按 D：交给程序")

    e = engine(.holographic, frequency: true)
    o = type(e, "h b f j g g t 3")
    _ = type(e, "h")
    check(o.commit == "頔" && list(texts(e)) == "丨 亅 頔 是 上", "调频：上屏“頔”后再按 H，第一页 \(list(texts(e)))")

    e = engine(.holographic, layout: .digits)
    _ = type(e, "6 7")
    let digitFirst = texts(e).first ?? ""
    o = type(e, "!1")
    check(digitFirst == "十" && o.commit == "十", "主键盘数字行：6 7 第一个是“\(digitFirst)”，Shift 加 1 上屏“\(o.commit)”")
    e = engine(.holographic, layout: .digits)
    o = type(e, "!1")
    check(o.commit == "！", "主键盘数字行：没有在打码时 Shift 加 1 出“\(o.commit)”")
    e = engine(.holographic)
    o = type(e, "K6 K7 K⏎")
    check(o.commit == "十", "小键盘 6 7 回车：上屏“\(o.commit)”")
    e = engine(.holographic)
    _ = type(e, "h b f j")
    let hints = e.pageItems.map { StrokeEngine.spell($0.hint) }
    check(hints.first == "" && hints.dropFirst().allSatisfy { !$0.isEmpty }, "全息码的提示：正好打完的不写，其余写还没打的码：\(hints.joined(separator: "、"))")

    // 提示的写法（规格第五节第 3 条）：六码在末笔前加省略号
    e = engine(.holographic)
    _ = type(e, "h")
    func hintOf(_ e: StrokeEngine, _ ch: String) -> String {          // 在各页里找这个候选
        for p in 0..<e.pageCount { if let it = e.items(onPage: p).first(where: { $0.text == ch }) { return it.hintText } }
        return "（不在候选里）"
    }
    check(hintOf(e, "上") == "一一" && hintOf(e, "是") == "乙一一一…丶",
          "全息码 H：“上”旁边写“\(hintOf(e, "上"))”，“是”旁边写“\(hintOf(e, "是"))”")
    e = engine(.holographic)
    _ = type(e, "y y")
    check(hintOf(e, "海") == "一丿一…丶", "全息码 Y Y：“海”旁边写“\(hintOf(e, "海"))”")
    e = engine(.simplified)
    _ = type(e, "g h")
    check(hintOf(e, "十") == "" && hintOf(e, "地") == "一乙丨乙" && hintOf(e, "画") == "乙一丨…丨",
          "简化码 G H：“十”正好打完，不写；“地”旁边写“\(hintOf(e, "地"))”，“画”旁边写“\(hintOf(e, "画"))”，都只有五画")

    // 每页 9 个（默认）的例子（规格第八节第 2 条）
    func nine(_ system: StrokeSystem, _ keys: String) -> StrokeEngine {
        let e = engine(system, pageSize: 9)
        _ = type(e, keys)
        return e
    }
    e = nine(.simplified, "g")
    check(list(texts(e)) == "一 不 在 有 来 地 大 到 要" && Array(texts(e, page: 1).prefix(3)) == ["⼀", "㇀", "㇐"],
          "每页 9 个，简化码 G：第一页 \(list(texts(e)))，第二页开头 \(list(Array(texts(e, page: 1).prefix(3))))")
    e = nine(.simplified, "g h")
    check(list(texts(e)) == "十 丁 丅 𬂛 𬺰 𠃎 地 要 去" && Array(texts(e, page: 1).prefix(2)) == ["⼗", "〸"],
          "每页 9 个，简化码 G H：第一页 \(list(texts(e)))，第二页开头 \(list(Array(texts(e, page: 1).prefix(2))))")
    e = nine(.holographic, "f j")
    check(list(texts(e)) == "十 𬂛 𬺰 地 去 过 都 起 把" && Array(texts(e, page: 1).prefix(2)) == ["⼗", "〸"],
          "每页 9 个，全息码 F J：第一页 \(list(texts(e)))，第二页开头 \(list(Array(texts(e, page: 1).prefix(2))))")
    e = nine(.holographic, "h")
    check(list(texts(e)) == "丨 亅 是 上 里 时 国 小 中" && Array(texts(e, page: 1).prefix(3)) == ["⼁", "⼅", "〡"],
          "每页 9 个，全息码 H：第一页 \(list(texts(e)))，第二页开头 \(list(Array(texts(e, page: 1).prefix(3))))")
    e = nine(.simplified, "t g n y")
    check(list(e.allCandidates.map { $0.text }) == "长 迄 𢖴 𨑞 𱝾 𲈤 ⻓" && list(texts(e)) == "长 迄 𢖴 𨑞 𱝾 𲈤 ⻓",
          "每页 9 个，简化码 T G N Y：候选 \(list(e.allCandidates.map { $0.text }))，都在第一页")

    StrokeTables.applyUse([:])
    print(failed ? "自检没有通过" : "自检全部通过")
    return failed ? 1 : 0
}

// MARK: 入口

let arguments = CommandLine.arguments
if let i = arguments.firstIndex(of: "--selftest") {
    exit(selftest(i + 1 < arguments.count ? arguments[i + 1] : nil))
}
if arguments.contains("--install") { exit(install()) }
if arguments.contains("--status") { exit(status()) }
if arguments.contains("--uninstall") { exit(uninstall()) }
if arguments.contains("--self-install") { exit(selfInstall(interactive: false)) }
// 从“下载”等文件夹双击打开：不当输入法运行，而是安装
if !runningFromInputMethodsFolder() { exit(selfInstall(interactive: true)) }

let connectionName = Bundle.main.infoDictionary?["InputMethodConnectionName"] as? String
    ?? "HaifengBihua_1_Connection"
guard let server = IMKServer(name: connectionName, bundleIdentifier: bundleID) else {
    NSLog("海峰笔画：无法建立输入法服务")
    exit(1)
}

let application = NSApplication.shared
application.setActivationPolicy(.accessory)
withExtendedLifetime(server) {
    application.run()
}
