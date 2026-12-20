#!/usr/bin/env python3
"""由《全汉字笔画码表》全表生成简化版。

全表各码的 6、7、8、9、0 依次换成 1、2、3、4、5，不区分交叉；
同一个字因此重复的码合并，只留先出现的。
文件开头以 # 起首的说明行照抄，其中“全息码”改写为“简化码，由全表生成”。

用法：python3 tools/make_bihua_simple.py [全表] [简化版]
"""
import sys

src = sys.argv[1] if len(sys.argv) > 1 else '全汉字笔画码表.txt'
dst = sys.argv[2] if len(sys.argv) > 2 else '全汉字笔画码表_简化版.txt'
tr = str.maketrans('67890', '12345')
head, body = [], []
for line in open(src, encoding='utf-8'):
    line = line.rstrip('\n')
    if line.startswith('#'):
        head.append(line.replace('全息码', '简化码，由全表生成'))
        continue
    cp, ch, main, alts = line.split('\t')
    codes = []
    for c in [main] + [a for a in alts.split(',') if a]:
        c = c.translate(tr)
        if c not in codes:
            codes.append(c)
    body.append('\t'.join([cp, ch, codes[0], ','.join(codes[1:])]))
with open(dst, 'w', encoding='utf-8', newline='\n') as f:
    f.write('\n'.join(head + body) + '\n')
