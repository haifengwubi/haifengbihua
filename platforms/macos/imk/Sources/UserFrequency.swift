// 调频：记下每个字上屏过几次，不分是用哪个码、哪张表打出来的。排候选时只在各自的一段里起作用：
// 用过的字排到这一段的前面，但越不出这一段，用过的部首仍旧不进第一页（见 StrokeTable.swift）。
// 默认打开，设置里可以关，可以清空。记录存放在 ~/Library/Application Support/HaifengBihua/userfreq.json。

import Foundation

/// 用户数据目录 ~/Library/Application Support/HaifengBihua。
enum UserData {
    static var directory: URL {
        let base = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
            ?? URL(fileURLWithPath: NSHomeDirectory()).appendingPathComponent("Library/Application Support")
        return base.appendingPathComponent("HaifengBihua", isDirectory: true)
    }
}

final class UserFrequency {
    static let shared = UserFrequency(directory: UserData.directory)

    private(set) var counts: [UInt32: Int] = [:]
    private let fileURL: URL?
    private var pendingSave: DispatchWorkItem?

    /// directory 为 nil 时只记在内存里（自检用）。
    init(directory: URL?) {
        fileURL = directory?.appendingPathComponent("userfreq.json")
        if let url = fileURL, let data = try? Data(contentsOf: url),
           let saved = try? JSONSerialization.jsonObject(with: data) as? [String: Int] {
            for (text, n) in saved {
                if let scalar = text.unicodeScalars.first, text.unicodeScalars.count == 1, n > 0 { counts[scalar.value] = n }
            }
        }
    }

    /// 把记录交给码表；码表首次读入时也从这里取。
    func activate() {
        StrokeTables.applyUse(counts)
    }

    func bump(_ text: String) {
        guard let scalar = text.unicodeScalars.first, text.unicodeScalars.count == 1 else { return }
        counts[scalar.value, default: 0] += 1
        StrokeTables.bumpUse(scalar.value)
        scheduleSave()
    }

    func reset() {
        pendingSave?.cancel()
        counts = [:]
        StrokeTables.applyUse([:])
        if let url = fileURL { try? FileManager.default.removeItem(at: url) }
    }

    private func scheduleSave() {
        guard fileURL != nil else { return }
        pendingSave?.cancel()
        let work = DispatchWorkItem { [weak self] in self?.save() }
        pendingSave = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 2, execute: work)
    }

    private func save() {
        guard let url = fileURL else { return }
        var out: [String: Int] = [:]
        for (scalar, n) in counts {
            if let s = Unicode.Scalar(scalar) { out[String(Character(s))] = n }
        }
        guard let data = try? JSONSerialization.data(withJSONObject: out, options: [.sortedKeys]) else { return }
        try? FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try? data.write(to: url, options: .atomic)
    }
}
