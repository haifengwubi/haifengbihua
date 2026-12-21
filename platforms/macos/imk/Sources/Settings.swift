// 设置：存在本输入法自己的偏好设置里，改动立即生效。

import Foundation

enum CandidateOrientation: String {
    case horizontal
    case vertical
}

enum SwitchKey: String {
    case shift
    case control
    case none
}

enum CandidateTheme: String {
    case system
    case light
    case dark
}

/// 键位：字母（G H T Y N 打横竖撇点折，F J R U B 打相交的），或主键盘数字行（1 至 5、6 至 0）。
enum KeyLayout: String {
    case letters
    case digits
}

final class Settings {
    static let shared = Settings()

    static let fontSizes = [12, 13, 14, 15, 16, 18, 20, 22, 24, 28]
    static let pageSizes = [3, 4, 5, 6, 7, 8, 9]

    private enum Key {
        static let system = "codeSystem"
        static let layout = "keyLayout"
        static let adjustFrequency = "adjustFrequency"
        static let showHolographic = "showHolographic"
        static let noCandidateBeep = "noCandidateBeep"
        static let orientation = "candidateOrientation"
        static let fontSize = "candidateFontSize"
        static let fontName = "candidateFontName"
        static let pageSize = "candidatePageSize"
        static let theme = "candidateTheme"
        static let switchKey = "switchKey"
        static let switchCommitsCode = "switchCommitsCode"
        static let halfWidthPunctuation = "halfWidthPunctuation"
    }

    private let defaults = UserDefaults.standard

    private init() {
        defaults.register(defaults: [
            Key.system: StrokeSystem.simplified.rawValue,
            Key.layout: KeyLayout.letters.rawValue,
            Key.adjustFrequency: true,
            Key.showHolographic: true,
            Key.noCandidateBeep: false,
            Key.orientation: CandidateOrientation.horizontal.rawValue,
            Key.fontSize: 16,
            Key.fontName: "",
            Key.pageSize: 5,
            Key.theme: CandidateTheme.system.rawValue,
            Key.switchKey: SwitchKey.shift.rawValue,
            Key.switchCommitsCode: true,
            Key.halfWidthPunctuation: false,
        ])
    }

    /// 码：简化码（默认）或全息码，从下一个字起生效。
    var system: StrokeSystem {
        get { StrokeSystem(rawValue: defaults.string(forKey: Key.system) ?? "") ?? .simplified }
        set { defaults.set(newValue.rawValue, forKey: Key.system) }
    }

    var layout: KeyLayout {
        get { KeyLayout(rawValue: defaults.string(forKey: Key.layout) ?? "") ?? .letters }
        set { defaults.set(newValue.rawValue, forKey: Key.layout) }
    }

    var adjustFrequency: Bool {
        get { defaults.bool(forKey: Key.adjustFrequency) }
        set { defaults.set(newValue, forKey: Key.adjustFrequency) }
    }

    /// 用简化码时，在候选旁边写出这个字的全息码。
    var showHolographic: Bool {
        get { defaults.bool(forKey: Key.showHolographic) }
        set { defaults.set(newValue, forKey: Key.showHolographic) }
    }

    var noCandidateBeep: Bool {
        get { defaults.bool(forKey: Key.noCandidateBeep) }
        set { defaults.set(newValue, forKey: Key.noCandidateBeep) }
    }

    var orientation: CandidateOrientation {
        get { CandidateOrientation(rawValue: defaults.string(forKey: Key.orientation) ?? "") ?? .horizontal }
        set { defaults.set(newValue.rawValue, forKey: Key.orientation) }
    }

    var fontSize: Int {
        get { Settings.fontSizes.contains(defaults.integer(forKey: Key.fontSize)) ? defaults.integer(forKey: Key.fontSize) : 16 }
        set { defaults.set(newValue, forKey: Key.fontSize) }
    }

    /// 候选字体的字族名，空串表示系统字体。
    var fontName: String {
        get { defaults.string(forKey: Key.fontName) ?? "" }
        set { defaults.set(newValue, forKey: Key.fontName) }
    }

    var pageSize: Int {
        get { Settings.pageSizes.contains(defaults.integer(forKey: Key.pageSize)) ? defaults.integer(forKey: Key.pageSize) : 5 }
        set { defaults.set(newValue, forKey: Key.pageSize) }
    }

    var theme: CandidateTheme {
        get { CandidateTheme(rawValue: defaults.string(forKey: Key.theme) ?? "") ?? .system }
        set { defaults.set(newValue.rawValue, forKey: Key.theme) }
    }

    var switchKey: SwitchKey {
        get { SwitchKey(rawValue: defaults.string(forKey: Key.switchKey) ?? "") ?? .shift }
        set { defaults.set(newValue.rawValue, forKey: Key.switchKey) }
    }

    /// 切换中英文时，已打的码作为英文字母上屏（否则清除）。
    var switchCommitsCode: Bool {
        get { defaults.bool(forKey: Key.switchCommitsCode) }
        set { defaults.set(newValue, forKey: Key.switchCommitsCode) }
    }

    var halfWidthPunctuation: Bool {
        get { defaults.bool(forKey: Key.halfWidthPunctuation) }
        set { defaults.set(newValue, forKey: Key.halfWidthPunctuation) }
    }

    /// 打字时用到的那几项。
    var engineConfig: EngineConfig {
        EngineConfig(system: system, layout: layout, pageSize: pageSize, vertical: orientation == .vertical,
                     adjustFrequency: adjustFrequency, showHolographic: showHolographic, beep: noCandidateBeep,
                     halfWidthPunctuation: halfWidthPunctuation, switchCommitsCode: switchCommitsCode)
    }
}

/// 系统里管理输入法的地方：macOS 13 起是“系统设置”，以前叫“系统偏好设置”，页面也不同。
var inputSourcesSettingsPath: String {
    if #available(macOS 13, *) { return "系统设置 → 键盘 → 文字输入 → 编辑" }
    return "系统偏好设置 → 键盘 → 输入法"
}
