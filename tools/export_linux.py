#!/usr/bin/env python3
"""由《全汉字笔画码表》全表生成 Linux 上码表引擎用的码表：ibus-table 和 Fcitx 5 各两张。

    stroke-haifeng5    简化码表：简化码，加简化六码
    stroke-haifeng10   全息码表：全息码，加全息六码

两张表都只有单字，没有词。每个字的正码和容错码都收。
六码是“前五笔加末笔”：超过六笔的字除全码外另有一行六码，六笔以内的字全码就是六码。

收字与全表相同，也就与海峰五笔相同：全部汉字，康熙部首、部首补充、CJK 笔画三个区的字符，
以及 CJK 符号区的 15 个汉字类字符（々 〆 〇 和苏州码子）。
部首、笔画大多与某个汉字同码，打头几笔时会排在前面占位置；不想要的，加 --no-radicals 可以不收。

键位：横 竖 撇 点 折 依次是 g h t y n；与别的笔画相交穿过的横 竖 撇 点 折依次是 f j r u b。
码表里的码用字母写，规范和全表里的码始终写作数字 1 至 0。

候选的先后：
    tools/char_order.txt 里列出的字在前，按表里的次序；
    没有列出的字在后：全码行在六码行前，正码行在容错码行前；
        同一种里，基本区的字在前，扩展 A 区次之，扩展 B 区及以后再次，各按码位；
    部首、笔画和符号区的字符（康熙部首、部首补充、CJK 笔画、々 〆、苏州码子）排在最后。
这个先后在 ibus-table 的码表里写成权重，在 Fcitx 5 的码表里就是行的先后。
两种引擎各有一处要迁就：

ibus-table 不按字去重。超过六笔的字，全码行和六码行的前五键相同，会各出一个候选；
所以它的全码行权重另降一档，排在所有其它行之后。打到第六键以后只剩全码行，彼此仍按上面的先后。

Fcitx 5 按字去重，一个字有几行同样长的码都对得上时，留哪一行由引擎定。
所以同一个字、同样码长的几行在码表里排在一起，放在其中最靠前那一行的位置。

两种引擎的候选都是“正好打完的字在前”。其后 ibus-table 按权重排，Fcitx 5 先按码长、再按行的先后。

用法：
    python3 tools/export_linux.py [--table 全表] [--order 次序表] [--out 输出目录] [--no-radicals]

只用 Python 标准库，Python 3.8 以上即可。输出是确定的：输入不变，输出逐字节相同。
"""
import argparse
import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

KEYS = 'ghtynfjrub'                              # 码元 1 2 3 4 5 6 7 8 9 0 对应的键
TO_KEYS = str.maketrans('1234567890', KEYS)
TO_FIVE = str.maketrans('67890', '12345')
# 预编辑区里把键显示成笔形；相交的加一个“+”
PROMPTS = [('g', '一'), ('h', '丨'), ('t', '丿'), ('y', '丶'), ('n', '乙'),
           ('f', '一+'), ('j', '丨+'), ('r', '丿+'), ('u', '丶+'), ('b', '乙+')]

AUTHOR = '孙海峰 (SUN Haifeng)'
HOMEPAGE = 'https://github.com/haifengwubi/haifengbihua'

# 输入法的标识，一经发布永不改动：改了，用户升级后会多出一个输入法，调过的词序和设置也会丢。
TABLES = {
    '5': {'name': 'stroke-haifeng5', 'uuid': '3c033a55-97bd-4267-ad0c-8754d91d28ed', 'keys': 'ghtyn',
          'code': '简化码', 'ename': 'StrokeHaifeng5', 'label': 'Haifeng Stroke (simplified codes)',
          'cname': '海峰笔画（简化码）', 'tname': '海峰筆畫（簡化碼）', 'symbol': '笔'},
    '10': {'name': 'stroke-haifeng10', 'uuid': '6c57c214-bc92-4151-a880-3017ff02948f', 'keys': KEYS,
           'code': '全息码', 'ename': 'StrokeHaifeng10', 'label': 'Haifeng Stroke (holographic codes)',
           'cname': '海峰笔画（全息码）', 'tname': '海峰筆畫（全息碼）', 'symbol': '笔全'},
}

# ibus-table 的权重：其它行从 PRIMARY 往下排，超过六笔的字的全码行从 SECONDARY 往下排
PRIMARY, SECONDARY = 1000000, 500000


class ExportError(Exception):
    pass


def six(code):
    """六码：前五笔加末笔。六笔以内就是全码。"""
    return code if len(code) <= 6 else code[:5] + code[-1]


def read_table(path):
    """读全表。返回 (版本号, [(码位, 字, 正码, [容错码])])。"""
    version, rows, seen = None, [], set()
    for n, line in enumerate(open(path, encoding='utf-8', newline=''), 1):
        line = line.rstrip('\n')
        if line.startswith('#'):
            m = re.fullmatch(r'# 全汉字笔画码表 ([0-9][0-9.]*)', line)
            if m and version is None:
                version = m.group(1)
            continue
        f = line.split('\t')
        if len(f) != 4 or len(f[1]) != 1 or f[0] != 'U+%04X' % ord(f[1]):
            raise ExportError('%s 第 %d 行：格式不对' % (path, n))
        alts = [a for a in f[3].split(',') if a]
        for code in [f[2]] + alts:
            if not re.fullmatch('[0-9]+', code):
                raise ExportError('%s 第 %d 行：码 %r 不合规' % (path, n, code))
        if f[1] in seen:
            raise ExportError('%s 第 %d 行：%s 重复' % (path, n, f[1]))
        seen.add(f[1])
        rows.append((ord(f[1]), f[1], f[2], alts))
    if version is None:
        raise ExportError('%s 第一行没有版本号' % path)
    return version, rows


def read_order(path):
    """读单字次序表。返回 {字: 名次}，名次从 0 起。"""
    order = {}
    for line in open(path, encoding='utf-8'):
        ch = line.strip()
        if not ch or ch.startswith('#'):
            continue
        if len(ch) != 1:
            raise ExportError('%s：每行只能有一个字，见 %r' % (path, ch))
        if ch in order:
            raise ExportError('%s：%s 重复' % (path, ch))
        order[ch] = len(order)
    return order


def release_date(version, changelog):
    """从更新记录里取这一版的日期，YYYYMMDD，用作 ibus-table 码表的序列号。"""
    m = re.search(r'^## %s（(\d{4})-(\d{2})-(\d{2})）' % re.escape(version), Path(changelog).read_text(encoding='utf-8'), re.M)
    if not m:
        raise ExportError('%s 里没有 %s 一节，取不到日期' % (changelog, version))
    return ''.join(m.groups())


def is_radical(cp):
    """康熙部首、部首补充、CJK 笔画三个区的字符。"""
    return 0x2E80 <= cp <= 0x2FDF or 0x31C0 <= cp <= 0x31EF


def is_symbol(cp):
    """不是汉字的字符：CJK 符号区的汉字类字符，以及部首、笔画。"""
    return 0x3000 <= cp <= 0x303F or is_radical(cp)


def block_rank(cp):
    if 0x4E00 <= cp <= 0x9FFF or 0xF900 <= cp <= 0xFAFF:
        return 0                                   # 基本区，和兼容汉字区里本身是统一汉字的 12 个
    if 0x3400 <= cp <= 0x4DBF:
        return 1                                   # 扩展 A 区
    return 2                                       # 扩展 B 区及以后


def codes_of(main, alts, system):
    """一个字在一张表里的各行：{码（数字）: 种类}。种类 0 全码，1 六码，2 容错全码，3 容错六码。

    一个码兼有几种身份时取靠前的一种。"""
    conv = (lambda c: c.translate(TO_FIVE)) if system == '5' else (lambda c: c)
    out = {}
    m = conv(main)
    out[m] = 0
    out.setdefault(six(m), 1)
    for a in alts:
        a = conv(a)
        out.setdefault(a, 2)
        out.setdefault(six(a), 3)
    return out


def ranked(rows, order, system, radicals=True):
    """一张表的全部行，码用数字：[(名次, 码, 字, 种类)]，未排序。

    名次是候选先后的密排序号，从 0 起，越小越靠前；先后相同的行名次相同。"""
    keyed = []
    for cp, ch, main, alts in rows:
        if is_radical(cp) and not radicals:
            continue
        sym = is_symbol(cp)
        listed = order.get(ch)
        for code, kind in codes_of(main, alts, system).items():
            if listed is not None:
                key = (0, listed, 0, 0, 0)
            else:
                key = (1, 1 if sym else 0, kind, block_rank(cp), cp)
            keyed.append((key, kind, code, ch))
    rank = {key: i for i, key in enumerate(sorted({k[0] for k in keyed}))}
    return [(rank[key], code, ch, kind) for key, kind, code, ch in keyed]


def entries(rows, order, system, radicals=True):
    """一张表的全部行，码用字母：[(名次, 码, 字, 种类)]，按 (名次, 种类, 码) 排好。"""
    out = [(rank, code.translate(TO_KEYS), ch, kind) for rank, code, ch, kind in ranked(rows, order, system, radicals)]
    out.sort(key=lambda e: (e[0], e[3], e[1]))
    return out


def fcitx_order(ents):
    """Fcitx 5 码表里行的先后。

    Fcitx 5 按字去重：一个字有几行同样长的码都对得上时只留一行，留哪一行由引擎定，码表管不了。
    所以把同一个字、同样码长的几行排在一起，放在其中最靠前那一行的位置；
    这样无论留下哪一行，这个字在候选里的位置都一样。"""
    best = {}
    for rank, code, ch, kind in ents:
        k = (ch, len(code))
        if k not in best or rank < best[k]:
            best[k] = rank
    return sorted(ents, key=lambda e: (best[(e[2], len(e[1]))], ord(e[2]), len(e[1]), e[0], e[3], e[1]))


def ibus_weight(rank, code, kind):
    if kind in (0, 2) and len(code) > 6:           # 超过六笔的字的全码行
        return SECONDARY - rank
    return PRIMARY - rank


IBUS_HEAD = '''### 海峰笔画 {code}表（ibus-table）
### 由 haifengbihua 项目的 tools/export_linux.py 从《全汉字笔画码表》{version} 生成，请勿手改。
### {homepage}
###
### 只有单字：{chars} 个字符，{rows} 行（正码、容错码，超过六笔的字另有“前五笔加末笔”的六码）。
### 键位：横 竖 撇 点 折 = g h t y n{cross}。
### 照笔顺一笔一笔地打，要的字出现在候选里就选；空格上首选，数字键选其余的。

BEGIN_DEFINITION
LICENSE = BSD-3-Clause
AUTHOR = {author}
UUID = {uuid}
SERIAL_NUMBER = {serial}
ICON = {name}.svg
NAME = {ename}
NAME.zh_CN = {cname}
NAME.zh_TW = {tname}
NAME.zh_HK = {tname}
DESCRIPTION = {label}
LANGUAGES = zh_CN,zh_SG,zh_TW,zh_HK
### cm4：显示全部字符且不按简繁重排，保持码表设定的先后
LANGUAGE_FILTER = cm4
SYMBOL = {symbol}
STATUS_PROMPT = {symbol}
DEF_FULL_WIDTH_PUNCT = TRUE
DEF_FULL_WIDTH_LETTER = FALSE
MAX_KEY_LENGTH = {maxkey}
VALID_INPUT_CHARS = {keys}
SELECT_KEYS = 1,2,3,4,5,6,7,8,9,0
### 码不定长：按前缀出候选，不自动上屏，不自动选字
AUTO_WILDCARD = TRUE
AUTO_COMMIT = FALSE
AUTO_SELECT = FALSE
### 只有单字：不造词，不联想
USER_CAN_DEFINE_PHRASE = FALSE
SUGGESTION_MODE = FALSE
PINYIN_MODE = FALSE
### 默认按使用频度调序：选过的字往前排；用户可在设置里关掉
DYNAMIC_ADJUST = TRUE
END_DEFINITION

BEGIN_CHAR_PROMPTS_DEFINITION
{prompts}
END_CHAR_PROMPTS_DEFINITION

BEGIN_TABLE
'''

FCITX_HEAD = '''# 海峰笔画 {code}表（Fcitx 5）
# 由 haifengbihua 项目的 tools/export_linux.py 从《全汉字笔画码表》{version} 生成，请勿手改。
# {homepage}
# 许可：BSD-3-Clause。编制：{author}
# 只有单字：{chars} 个字符，{rows} 行。行的先后就是同样码长的候选的先后。
KeyCode={keys}
Length={maxkey}
Prompt=&
[Data]
'''

FCITX_CONF = '''[InputMethod]
Name={label}
Name[zh_CN]={cname}
Name[zh_TW]={tname}
Icon=fcitx-{name}
Label={symbol}
LangCode=zh_CN
Addon=table
Configurable=True

[Table]
File=table/{name}.main.dict
# 码不定长：按前缀出候选，不自动选字
ExactMatch=False
AutoSelect=False
AutoSelectLength=0
NoMatchAutoSelectLength=0
NoSortInputLength=0
# 正好打完的字在前，其余先按码长；同样码长的按码表里的先后，选过的字往前排
SortByCodeLength=True
OrderPolicy=Freq
UseSystemLanguageModel=False
UseContextRelatedOrder=False
# 只有单字：不造词
AutoPhraseLength=0
SaveAutoPhraseAfter=-1
# 候选旁边显示还没打的码，用笔形显示
Hint=True
DisplayCustomHint=True
HintSeparator=
UseFullWidth=True

[Table/PrevPage]
0=Up
1=minus

[Table/NextPage]
0=Down
1=equal

[Table/PrevCandidate]
0=Left

[Table/NextCandidate]
0=Right
'''


def head_fields(system, version, ents):
    t = TABLES[system]
    f = dict(t)
    f.update(version=version, homepage=HOMEPAGE, author=AUTHOR,
             chars=len({e[2] for e in ents}), rows=len(ents), maxkey=max(len(e[1]) for e in ents),
             cross='；相交的横 竖 撇 点 折 = f j r u b' if system == '10' else '')
    return f


def ibus_text(system, version, serial, ents):
    f = head_fields(system, version, ents)
    f.update(serial=serial, prompts='\n'.join('%s %s' % p for p in PROMPTS if p[0] in f['keys']))
    top = max(e[0] for e in ents)                   # 两档权重不能交叠，也不能降到 1 以下
    if top >= SECONDARY or PRIMARY - top <= SECONDARY:
        raise ExportError('名次有 %d 个，权重越界，要调 PRIMARY 和 SECONDARY' % (top + 1))
    weights = [ibus_weight(rank, code, kind) for rank, code, ch, kind in ents]
    lines = sorted(((code, -w, ord(ch), ch) for (rank, code, ch, kind), w in zip(ents, weights)))
    body = ''.join('%s\t%s\t%d\n' % (code, ch, -negw) for code, negw, cp, ch in lines)
    return IBUS_HEAD.format(**f) + body + 'END_TABLE\n'


def fcitx_text(system, version, ents):
    f = head_fields(system, version, ents)
    prompts = ''.join('&%s %s\n' % p for p in PROMPTS if p[0] in f['keys'])
    return FCITX_HEAD.format(**f) + prompts + ''.join('%s %s\n' % (code, ch) for rank, code, ch, kind in fcitx_order(ents))


def fcitx_conf(system):
    return FCITX_CONF.format(**TABLES[system])


def parse_ibus(text):
    """读回 ibus-table 码表：[(码, 字, 权重)]。"""
    body = text.split('BEGIN_TABLE\n', 1)[1].split('END_TABLE\n', 1)[0]
    out = []
    for line in body.splitlines():
        code, ch, w = line.split('\t')
        out.append((code, ch, int(w)))
    return out


def parse_fcitx(text):
    """读回 Fcitx 5 码表：[(码, 字)]，按行的先后；提示条目不算。"""
    body = text.split('[Data]\n', 1)[1]
    return [tuple(line.split(' ')) for line in body.splitlines() if not line.startswith('&')]


def check(system, rows, ents, ibus, fcitx, radicals):
    """把写出的两份码表读回来，对着全表逐条核对。"""
    t = TABLES[system]
    conv = (lambda c: c.translate(TO_FIVE)) if system == '5' else (lambda c: c)
    want = set()
    for cp, ch, main, alts in rows:
        if is_radical(cp) and not radicals:
            continue
        for code in [main] + alts:
            code = conv(code)
            want.add((code.translate(TO_KEYS), ch))
            want.add((six(code).translate(TO_KEYS), ch))
    got_i = parse_ibus(ibus)
    got_f = parse_fcitx(fcitx)
    for label, got in (('ibus-table', [(c, ch) for c, ch, w in got_i]), ('Fcitx 5', got_f)):
        if len(got) != len(set(got)):
            raise ExportError('%s 的 %s 码表里有重复的行' % (t['name'], label))
        if set(got) != want:
            raise ExportError('%s 的 %s 码表与全表对不上：多 %d 行，少 %d 行'
                              % (t['name'], label, len(set(got) - want), len(want - set(got))))
    for code, ch in want:
        if not set(code) <= set(t['keys']):
            raise ExportError('%s：码 %s 用了表外的键' % (t['name'], code))
    # 两份码表的先后要一致。把 ibus-table 的权重还原成不分档的，
    # Fcitx 5 码表里同一个字、同样码长的几行要连在一起，各组按组里最高的权重从高到低排。
    w = {(c, ch): (wt if wt > SECONDARY else wt + PRIMARY - SECONDARY) for c, ch, wt in got_i}
    top = {}
    for (c, ch), wt in w.items():
        top[(ch, len(c))] = max(wt, top.get((ch, len(c)), 0))
    groups = []
    for c, ch in got_f:
        if not groups or groups[-1] != (ch, len(c)):
            groups.append((ch, len(c)))
    seq = [top[g] for g in groups]
    if len(groups) != len(set(groups)) or any(a < b for a, b in zip(seq, seq[1:])):
        raise ExportError('%s：两份码表的先后不一致' % t['name'])
    return len(want)


def main():
    ap = argparse.ArgumentParser(description='由全表生成 ibus-table 和 Fcitx 5 的码表')
    ap.add_argument('--table', default=str(ROOT / '全汉字笔画码表.txt'), help='全表')
    ap.add_argument('--order', default=str(ROOT / 'tools' / 'char_order.txt'), help='单字次序表')
    ap.add_argument('--changelog', default=str(ROOT / 'CHANGELOG.md'), help='更新记录，取版本日期用')
    ap.add_argument('--out', default=str(ROOT / 'build' / 'linux'), help='输出目录')
    ap.add_argument('--no-radicals', dest='radicals', action='store_false',
                    help='不收康熙部首、部首补充、CJK 笔画三个区的字符')
    args = ap.parse_args()
    try:
        version, rows = read_table(args.table)
        order = read_order(args.order)
        serial = release_date(version, args.changelog)
        out = Path(args.out)
        made = []
        for system in ('5', '10'):
            t = TABLES[system]
            ents = entries(rows, order, system, args.radicals)
            ibus = ibus_text(system, version, serial, ents)
            fcitx = fcitx_text(system, version, ents)
            n = check(system, rows, ents, ibus, fcitx, args.radicals)
            files = {out / 'ibus' / (t['name'] + '.txt'): ibus,
                     out / 'fcitx5' / (t['name'] + '.txt'): fcitx,
                     out / 'fcitx5' / (t['name'] + '.conf'): fcitx_conf(system)}
            for path, text in files.items():
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(text.encode('utf-8'))
                made.append(path)
            print('%s（%s表）：%d 个字符，%d 行，最长 %d 键；已读回核对'
                  % (t['name'], t['code'], len({e[2] for e in ents}), n, max(len(e[1]) for e in ents)))
        for path in made:
            print('  %s  %s' % (hashlib.sha256(path.read_bytes()).hexdigest(), path.relative_to(out)))
    except ExportError as e:
        sys.exit('出错：%s' % e)


if __name__ == '__main__':
    main()
