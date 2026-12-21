// 候选窗：照海峰五笔的样式——圆角底板，每个候选前有小号序号，高亮的候选用强调色底色标出，末尾是翻页提示。
// 候选后面用浅色小字写提示：还没打的那一段码，写成笔形，相交的加“+”，太长的只写前 8 笔，后面加省略号；
// 用简化码而打开了“显示全息码”时，写这个字的全息码，相交的码元换一种颜色。候选的内容见 StrokeEngine.swift。
// 方向、字体、字号、深浅色取自设置。

import Cocoa

/// 绘制候选的视图（坐标自上而下）。
final class CandidateView: NSView {
    var items: [PanelItem] = []
    var highlight = 0
    var hasPrevious = false
    var hasNext = false
    var vertical = false
    var fontSize: CGFloat = 16
    var fontFamily = ""

    private let cellPadding = NSSize(width: 7, height: 3)
    private let spacing: CGFloat = 2
    private let inset = NSSize(width: 6, height: 5)
    private var cellRects: [NSRect] = []
    private var arrowRect = NSRect.zero

    override var isFlipped: Bool { true }

    private var wordFont: NSFont {
        if !fontFamily.isEmpty,
           let font = NSFontManager.shared.font(withFamily: fontFamily, traits: [], weight: 5, size: fontSize) {
            return font
        }
        return NSFont.systemFont(ofSize: fontSize)
    }
    private var indexFont: NSFont { NSFont.monospacedDigitSystemFont(ofSize: max(10, fontSize * 0.72), weight: .regular) }
    private var hintFont: NSFont { NSFont.systemFont(ofSize: max(10, fontSize * 0.72)) }

    private func shown(_ text: String) -> String { text }

    private func indexString(_ i: Int, selected: Bool) -> NSAttributedString {
        NSAttributedString(string: "\((i + 1) % 10) ", attributes: [
            .font: indexFont,
            .foregroundColor: selected ? NSColor.white.withAlphaComponent(0.85) : NSColor.secondaryLabelColor,
        ])
    }

    private func wordString(_ item: PanelItem, selected: Bool) -> NSAttributedString {
        let text = NSMutableAttributedString(string: shown(item.text), attributes: [
            .font: wordFont,
            .foregroundColor: selected ? NSColor.white : NSColor.labelColor,
        ])
        if !item.hint.isEmpty || item.last != nil {
            let plain = selected ? NSColor.white.withAlphaComponent(0.75) : NSColor.secondaryLabelColor
            let cross = selected ? NSColor.systemYellow : NSColor.systemOrange
            text.append(NSAttributedString(string: " ", attributes: [.font: hintFont]))
            for unit in item.hint {
                let color = item.colorCross && StrokeEngine.isCrossing(unit) ? cross : plain
                text.append(NSAttributedString(string: StrokeEngine.shape(unit), attributes: [
                    .font: hintFont, .foregroundColor: color,
                ]))
            }
            if item.more || item.last != nil {
                text.append(NSAttributedString(string: "…", attributes: [.font: hintFont, .foregroundColor: plain]))
            }
            if let last = item.last {
                text.append(NSAttributedString(string: StrokeEngine.shape(last), attributes: [.font: hintFont, .foregroundColor: plain]))
            }
        }
        return text
    }

    private var arrowString: NSAttributedString {
        let text = vertical ? (hasPrevious ? "▲" : "△") + " " + (hasNext ? "▼" : "▽")
                            : (hasPrevious ? "◀" : "◁") + " " + (hasNext ? "▶" : "▷")
        return NSAttributedString(string: text, attributes: [
            .font: NSFont.systemFont(ofSize: max(9, fontSize * 0.6)),
            .foregroundColor: NSColor.tertiaryLabelColor,
        ])
    }

    private var showsArrows: Bool { hasPrevious || hasNext }

    /// 计算各候选的位置，返回整体大小。
    func layoutCells() -> NSSize {
        cellRects = []
        let font = wordFont
        let lineHeight = ceil(font.ascender - font.descender + font.leading)
        var x = inset.width, y = inset.height
        var maxWidth: CGFloat = 0, maxHeight: CGFloat = 0
        for (i, item) in items.enumerated() {
            let word = wordString(item, selected: false)
            let w = ceil(indexString(i, selected: false).size().width + word.size().width)
            let h = max(lineHeight, ceil(word.size().height))
            let size = NSSize(width: w + cellPadding.width * 2, height: h + cellPadding.height * 2)
            if vertical {
                cellRects.append(NSRect(x: x, y: y, width: size.width, height: size.height))
                y += size.height + spacing
                maxWidth = max(maxWidth, size.width)
            } else {
                cellRects.append(NSRect(x: x, y: y, width: size.width, height: size.height))
                x += size.width + spacing
                maxHeight = max(maxHeight, size.height)
            }
        }
        if vertical {
            // 竖排时各行等宽，便于高亮条对齐
            cellRects = cellRects.map { NSRect(x: $0.minX, y: $0.minY, width: maxWidth, height: $0.height) }
            var height = y - spacing
            if showsArrows {
                let a = arrowString.size()
                arrowRect = NSRect(x: inset.width + maxWidth - ceil(a.width) - cellPadding.width, y: height + 2,
                                   width: ceil(a.width), height: ceil(a.height))
                height = arrowRect.maxY
            }
            return NSSize(width: maxWidth + inset.width * 2, height: height + inset.height)
        } else {
            // 横排时各格等高
            cellRects = cellRects.map { NSRect(x: $0.minX, y: $0.minY, width: $0.width, height: maxHeight) }
            var width = x - spacing
            if showsArrows {
                let a = arrowString.size()
                arrowRect = NSRect(x: width + 8, y: inset.height + (maxHeight - ceil(a.height)) / 2,
                                   width: ceil(a.width), height: ceil(a.height))
                width = arrowRect.maxX + 2
            }
            return NSSize(width: width + inset.width, height: maxHeight + inset.height * 2)
        }
    }

    override func draw(_ dirtyRect: NSRect) {
        let font = wordFont
        for (i, rect) in cellRects.enumerated() where i < items.count {
            let selected = i == highlight
            if selected {
                NSColor.controlAccentColor.setFill()
                NSBezierPath(roundedRect: rect, xRadius: 5, yRadius: 5).fill()
            }
            let index = indexString(i, selected: selected)
            let word = wordString(items[i], selected: selected)
            let lineHeight = rect.height - cellPadding.height * 2
            let wordY = rect.minY + cellPadding.height + (lineHeight - word.size().height) / 2
            let indexY = wordY + (font.ascender - indexFont.ascender)
            index.draw(at: NSPoint(x: rect.minX + cellPadding.width, y: indexY))
            word.draw(at: NSPoint(x: rect.minX + cellPadding.width + index.size().width, y: wordY))
        }
        if showsArrows {
            arrowString.draw(at: arrowRect.origin)
        }
    }
}

final class CandidatePanel {
    private let panel: NSPanel
    private let background = NSVisualEffectView()
    private let view = CandidateView()
    private let messageLabel = NSTextField(labelWithString: "")
    private var token = 0

    init() {
        panel = NSPanel(contentRect: NSRect(x: 0, y: 0, width: 120, height: 32),
                        styleMask: [.borderless, .nonactivatingPanel],
                        backing: .buffered, defer: true)
        panel.level = .popUpMenu
        panel.isOpaque = false
        panel.backgroundColor = .clear
        panel.hasShadow = true
        panel.ignoresMouseEvents = true
        panel.hidesOnDeactivate = false
        panel.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary, .ignoresCycle]

        background.material = .popover
        background.blendingMode = .behindWindow
        background.state = .active
        background.wantsLayer = true
        background.layer?.cornerRadius = 9
        background.layer?.masksToBounds = true
        background.layer?.borderWidth = 0.5
        background.layer?.borderColor = NSColor.separatorColor.cgColor
        background.addSubview(view)

        messageLabel.isBordered = false
        messageLabel.drawsBackground = false
        background.addSubview(messageLabel)
        panel.contentView = background
    }

    private func applyTheme() {
        switch Settings.shared.theme {
        case .system: panel.appearance = nil
        case .light: panel.appearance = NSAppearance(named: .aqua)
        case .dark: panel.appearance = NSAppearance(named: .darkAqua)
        }
        background.layer?.borderColor = NSColor.separatorColor.cgColor
    }

    /// 显示本页候选。highlight 为本页内高亮的序号。
    func show(items: [PanelItem], highlight: Int, hasPrevious: Bool, hasNext: Bool, at caret: NSRect) {
        guard !items.isEmpty else {
            hide()
            return
        }
        token += 1
        applyTheme()
        let settings = Settings.shared
        view.items = items
        view.highlight = highlight
        view.hasPrevious = hasPrevious
        view.hasNext = hasNext
        view.vertical = settings.orientation == .vertical
        view.fontSize = CGFloat(settings.fontSize)
        view.fontFamily = settings.fontName
        let size = view.layoutCells()
        view.frame = NSRect(origin: .zero, size: size)
        view.isHidden = false
        messageLabel.isHidden = true
        view.needsDisplay = true
        place(size: size, at: caret)
    }

    /// 短暂提示（如中英切换），一秒后自动消失。
    func flash(_ message: String, at caret: NSRect) {
        token += 1
        applyTheme()
        let current = token
        messageLabel.attributedStringValue = NSAttributedString(string: message, attributes: [
            .font: NSFont.systemFont(ofSize: CGFloat(Settings.shared.fontSize)),
            .foregroundColor: NSColor.labelColor,
        ])
        messageLabel.sizeToFit()
        let size = NSSize(width: ceil(messageLabel.frame.width) + 20, height: ceil(messageLabel.frame.height) + 10)
        messageLabel.setFrameOrigin(NSPoint(x: 10, y: 5))
        messageLabel.isHidden = false
        view.isHidden = true
        place(size: size, at: caret)
        DispatchQueue.main.asyncAfter(deadline: .now() + 1.0) { [weak self] in
            guard let self = self, self.token == current else { return }
            self.panel.orderOut(nil)
        }
    }

    func hide() {
        token += 1
        panel.orderOut(nil)
    }

    private func place(size: NSSize, at caret: NSRect) {
        // 有的程序报不出光标位置，退而用鼠标位置。
        var anchor = caret
        if anchor == .zero {
            let mouse = NSEvent.mouseLocation
            anchor = NSRect(x: mouse.x, y: mouse.y, width: 0, height: 0)
        }
        var origin = NSPoint(x: anchor.minX, y: anchor.minY - size.height - 4)
        let screen = NSScreen.screens.first { $0.frame.contains(anchor.origin) } ?? NSScreen.main
        if let frame = screen?.visibleFrame {
            if origin.y < frame.minY { origin.y = anchor.maxY + 4 }
            if origin.x + size.width > frame.maxX { origin.x = frame.maxX - size.width }
            if origin.x < frame.minX { origin.x = frame.minX }
        }
        panel.setFrame(NSRect(origin: origin, size: size), display: true)
        panel.orderFrontRegardless()
    }
}
