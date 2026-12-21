#!/usr/bin/env python3
"""海峰笔画输入法查码的参考实现，以及由它生成的程序用码表和检验用例。

Windows、macOS 上“海峰笔画”程序的查码一层照这里的规则写，再用检验用例逐条核对。
Linux 上的 ibus-table、Fcitx 5 各有自己的排法，不归这里管，见 tools/export_linux.py。

查码规则（输入是一串码元，1 至 0；键位在程序里另外换算，不进码表）：
    1. 取出码以输入开头的所有行。
    2. 按字归并，一个字只出一次：有码与输入正好相等的行，这个字算“正好打完”；
       否则取它名次最靠前的一行，名次相同的取码短的，码一样长的取字典序在前的。
    3. 分三段，各段之内（打开调频时）用过次数多的在前，然后按名次，最后按码位：
       甲 正好打完的汉字；
       乙 正好打完的部首、笔画和符号（康熙部首、部首补充、CJK 笔画，以及 々 〆、苏州码子）；
       丙 还没打完的字。
    4. 先排甲。第一页不满的，用丙补满。然后排乙，再排丙余下的。
       也就是说，汉字够排满第一页时，部首、笔画和符号不进第一页：它们大多与某个汉字同码、同形，
       让开第一页，常用字不受拖累，也不容易选错；要它们的时候翻一页就是。
       汉字排不满第一页的，它们接在汉字后面，仍在第一页上。
码表的行和名次由 tools/export_linux.py 的 ranked() 给出，与 Linux 码表同出一源。

用法：
    python3 tools/lookup_ref.py query 10 2067        查一串码（数字或字母都行），列出前 10 个候选；5 是简化码，10 是全息码
    python3 tools/lookup_ref.py app   build/app      生成程序用码表 stroke-haifeng5.tsv、stroke-haifeng10.tsv
    python3 tools/lookup_ref.py cases tests/lookup_cases.tsv    生成检验用例

只用 Python 标准库。输出是确定的：输入不变，输出逐字节相同。
"""
import bisect
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_linux as X  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
FROM_KEYS = str.maketrans(X.KEYS, '1234567890')


class Table:
    """一张码表（简化码表 '5' 或全息码表 '10'），码用数字。"""

    def __init__(self, rows, order, system, radicals=True):
        self.system = system
        # 正好打完时也不进第一页的字符：部首、笔画和符号。列进了次序表的（“〇”）不在此列。
        self.late = {ch for cp, ch, main, alts in rows if X.is_symbol(cp) and ch not in order}
        self.rows = sorted(X.ranked(rows, order, system, radicals), key=lambda e: (e[1], e[0], ord(e[2])))
        self.codes = [e[1] for e in self.rows]

    def matches(self, code):
        """码以 code 开头的所有行。"""
        i = bisect.bisect_left(self.codes, code)
        while i < len(self.rows) and self.codes[i].startswith(code):
            yield self.rows[i]
            i += 1

    def candidates(self, code, use=None, page=5):
        """候选：[(字, 取用的那一行的码, 是否正好打完)]，已排好。

        use 是调频记录 {字: 用过的次数}；page 是每页的候选个数。"""
        use = use or {}
        best = {}
        for rank, row_code, ch, kind in self.matches(code):
            key = (row_code != code, rank, len(row_code), row_code)
            if ch not in best or key < best[ch]:
                best[ch] = key
        groups = ([], [], [])                                  # 甲、乙、丙
        for ch, key in sorted(best.items(), key=lambda kv: (-use.get(kv[0], 0), kv[1][1], ord(kv[0]))):
            groups[2 if key[0] else (1 if ch in self.late else 0)].append((ch, key[3], not key[0]))
        first, late, rest = groups
        fill = max(0, page - len(first))
        return first + rest[:fill] + late + rest[fill:]


def load(radicals=True):
    version, rows = X.read_table(ROOT / '全汉字笔画码表.txt')
    order = X.read_order(ROOT / 'tools' / 'char_order.txt')
    return version, rows, order, {s: Table(rows, order, s, radicals) for s in ('5', '10')}


def to_digits(text, system):
    """把输入换成码元数字：数字原样，字母按默认键位换算。简化码只有 1 至 5。"""
    code = text.lower().translate(FROM_KEYS)
    if not code or not set(code) <= set('1234567890'):
        raise X.ExportError('输入只能是数字 1 至 0，或字母 %s' % X.KEYS)
    if system == '5' and set(code) & set('67890'):
        raise X.ExportError('简化码只有 1 至 5（g h t y n）')
    return code


def show(code):
    """把码写成笔形，交叉的加“+”。"""
    names = dict(zip('1234567890', [p[1] for p in X.PROMPTS]))
    return ''.join(names[d] for d in code)


def cmd_query(args):
    system, text = args[0], args[1]
    version, rows, order, tables = load()
    code = to_digits(text, system)
    cands = tables[system].candidates(code)
    print('%s表，输入 %s（%s），候选 %d 个，前 10 个：' % (X.TABLES[system]['code'], code, show(code), len(cands)))
    for i, (ch, row_code, exact) in enumerate(cands[:10], 1):
        print('  %2d  %s  %s%s%s' % (i, ch, row_code, '  正好打完' if exact else '', '' if i != 5 else '    （以上第一页）'))


def cmd_app(args):
    out = Path(args[0])
    out.mkdir(parents=True, exist_ok=True)
    version, rows, order, tables = load()
    for system, table in tables.items():
        t = X.TABLES[system]
        lines = ['# 海峰笔画 %s表（程序用）' % t['code'],
                 '# 由 haifengbihua 项目的 tools/lookup_ref.py 从《全汉字笔画码表》%s 生成，请勿手改。' % version,
                 '# 格式：码<Tab>字<Tab>名次<Tab>种类<Tab>类别。码用数字；名次越小越靠前；',
                 '# 种类 0 全码，1 六码（前五笔加末笔），2 容错码的全码，3 容错码的六码；',
                 '# 类别 0 汉字（含“〇”），1 部首、笔画和符号（正好打完时也不进第一页）。']
        body = sorted(table.rows, key=lambda e: (e[0], e[3], e[1], ord(e[2])))
        lines += ['%s\t%s\t%d\t%d\t%d' % (code, ch, rank, kind, ch in table.late) for rank, code, ch, kind in body]
        path = out / (t['name'] + '.tsv')
        path.write_bytes(('\n'.join(lines) + '\n').encode('utf-8'))
        print('%s：%d 行' % (path, len(body)))


# 检验用例里固定要有的字：常用字、交叉与不交叉的对照、笔画多的字、有容错码的字、偏旁、部首、笔画、符号
FIXED = '一十木田由甲申力刀天夫中女化字海峰笔画頔喆鱻龘燚彧赟濛丨亅氵艹辶〇々〡⼀⼗⺮⻊㇏㇀'


def cmd_cases(args):
    path = Path(args[0])
    path.parent.mkdir(parents=True, exist_ok=True)
    version, rows, order, tables = load()
    hanzi = [(ch, main, alts) for cp, ch, main, alts in rows if not X.is_symbol(cp)]
    sample = {ch: (main, alts) for ch, main, alts in hanzi[::400]}
    byname = {ch: (main, alts) for cp, ch, main, alts in rows}
    for ch in FIXED:
        sample[ch] = byname[ch]
    lines = ['# 海峰笔画输入法查码的检验用例',
             '# 由 haifengbihua 项目的 tools/lookup_ref.py 从《全汉字笔画码表》%s 生成，请勿手改。' % version,
             '# 每行：表（5 简化码表，10 全息码表）<Tab>输入的码<Tab>调频记录<Tab>每页个数<Tab>候选总数<Tab>前 12 个候选。',
             '# 候选写作“字:取用的码”，正好打完的后面加“=”，各候选用空格隔开。调频记录写作“字=次数”，多个用逗号隔开，没有就空着。']
    def line(system, code, use, page):
        cands = tables[system].candidates(code, use, page)
        return '%s\t%s\t%s\t%d\t%d\t%s' % (system, code, ','.join('%s=%d' % kv for kv in (use or {}).items()), page, len(cands), ' '.join(
            '%s:%s%s' % (ch, rc, '=' if exact else '') for ch, rc, exact in cands[:12]))
    n = 0
    for system in ('5', '10'):
        table = tables[system]
        conv = (lambda c: c.translate(X.TO_FIVE)) if system == '5' else (lambda c: c)
        inputs = []
        for ch, (main, alts) in sample.items():
            m = conv(main)
            inputs += [m[:k] for k in range(1, len(m) + 1)]            # 照笔顺一键一键地打
            inputs.append(X.six(m))                                     # 六码
            inputs += [conv(a) for a in alts]                           # 容错码
        seen = set()
        for code in inputs:
            if code in seen:
                continue
            seen.add(code)
            lines.append(line(system, code, None, 5))
            n += 1
        # 每页个数不是 5 的：部首、笔画和符号让开的是“第一页”，页的大小变了，位置跟着变
        for ch in '一十丨〡':
            for page in (3, 9):
                lines.append(line(system, conv(byname[ch][0]), None, page))
                n += 1
        # 调频：用过的字在同一段里往前排，但越不过正好打完的字
        for use, ch, lengths in (({'頔': 1}, '頔', (1, 2, 4, 6)),
                                 ({'頔': 1, '是': 3}, '頔', (1, 2)),
                                 ({'夫': 2}, '夫', (2, 4))):
            for k in lengths:
                lines.append(line(system, conv(byname[ch][0])[:k], use, 5))
                n += 1
        # 用过的部首仍旧不进第一页，只在部首、笔画和符号那一段里往前排
        lines.append(line(system, conv(byname['⼗'][0]), {'〸': 2}, 5))
        n += 1
    path.write_bytes(('\n'.join(lines) + '\n').encode('utf-8'))
    print('%s：%d 条用例' % (path, n))


def main():
    cmds = {'query': (cmd_query, 2), 'app': (cmd_app, 1), 'cases': (cmd_cases, 1)}
    if len(sys.argv) < 2 or sys.argv[1] not in cmds or len(sys.argv) - 2 != cmds[sys.argv[1]][1]:
        sys.exit(__doc__)
    try:
        cmds[sys.argv[1]][0](sys.argv[2:])
    except X.ExportError as e:
        sys.exit('出错：%s' % e)


if __name__ == '__main__':
    main()
