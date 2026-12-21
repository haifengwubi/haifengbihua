// 设置窗口：从菜单栏输入法菜单的“海峰笔画设置…”打开。外观、笔画、输入三页。
// 每项改动立即写入设置，正在使用的输入法马上按新设置工作（码从下一个字起生效）。

import Cocoa

final class SettingsWindowController: NSWindowController {
    static let shared = SettingsWindowController()

    // 外观
    private let orientation = NSPopUpButton(frame: .zero, pullsDown: false)
    private let fontFamily = NSPopUpButton(frame: .zero, pullsDown: false)
    private let fontSize = NSPopUpButton(frame: .zero, pullsDown: false)
    private let pageSize = NSPopUpButton(frame: .zero, pullsDown: false)
    private let theme = NSPopUpButton(frame: .zero, pullsDown: false)
    // 笔画
    private let system = NSPopUpButton(frame: .zero, pullsDown: false)
    private let layout = NSPopUpButton(frame: .zero, pullsDown: false)
    private let showHolographic = NSButton(checkboxWithTitle: "用简化码时显示全息码", target: nil, action: nil)
    private let noCandidateBeep = NSButton(checkboxWithTitle: "没有候选时提示音", target: nil, action: nil)
    private let adjustFrequency = NSButton(checkboxWithTitle: "调频：用过的字往前排", target: nil, action: nil)
    private let clearFrequency = NSButton(title: "清空调频记录", target: nil, action: nil)
    // 输入
    private let switchKey = NSPopUpButton(frame: .zero, pullsDown: false)
    private let switchCode = NSPopUpButton(frame: .zero, pullsDown: false)
    private let halfWidthPunctuation = NSButton(checkboxWithTitle: "使用半角标点符号", target: nil, action: nil)

    private var families: [String] = []

    private init() {
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 520, height: 420),
                              styleMask: [.titled, .closable], backing: .buffered, defer: false)
        window.title = "海峰笔画设置"
        window.isReleasedWhenClosed = false
        super.init(window: window)
        buildContent()
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not supported")
    }

    func show() {
        load()
        NSApp.activate(ignoringOtherApps: true)
        window?.center()
        window?.makeKeyAndOrderFront(nil)
    }

    // MARK: 界面

    private func label(_ text: String) -> NSTextField {
        NSTextField(labelWithString: text)
    }

    private func note(_ text: String) -> NSTextField {
        let field = NSTextField(wrappingLabelWithString: text)
        field.textColor = .secondaryLabelColor
        field.font = NSFont.systemFont(ofSize: NSFont.smallSystemFontSize)
        field.preferredMaxLayoutWidth = 420
        return field
    }

    private func indented(_ view: NSView) -> NSView {
        let box = NSStackView(views: [view])
        box.edgeInsets = NSEdgeInsets(top: 0, left: 20, bottom: 0, right: 0)
        return box
    }

    private func grid(_ rows: [[NSView]]) -> NSGridView {
        let grid = NSGridView(views: rows)
        grid.rowSpacing = 10
        grid.columnSpacing = 8
        grid.column(at: 0).xPlacement = .trailing
        return grid
    }

    private func page(_ views: [NSView]) -> NSView {
        let stack = NSStackView(views: views)
        stack.orientation = .vertical
        stack.alignment = .leading
        stack.spacing = 12
        stack.translatesAutoresizingMaskIntoConstraints = false
        let container = NSView()
        container.addSubview(stack)
        NSLayoutConstraint.activate([
            stack.leadingAnchor.constraint(equalTo: container.leadingAnchor, constant: 24),
            stack.trailingAnchor.constraint(lessThanOrEqualTo: container.trailingAnchor, constant: -24),
            stack.topAnchor.constraint(equalTo: container.topAnchor, constant: 20),
            stack.bottomAnchor.constraint(lessThanOrEqualTo: container.bottomAnchor, constant: -16),
        ])
        return container
    }

    private func buildContent() {
        orientation.addItems(withTitles: ["水平", "垂直"])
        families = NSFontManager.shared.availableFontFamilies.sorted {
            $0.localizedStandardCompare($1) == .orderedAscending
        }
        fontFamily.addItem(withTitle: "系统字体")
        for family in families {
            fontFamily.addItem(withTitle: NSFontManager.shared.localizedName(forFamily: family, face: nil))
        }
        fontSize.addItems(withTitles: Settings.fontSizes.map(String.init))
        pageSize.addItems(withTitles: Settings.pageSizes.map(String.init))
        theme.addItems(withTitles: ["跟随系统", "浅色", "深色"])
        system.addItems(withTitles: ["简化码（横竖撇点折五类）", "全息码（另分相交的五类）"])
        layout.addItems(withTitles: ["字母", "主键盘数字行"])
        switchKey.addItems(withTitles: ["单按 Shift", "单按 Control", "不用"])
        switchCode.addItems(withTitles: ["作为英文字母上屏", "清除"])

        let controls: [NSControl] = [orientation, fontFamily, fontSize, pageSize, theme, system, layout, showHolographic,
                                     noCandidateBeep, adjustFrequency, switchKey, switchCode, halfWidthPunctuation]
        for control in controls {
            control.target = self
            control.action = #selector(changed(_:))
        }
        clearFrequency.target = self
        clearFrequency.action = #selector(clearFrequencyRecords(_:))
        clearFrequency.bezelStyle = .rounded

        let appearancePage = page([
            grid([
                [label("排列方向："), orientation],
                [label("字体："), fontFamily],
                [label("字号："), fontSize],
                [label("每页候选个数："), pageSize],
                [label("深浅色："), theme],
            ]),
            note("所选字体里没有的字，系统会自动换用别的字体显示。生僻字显示成方框时，可以装一种收字多的字体（例如收有扩展区汉字的宋体、明体），再在这里选用。"),
        ])

        let appVersion = Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? ""
        let strokePage = page([
            grid([
                [label("码："), system],
                [label("键位："), layout],
            ]),
            indented(note("字母：G H T Y N 打横、竖、撇、点、折，F J R U B 打相交的横、竖、撇、点、折，数字键选字。"
                          + "主键盘数字行：1 至 5 打横竖撇点折，6 至 0 打相交的，Shift 加数字选字。"
                          + "小键盘的数字也打笔画。用简化码时，相交的键并到不相交的五类。")),
            showHolographic,
            indented(note("在候选旁边写出这个字的全息码，相交的笔画换一种颜色。")),
            noCandidateBeep,
            adjustFrequency,
            indented(clearFrequency),
            note("海峰笔画 \(appVersion)　码表与程序以 BSD 三条款许可发布"),
        ])

        let inputPage = page([
            grid([
                [label("中英文切换键："), switchKey],
                [label("切换时已打的码："), switchCode],
            ]),
            halfWidthPunctuation,
            note("要用 Caps Lock 切换中英文，可在“\(inputSourcesSettingsPath)”里打开。"),
        ])

        let tabs = NSTabView()
        for (title, view) in [("外观", appearancePage), ("笔画", strokePage), ("输入", inputPage)] {
            let item = NSTabViewItem(identifier: title)
            item.label = title
            item.view = view
            tabs.addTabViewItem(item)
        }
        tabs.translatesAutoresizingMaskIntoConstraints = false
        guard let content = window?.contentView else { return }
        content.addSubview(tabs)
        NSLayoutConstraint.activate([
            tabs.leadingAnchor.constraint(equalTo: content.leadingAnchor, constant: 16),
            tabs.trailingAnchor.constraint(equalTo: content.trailingAnchor, constant: -16),
            tabs.topAnchor.constraint(equalTo: content.topAnchor, constant: 12),
            tabs.bottomAnchor.constraint(equalTo: content.bottomAnchor, constant: -16),
        ])
    }

    // MARK: 读写设置

    private func load() {
        let s = Settings.shared
        orientation.selectItem(at: s.orientation == .vertical ? 1 : 0)
        if let i = families.firstIndex(of: s.fontName) { fontFamily.selectItem(at: i + 1) } else { fontFamily.selectItem(at: 0) }
        fontSize.selectItem(at: Settings.fontSizes.firstIndex(of: s.fontSize) ?? 0)
        pageSize.selectItem(at: Settings.pageSizes.firstIndex(of: s.pageSize) ?? 0)
        theme.selectItem(at: [CandidateTheme.system, .light, .dark].firstIndex(of: s.theme) ?? 0)
        system.selectItem(at: s.system == .holographic ? 1 : 0)
        layout.selectItem(at: s.layout == .digits ? 1 : 0)
        showHolographic.state = s.showHolographic ? .on : .off
        noCandidateBeep.state = s.noCandidateBeep ? .on : .off
        adjustFrequency.state = s.adjustFrequency ? .on : .off
        switchKey.selectItem(at: [SwitchKey.shift, .control, .none].firstIndex(of: s.switchKey) ?? 0)
        switchCode.selectItem(at: s.switchCommitsCode ? 0 : 1)
        halfWidthPunctuation.state = s.halfWidthPunctuation ? .on : .off
    }

    @objc private func changed(_ sender: Any?) {
        let s = Settings.shared
        guard let control = sender as? NSControl else { return }
        switch control {
        case orientation: s.orientation = orientation.indexOfSelectedItem == 1 ? .vertical : .horizontal
        case fontFamily:
            let i = fontFamily.indexOfSelectedItem
            s.fontName = i > 0 && i - 1 < families.count ? families[i - 1] : ""
        case fontSize: s.fontSize = Settings.fontSizes[max(0, fontSize.indexOfSelectedItem)]
        case pageSize: s.pageSize = Settings.pageSizes[max(0, pageSize.indexOfSelectedItem)]
        case theme: s.theme = [CandidateTheme.system, .light, .dark][max(0, theme.indexOfSelectedItem)]
        case system:
            s.system = system.indexOfSelectedItem == 1 ? .holographic : .simplified
            _ = StrokeTables.table(s.system)
        case layout: s.layout = layout.indexOfSelectedItem == 1 ? .digits : .letters
        case showHolographic: s.showHolographic = showHolographic.state == .on
        case noCandidateBeep: s.noCandidateBeep = noCandidateBeep.state == .on
        case adjustFrequency: s.adjustFrequency = adjustFrequency.state == .on
        case switchKey: s.switchKey = [SwitchKey.shift, .control, .none][max(0, switchKey.indexOfSelectedItem)]
        case switchCode: s.switchCommitsCode = switchCode.indexOfSelectedItem == 0
        case halfWidthPunctuation: s.halfWidthPunctuation = halfWidthPunctuation.state == .on
        default: break
        }
        if s.system == .simplified && s.showHolographic { _ = StrokeTables.table(.holographic) }
    }

    @objc private func clearFrequencyRecords(_ sender: Any?) {
        let alert = NSAlert()
        alert.messageText = "清空调频记录？"
        alert.informativeText = "清空后，候选恢复码表原来的先后。"
        alert.addButton(withTitle: "清空")
        alert.addButton(withTitle: "取消")
        if let window = window {
            alert.beginSheetModal(for: window) { response in
                if response == .alertFirstButtonReturn { UserFrequency.shared.reset() }
            }
        }
    }
}
