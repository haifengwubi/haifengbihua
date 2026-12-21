// 输入控制：每个输入窗口（客户端）一个实例。把系统送来的按键换成 EngineKey，交给 StrokeEngine，
// 再把结果写进预编辑区和候选窗。打字的规则见 StrokeEngine.swift。
//   带 Command、Control、Option 的组合键交给程序；打码中先清掉已经打的码，不上屏。
//   单按 Shift 切换中英文（可改为单按 Control 或不用）；切换时已打的码按设置作为字母上屏或清掉。
//   切换输入法、点到别处时，清掉已经打的码，不上屏。

import Carbon
import Cocoa
import InputMethodKit

@objc(HBInputController)
final class HBInputController: IMKInputController {
    private static let panel = CandidatePanel()
    private static let homepage = URL(string: "https://okuc.net/haifengbihua/")!

    // 主键盘数字行的键码：1–9、0
    private static let digitRow: [UInt16: Int] = [18: 1, 19: 2, 20: 3, 21: 4, 23: 5, 22: 6, 26: 7, 28: 8, 25: 9, 29: 0]
    // 小键盘数字的键码
    private static let keypadDigits: [UInt16: Int] = [82: 0, 83: 1, 84: 2, 85: 3, 86: 4, 87: 5, 88: 6, 89: 7, 91: 8, 92: 9]

    private let engine = StrokeEngine(frequency: UserFrequency.shared)
    private var english = false
    private var heldModifier: NSEvent.ModifierFlags?
    private var modifierUsed = false
    private var marked = false

    private var settings: Settings { Settings.shared }

    // MARK: 输入模式与生命周期

    override func activateServer(_ sender: Any!) {
        super.activateServer(sender)
        engine.beepSound = { NSSound.beep() }
        engine.config = settings.engineConfig
        UserFrequency.shared.activate()
        _ = StrokeTables.table(settings.system)
        if settings.system == .simplified && settings.showHolographic { _ = StrokeTables.table(.holographic) }
    }

    override func deactivateServer(_ sender: Any!) {
        if let client = sender as? IMKTextInput { abandon(client) }
        Self.panel.hide()
        super.deactivateServer(sender)
    }

    override func commitComposition(_ sender: Any!) {
        if let client = sender as? IMKTextInput { abandon(client) }
    }

    override func menu() -> NSMenu! {
        let menu = NSMenu()
        menu.addItem(NSMenuItem(title: "海峰笔画设置…", action: #selector(openSettings(_:)), keyEquivalent: ""))
        menu.addItem(NSMenuItem(title: "打开主页", action: #selector(openHomepage(_:)), keyEquivalent: ""))
        menu.addItem(NSMenuItem.separator())
        let appVersion = Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? ""
        let title = NSMenuItem(title: "海峰笔画 \(appVersion)", action: nil, keyEquivalent: "")
        title.isEnabled = false
        menu.addItem(title)
        return menu
    }

    override func showPreferences(_ sender: Any!) {
        SettingsWindowController.shared.show()
    }

    @objc func openSettings(_ sender: Any?) {
        SettingsWindowController.shared.show()
    }

    @objc func openHomepage(_ sender: Any?) {
        NSWorkspace.shared.open(Self.homepage)
    }

    // MARK: 按键

    override func recognizedEvents(_ sender: Any!) -> Int {
        Int(NSEvent.EventTypeMask([.keyDown, .flagsChanged]).rawValue)
    }

    override func handle(_ event: NSEvent!, client sender: Any!) -> Bool {
        guard let event = event, let client = sender as? IMKTextInput else { return false }
        if event.type == .flagsChanged {
            handleModifiers(event, client)
            return false
        }
        guard event.type == .keyDown else { return false }
        if heldModifier != nil { modifierUsed = true }

        // 带 Command、Control、Option 的组合键交给程序；打码中先清掉已经打的码
        if !event.modifierFlags.intersection([.command, .control, .option]).isEmpty {
            if engine.composing { abandon(client) }
            return false
        }
        if english { return false }

        engine.config = settings.engineConfig
        let outcome = engine.handle(key(for: event))
        if !outcome.commit.isEmpty {
            client.insertText(outcome.commit, replacementRange: NSRange(location: NSNotFound, length: NSNotFound))
            marked = false
        }
        show(client)
        return outcome.handled
    }

    /// 系统的按键换成 EngineKey。
    private func key(for event: NSEvent) -> EngineKey {
        let code = event.keyCode
        switch code {
        case 49: return .space
        case 36: return .returnKey
        case 76: return .keypadEnter
        case 53: return .escape
        case 51: return .backspace
        case 123: return .left
        case 124: return .right
        case 126: return .up
        case 125: return .down
        case 116: return .pageUp
        case 121: return .pageDown
        case 69: return .keypadPlus
        case 78: return .keypadMinus
        default: break
        }
        if let d = Self.keypadDigits[code] { return .keypadDigit(d) }
        let shift = event.modifierFlags.contains(.shift)
        guard let characters = event.characters, characters.unicodeScalars.count == 1,
              let scalar = characters.unicodeScalars.first, scalar.isASCII
        else { return .other }
        let ch = Character(scalar)
        if let d = Self.digitRow[code] {
            if !shift && ch.isNumber { return .digit(d) }
            if shift { return .shiftDigit(d, ch) }
        }
        if ("a"..."z").contains(ch) { return .letter(ch) }
        if ("A"..."Z").contains(ch) { return .upper(ch) }
        if !shift && ch == "-" { return .minus }
        if !shift && ch == "=" { return .equal }
        if scalar.value >= 0x21 && scalar.value <= 0x7E { return .symbol(ch) }
        return .other
    }

    /// 单按 Shift 或 Control（按设置）切换中英文：按下与松开之间没有按别的键才算。
    private func handleModifiers(_ event: NSEvent, _ client: IMKTextInput) {
        let flags = event.modifierFlags.intersection([.shift, .control, .option, .command])
        if flags == .shift || flags == .control {
            if heldModifier == nil {
                heldModifier = flags
                modifierUsed = false
            } else if heldModifier != flags {
                modifierUsed = true
            }
        } else if flags.isEmpty {
            if let held = heldModifier, !modifierUsed {
                let key = settings.switchKey
                if (held == .shift && key == .shift) || (held == .control && key == .control) {
                    toggleEnglish(client)
                }
            }
            heldModifier = nil
        } else {
            modifierUsed = true // 与其他修饰键同按，不算单按
        }
    }

    private func toggleEnglish(_ client: IMKTextInput) {
        let letters = engine.endComposition(keepLetters: settings.switchCommitsCode)
        if !letters.isEmpty {
            client.insertText(letters, replacementRange: NSRange(location: NSNotFound, length: NSNotFound))
            marked = false
        }
        show(client)
        english.toggle()
        Self.panel.flash(english ? "英文" : "中文", at: caretRect(client))
    }

    // MARK: 显示

    private func show(_ client: IMKTextInput) {
        if engine.composing {
            let text = engine.preedit
            client.setMarkedText(NSAttributedString(string: text, attributes: [.underlineStyle: NSUnderlineStyle.single.rawValue]),
                                 selectionRange: NSRange(location: text.utf16.count, length: 0),
                                 replacementRange: NSRange(location: NSNotFound, length: NSNotFound))
            marked = true
            Self.panel.show(items: engine.pageItems, highlight: engine.highlight,
                            hasPrevious: engine.hasPrevious, hasNext: engine.hasNext, at: caretRect(client))
        } else {
            if marked {
                client.setMarkedText("", selectionRange: NSRange(location: 0, length: 0),
                                     replacementRange: NSRange(location: NSNotFound, length: NSNotFound))
                marked = false
            }
            Self.panel.hide()
        }
    }

    private func abandon(_ client: IMKTextInput) {
        engine.abandon()
        show(client)
    }

    private func caretRect(_ client: IMKTextInput) -> NSRect {
        var rect = NSRect.zero
        _ = client.attributes(forCharacterIndex: 0, lineHeightRectangle: &rect)
        return rect
    }
}
