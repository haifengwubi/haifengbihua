// 码表与查码。码表是程序包里的 stroke-haifeng5.tsv（简化码）、stroke-haifeng10.tsv（全息码），
// 由 tools/lookup_ref.py 从全表生成：开头几行以 # 起首，以下每行“码<Tab>字<Tab>名次<Tab>种类<Tab>类别”。
// 码用数字 1 至 0；名次越小越靠前；种类 0 全码，1 六码，2 容错码的全码，3 容错码的六码；
// 类别 1 是部首、笔画和符号，正好打完时也不进第一页。
//
// 查码照 tools/lookup_ref.py 的 Table.candidates 写，四步：
//   1. 取出码以输入开头的所有行；
//   2. 按字归并：有码与输入正好相等的行就取这一行（正好打完），否则取名次最靠前的一行，
//      名次相同的取码短的，码一样长的取字典序在前的；
//   3. 分三段：甲 正好打完的汉字，乙 正好打完的部首、笔画和符号，丙 还没打完的字；
//      各段之内用过次数多的在前（打开调频时），然后按名次，最后按码位；
//   4. 先排甲，第一页不满的用丙补满，然后排乙，再排丙余下的。
// 检验用例 tests/lookup_cases.tsv 逐条核对（--selftest）。

import Foundation

/// 一个候选：字的序号、取用的那一行、是否正好打完。
struct StrokeCandidate {
    let char: Int32
    let row: Int32
    let exact: Bool
}

enum StrokeSystem: String {
    case simplified = "5"
    case holographic = "10"

    var resourceName: String { "stroke-haifeng\(rawValue)" }
}

final class StrokeTable {
    let system: StrokeSystem
    private(set) var lineCount = 0

    // 各行，按（码，名次，码位）排好
    private var codeBytes: [UInt8] = []
    private var rowStart: [Int32] = []
    private var rowLen: [UInt8] = []
    private var rowChar: [Int32] = []
    private var rowRank: [Int32] = []
    private var rowKind: [UInt8] = []
    // 各字
    private(set) var scalars: [UInt32] = []
    private var late: [Bool] = []
    private var indexOf: [UInt32: Int32] = [:]
    private var mainRow: [Int32] = []
    // 调频：各字用过的次数
    private var useCount: [Int32] = []
    private var usedChars: [Int32] = []
    // 查码时的暂存
    private var bestGen: [Int32] = []
    private var bestExact: [Bool] = []
    private var bestRank: [Int32] = []
    private var bestLen: [UInt8] = []
    private var bestRow: [Int32] = []
    private var generation: Int32 = 0

    var charCount: Int { scalars.count }
    var rowCount: Int { rowStart.count }
    var lateCount: Int { late.filter { $0 }.count }

    init(system: StrokeSystem, url: URL?) {
        self.system = system
        guard let url = url, let data = try? Data(contentsOf: url) else {
            NSLog("海峰笔画：读不到码表 \(system.resourceName).tsv")
            return
        }
        parse([UInt8](data))
    }

    convenience init(system: StrokeSystem) {
        self.init(system: system, url: Bundle.main.url(forResource: system.resourceName, withExtension: "tsv"))
    }

    // MARK: 读入

    private func parse(_ bytes: [UInt8]) {
        var starts: [Int32] = [], lens: [UInt8] = [], chars: [Int32] = [], ranks: [Int32] = [], kinds: [UInt8] = []
        var code: [UInt8] = []
        starts.reserveCapacity(230_000)
        code.reserveCapacity(3_000_000)
        let n = bytes.count
        var i = 0
        while i < n {
            if bytes[i] == UInt8(ascii: "#") {
                while i < n && bytes[i] != 10 { i += 1 }
                i += 1
                continue
            }
            if bytes[i] == 10 { i += 1; continue }
            // 码
            let codeFrom = i
            while i < n && bytes[i] != 9 { i += 1 }
            let codeLen = i - codeFrom
            i += 1
            // 字（UTF-8，一个字符）
            let charFrom = i
            while i < n && bytes[i] != 9 { i += 1 }
            let scalar = String(decoding: bytes[charFrom..<i], as: UTF8.self).unicodeScalars.first?.value ?? 0
            i += 1
            // 名次、种类、类别
            var fields = [0, 0, 0]
            for f in 0..<3 {
                var v = 0
                while i < n && bytes[i] >= 48 && bytes[i] <= 57 { v = v * 10 + Int(bytes[i] - 48); i += 1 }
                fields[f] = v
                if i < n && bytes[i] == 9 { i += 1 }
            }
            while i < n && bytes[i] != 10 { i += 1 }
            i += 1
            guard codeLen > 0, codeLen < 256, scalar != 0 else { continue }
            var c = indexOf[scalar] ?? -1
            if c < 0 {
                c = Int32(scalars.count)
                indexOf[scalar] = c
                scalars.append(scalar)
                late.append(fields[2] == 1)
            }
            starts.append(Int32(code.count))
            code.append(contentsOf: bytes[codeFrom..<(codeFrom + codeLen)])
            lens.append(UInt8(codeLen))
            chars.append(c)
            ranks.append(Int32(fields[0]))
            kinds.append(UInt8(fields[1]))
        }
        lineCount = starts.count

        // 按（码，名次，码位）排序
        let sc = scalars
        var order = Array(0..<starts.count)
        code.withUnsafeBufferPointer { buf in
            order.sort { a, b in
                let sa = Int(starts[a]), sb = Int(starts[b]), la = Int(lens[a]), lb = Int(lens[b])
                let m = min(la, lb)
                var k = 0
                while k < m {
                    let x = buf[sa + k], y = buf[sb + k]
                    if x != y { return x < y }
                    k += 1
                }
                if la != lb { return la < lb }
                if ranks[a] != ranks[b] { return ranks[a] < ranks[b] }
                return sc[Int(chars[a])] < sc[Int(chars[b])]
            }
        }
        codeBytes = code
        rowStart = order.map { starts[$0] }
        rowLen = order.map { lens[$0] }
        rowChar = order.map { chars[$0] }
        rowRank = order.map { ranks[$0] }
        rowKind = order.map { kinds[$0] }

        let count = scalars.count
        mainRow = [Int32](repeating: -1, count: count)
        for r in 0..<rowStart.count where rowKind[r] == 0 && mainRow[Int(rowChar[r])] < 0 {
            mainRow[Int(rowChar[r])] = Int32(r)
        }
        useCount = [Int32](repeating: 0, count: count)
        bestGen = [Int32](repeating: 0, count: count)
        bestExact = [Bool](repeating: false, count: count)
        bestRank = [Int32](repeating: 0, count: count)
        bestLen = [UInt8](repeating: 0, count: count)
        bestRow = [Int32](repeating: 0, count: count)
    }

    // MARK: 码

    /// 第 row 行的码（数字串的字节）。
    func code(ofRow row: Int32) -> ArraySlice<UInt8> {
        let s = Int(rowStart[Int(row)])
        return codeBytes[s..<(s + Int(rowLen[Int(row)]))]
    }

    func kind(ofRow row: Int32) -> UInt8 { rowKind[Int(row)] }

    func isLate(_ char: Int32) -> Bool { late[Int(char)] }

    func text(_ char: Int32) -> String {
        String(Character(Unicode.Scalar(scalars[Int(char)]) ?? "?"))
    }

    func charIndex(_ scalar: UInt32) -> Int32? { indexOf[scalar] }

    /// 这个字的全码（种类为 0 的那一行）。
    func mainCode(of scalar: UInt32) -> ArraySlice<UInt8>? {
        guard let c = indexOf[scalar], mainRow[Int(c)] >= 0 else { return nil }
        return code(ofRow: mainRow[Int(c)])
    }

    /// 第一个码不小于 prefix 的行。
    private func lowerBound(_ prefix: [UInt8]) -> Int {
        var lo = 0, hi = rowStart.count
        codeBytes.withUnsafeBufferPointer { buf in
            while lo < hi {
                let mid = (lo + hi) / 2
                let s = Int(rowStart[mid]), l = Int(rowLen[mid])
                var k = 0, cmp = 0
                while k < l && k < prefix.count {
                    let x = buf[s + k], y = prefix[k]
                    if x != y { cmp = x < y ? -1 : 1; break }
                    k += 1
                }
                if cmp == 0 && k == l && l < prefix.count { cmp = -1 }
                if cmp < 0 { lo = mid + 1 } else { hi = mid }
            }
        }
        return lo
    }

    private func rowStarts(_ r: Int, with prefix: [UInt8]) -> Bool {
        let l = Int(rowLen[r])
        guard l >= prefix.count else { return false }
        let s = Int(rowStart[r])
        for k in 0..<prefix.count where codeBytes[s + k] != prefix[k] { return false }
        return true
    }

    /// 有没有哪一行的码以 prefix 开头。
    func hasPrefix(_ prefix: [UInt8]) -> Bool {
        let r = lowerBound(prefix)
        return r < rowStart.count && rowStarts(r, with: prefix)
    }

    // MARK: 调频

    /// 换成一份新的调频记录（码位 → 用过的次数）。
    func setUse(_ counts: [UInt32: Int]) {
        for c in usedChars { useCount[Int(c)] = 0 }
        usedChars = []
        for (scalar, n) in counts where n > 0 {
            guard let c = indexOf[scalar] else { continue }
            useCount[Int(c)] = Int32(min(n, Int(Int32.max)))
            usedChars.append(c)
        }
    }

    func bumpUse(_ scalar: UInt32) {
        guard let c = indexOf[scalar] else { return }
        if useCount[Int(c)] == 0 { usedChars.append(c) }
        useCount[Int(c)] += 1
    }

    // MARK: 查码

    /// 候选，已排好。useFrequency 为假时不看调频记录；page 是每页的候选个数。
    func candidates(_ prefix: [UInt8], useFrequency: Bool, page: Int) -> [StrokeCandidate] {
        guard !prefix.isEmpty, !rowStart.isEmpty else { return [] }
        generation &+= 1
        if generation == 0 {
            for k in 0..<bestGen.count { bestGen[k] = 0 }
            generation = 1
        }
        let g = generation
        var touched: [Int32] = []
        let plen = prefix.count
        var r = lowerBound(prefix)
        while r < rowStart.count && rowStarts(r, with: prefix) {
            let c = Int(rowChar[r])
            let exact = Int(rowLen[r]) == plen
            let rank = rowRank[r], len = rowLen[r]
            if bestGen[c] != g {
                bestGen[c] = g
                bestExact[c] = exact; bestRank[c] = rank; bestLen[c] = len; bestRow[c] = Int32(r)
                touched.append(Int32(c))
            } else {
                // 行按码的字典序来，名次、码长都相同的，先来的码在前，不换
                let better: Bool
                if exact != bestExact[c] { better = exact }
                else if rank != bestRank[c] { better = rank < bestRank[c] }
                else { better = len < bestLen[c] }
                if better {
                    bestExact[c] = exact; bestRank[c] = rank; bestLen[c] = len; bestRow[c] = Int32(r)
                }
            }
            r += 1
        }
        let use = useFrequency ? useCount : []
        let ranks = bestRank, sc = scalars
        touched.sort { a, b in
            if !use.isEmpty {
                let ua = use[Int(a)], ub = use[Int(b)]
                if ua != ub { return ua > ub }
            }
            let ra = ranks[Int(a)], rb = ranks[Int(b)]
            if ra != rb { return ra < rb }
            return sc[Int(a)] < sc[Int(b)]
        }
        var first: [StrokeCandidate] = [], lateOnes: [StrokeCandidate] = [], rest: [StrokeCandidate] = []
        for c in touched {
            let item = StrokeCandidate(char: c, row: bestRow[Int(c)], exact: bestExact[Int(c)])
            if !item.exact { rest.append(item) } else if late[Int(c)] { lateOnes.append(item) } else { first.append(item) }
        }
        let fill = min(rest.count, max(0, page - first.count))
        var result = first
        result.reserveCapacity(touched.count)
        result.append(contentsOf: rest[0..<fill])
        result.append(contentsOf: lateOnes)
        result.append(contentsOf: rest[fill...])
        return result
    }
}

/// 两张码表，首次用到时读入；调频记录由 UserFrequency 同步过来。
enum StrokeTables {
    private static var loaded: [StrokeSystem: StrokeTable] = [:]
    private static var currentUse: [UInt32: Int] = [:]

    static func table(_ system: StrokeSystem) -> StrokeTable {
        if let table = loaded[system] { return table }
        let table = StrokeTable(system: system)
        table.setUse(currentUse)
        loaded[system] = table
        return table
    }

    static func applyUse(_ counts: [UInt32: Int]) {
        currentUse = counts
        for table in loaded.values { table.setUse(counts) }
    }

    static func bumpUse(_ scalar: UInt32) {
        currentUse[scalar, default: 0] += 1
        for table in loaded.values { table.bumpUse(scalar) }
    }
}
