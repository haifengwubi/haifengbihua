#!/usr/bin/env python3
"""生成 tools/char_order.txt：输入法码表排候选先后用的单字次序表。

次序表只决定候选的先后，不改任何字的码。笔画码表只有单字，这里也只出单字。

来源只有 Unihan 数据库（Unicode 许可），与编制码表时所用的是同一个来源，用到三个字段：
    kHanyuPinlu  3,799 字，记的是《现代汉语频率词典》（北京语言学院语言教学研究所编，1986 年）里
                 各字各读音的频度。同一个字的各读音相加，就是这个字的频度。
    kTGH         《通用规范汉字表》（2013 年）8,105 字各自的序号：一级字 1 至 3500，二级字 3501 至 6500，
                 三级字 6501 至 8105；同一级里笔画少的在前。
    kTGHZ2013    《通用规范汉字字典》（商务印书馆，2013 年）里这 8,105 字的读音。

次序分四段：
    1. 有频度的通用规范汉字，按频度从高到低，频度相同的按表里的序号；
    2. 其余的通用规范汉字，按表里的序号，也就是一级字在前，二级、三级在后；
    3. 有频度而不是通用规范汉字的字（繁体、异体），按频度从高到低，频度相同的按码位。
       频度表里繁体与简体同一个数，把它们排在规范字后面，免得在候选里与规范字抢位置；
    4. “〇”：常用，而上面各段里都没有。

一处订正。Unihan 有时把同一笔频度（读音和数字都相同）记在两个通用规范汉字上：
“着”和“著”都记了 zhe(10643)，“呢”和“呐”都记了 ne(2307)。照加的话，“著”要排到第 18 位。
这里的办法是：同一笔记在几个字上，而字典里只有一部分字有这个音节（不论声调）的，
只算给有这个音节的字。字典里都有这个音节的（“吧”和“罢”的 ba），无从取舍，照旧各算一笔。
只订正不小于 100 的：数字小的，两个字碰巧同音同数并不稀奇（“桔”和“菊”都是 jú(11)）。
去掉了哪几笔，运行时逐条列出。

只留《全汉字笔画码表》里有的字。别的字不必列：导出码表时，没有列出的字自动排在后面。

用法：
    python3 tools/make_char_order.py <Unihan 数据文件>... [--table 全表] [--out 输出]

Unihan 数据文件两种都认，给够三个字段就行：
    Unihan.zip 里的 Unihan_Readings.txt 和 Unihan_OtherMappings.txt（每行：U+码位、字段名、值）；
    Unicode 的 unicodetools 仓库里按字段分开的 kHanyuPinlu.txt、kTGH.txt、kTGHZ2013.txt
    （每行：码位、值，字段名取自文件名）。
仓库里的 char_order.txt 是用 Unicode 18.0 的数据生成的。只用 Python 标准库；输入不变，输出逐字节相同。
"""
import argparse
import collections
import re
import sys
import unicodedata
from pathlib import Path

FIELDS = ('kHanyuPinlu', 'kTGH', 'kTGHZ2013')
TONES = {'\u0300', '\u0301', '\u0304', '\u030c'}          # 四个声调符号；ü 的两点、ê 的帽子不动
MIN_SHARED = 100                                          # 同一笔记在几个字上的，只订正不小于这个数的


def read_unihan(paths):
    """读出三个字段：{字段名: {字: 值}}。"""
    data = {f: {} for f in FIELDS}
    for path in paths:
        stem = Path(path).stem
        for line in open(path, encoding='utf-8'):
            line = line.rstrip('\n')
            if not line or line.startswith('#'):
                continue
            f = line.split('\t')
            if len(f) == 3 and f[0].startswith('U+'):         # Unihan.zip 里的文件
                field, cps, value = f[1], f[0][2:], f[2]
            elif len(f) == 2:                                    # 按字段分开的文件
                field, cps, value = stem, f[0], f[1]
            else:
                continue
            if field not in data:
                continue
            lo, _, hi = cps.partition('..')
            for cp in range(int(lo, 16), int(hi or lo, 16) + 1):
                data[field][chr(cp)] = value
    for field in FIELDS:
        if not data[field]:
            sys.exit('给的文件里没有 %s 字段' % field)
    return data


def syllable(reading):
    """去掉声调的音节。"""
    s = ''.join(c for c in unicodedata.normalize('NFD', reading) if c not in TONES)
    return unicodedata.normalize('NFC', s)


def main():
    ap = argparse.ArgumentParser(description='生成输入法码表排候选先后用的单字次序表')
    ap.add_argument('unihan', nargs='+', help='Unihan_Readings.txt 和 Unihan_OtherMappings.txt，或三个按字段分开的文件')
    ap.add_argument('--table', default='全汉字笔画码表.txt')
    ap.add_argument('--out', default='tools/char_order.txt')
    args = ap.parse_args()

    in_table = set()
    for line in open(args.table, encoding='utf-8'):
        if not line.startswith('#'):
            in_table.add(line.split('\t')[1])

    data = read_unihan(args.unihan)
    # 通用规范汉字表里的序号。字段的值形如“2013:6602”
    serial = {ch: int(v.split(':')[1]) for ch, v in data['kTGH'].items()}
    tgh = set(serial)
    if set(data['kTGHZ2013']) != tgh:
        sys.exit('kTGH 和 kTGHZ2013 两个字段的字集不一样')
    # 字典里各字的音节。字段的值形如“485.190:zhù 490.040:zhuó”
    dict_syll = {ch: {syllable(item.split(':', 1)[1]) for item in v.split()} for ch, v in data['kTGHZ2013'].items()}
    # 频度。字段的值形如“zhe(10643) zháo(545) zhù(275)”
    entries = {ch: [(r, int(n)) for r, n in re.findall(r'(\S+?)\((\d+)\)', v)]
               for ch, v in data['kHanyuPinlu'].items() if ch in in_table}

    # 同一笔记在几个通用规范汉字上的
    shared = collections.defaultdict(list)
    for ch, lst in entries.items():
        if ch in tgh:
            for e in lst:
                shared[e].append(ch)
    dropped = []
    freq = {}
    for ch, lst in entries.items():
        total = 0
        for e in lst:
            syl = syllable(e[0])
            others = [o for o in shared.get(e, ()) if o != ch]
            if (ch in tgh and e[1] >= MIN_SHARED and syl not in dict_syll[ch]
                    and any(syl in dict_syll[o] for o in others)):
                dropped.append((ch, e, [o for o in others if syl in dict_syll[o]]))
                continue
            total += e[1]
        freq[ch] = total
    with_freq = [ch for ch in freq if freq[ch] > 0]

    part1 = sorted((ch for ch in with_freq if ch in tgh), key=lambda ch: (-freq[ch], serial[ch]))
    part2 = sorted((ch for ch in tgh if ch in in_table and not freq.get(ch)), key=serial.get)
    part3 = sorted((ch for ch in with_freq if ch not in tgh), key=lambda ch: (-freq[ch], ord(ch)))
    part4 = [ch for ch in '〇' if ch in in_table and not freq.get(ch) and ch not in tgh]
    order = part1 + part2 + part3 + part4
    assert len(order) == len(set(order))

    head = [
        '# 海峰笔画输入法码表的单字次序表',
        '# 只决定候选的先后，不改任何字的码。每行一个字，越靠前越常用。没有列出的字排在后面。',
        '# 由 tools/make_char_order.py 生成，请勿手改。共 %d 字，来源是 Unihan 数据库（Unicode 许可）：' % len(order),
        '#   前 %d 字是有频度的通用规范汉字，按频度排（kHanyuPinlu 字段，出自《现代汉语频率词典》，1986 年）；' % len(part1),
        '#   其后 %d 字是其余的通用规范汉字，按《通用规范汉字表》里的序号排（kTGH 字段），一级字在前；' % len(part2),
        '#   再后 %d 字是有频度而不是通用规范汉字的字（繁体、异体），按频度排；' % len(part3),
        '#   最后另加 %s：常用，而上面各段里都没有。' % '、'.join(part4),
    ]
    with open(args.out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(head + order) + '\n')
    print('%s：%d 字（有频度的通用规范汉字 %d，其余通用规范汉字 %d，有频度的其它字 %d，另加 %d）'
          % (args.out, len(order), len(part1), len(part2), len(part3), len(part4)))
    print('同一笔频度记在几个字上、只算给字典里有这个音节的字，因此没有算的 %d 笔：' % len(dropped))
    for ch, (r, n), keep in sorted(dropped, key=lambda d: (-d[1][1], ord(d[0]))):
        print('    %s 的 %s(%d)，算给 %s' % (ch, r, n, '、'.join(keep)))


if __name__ == '__main__':
    main()
