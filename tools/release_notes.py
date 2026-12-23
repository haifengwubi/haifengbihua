#!/usr/bin/env python3
"""发布页上的说明：CHANGELOG 里这一版的一节，加上各文件是什么、怎么装。

用法：python3 tools/release_notes.py 1.1
"""
import re
import sys
from pathlib import Path

ver = sys.argv[1]
text = (Path(__file__).resolve().parent.parent / 'CHANGELOG.md').read_text(encoding='utf-8')
m = re.search(r'^## ' + re.escape(ver) + r'(?![0-9.]).*?$(.*?)(?=^## |\Z)', text, re.S | re.M)
if not m:
    sys.exit('CHANGELOG.md 里没有 %s 一节' % ver)
base = 'https://github.com/haifengwubi/haifengbihua/blob/v%s/platforms/' % ver
print(m.group(1).strip())
print('''
| 文件 | 内容 |
| --- | --- |
| `stroke-haifeng10.txt` | 全汉字笔画码表.txt：全表，全息码 |
| `stroke-haifeng5.txt` | 全汉字笔画码表_简化版.txt：简化版 |
| `haifengbihua-spec.txt` | 海峰笔画编码规范.txt |
| `HaifengBihua-Setup.exe` | Windows 10、11 安装程序：x64 版、Arm 版 Windows，32 位、64 位程序都能用 |
| `HaifengBihua-macOS.zip` | macOS 11 及以后：Apple 芯片与 Intel 通用 |
| `ibus-table-stroke-haifeng5.deb`、`.rpm` | Linux，IBus：海峰笔画（五画，简化码） |
| `ibus-table-stroke-haifeng10.deb`、`.rpm` | Linux，IBus：海峰十画（十画，全息码） |
| `fcitx5-table-stroke-haifeng5.deb`、`.rpm` | Linux，Fcitx 5：海峰笔画（五画，简化码） |
| `fcitx5-table-stroke-haifeng10.deb`、`.rpm` | Linux，Fcitx 5：海峰十画（十画，全息码） |

全表、简化版、规范与仓库里对应的文件逐字节相同。装法和用法见 [Windows](%swindows/README.md)、[macOS](%smacos/README.md)、[Linux](%slinux/README.md) 的说明。
Windows 安装程序和 macOS 安装包没有代码签名：Windows 上若出现“Windows 已保护你的电脑”，点“更多信息 → 仍要运行”；macOS 上第一次打开被拦下时，到“系统设置 → 隐私与安全性”点“仍要打开”；也可以在“终端”里运行 `curl -fsSL https://okuc.net/haifengbihua/mac.sh | bash` 安装，不会被拦。
各文件的 SHA-256 校验值见 SHA256SUMS.txt。''' % (base, base, base))
