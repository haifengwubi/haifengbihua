# 更新记录

版本号与海峰五笔各自独立。规范和码表共用一个版本号。

## 1.1（2026-12-21）

- 新增 Linux 安装包：IBus 用的 `ibus-table-stroke-haifeng`（简化码）、`ibus-table-stroke-haifeng10`（全息码），Fcitx 5 用的 `fcitx5-table-stroke-haifeng`、`fcitx5-table-stroke-haifeng10`，各有 deb、rpm。安装和用法见 `platforms/linux/README.md`。
- 新增输入法码表的导出脚本 `tools/export_linux.py`：由全表生成 ibus-table、Fcitx 5 用的 `stroke-haifeng5`（简化码）和 `stroke-haifeng10`（全息码）。只有单字，收字与全表相同；每个字的正码、容错码都收，超过六笔的字另有“前五笔加末笔”的六码。
- 新增单字次序表 `tools/char_order.txt` 和生成它的 `tools/make_char_order.py`，只用来排候选的先后；来源只有 Unihan 数据库：其中的字频、《通用规范汉字表》的序号和《通用规范汉字字典》的读音。
- 新增查码的参考实现 `tools/lookup_ref.py` 和检验用例 `tests/lookup_cases.tsv`。
- 全表、简化版和规范的内容没有改动，只有第一行的版本号改为 1.1。

## 1.0（2026-12-20）

第一个版本。

- 《全汉字笔画码表》全表首次公开：全息码，区分交叉，依 Unicode 18.0，102,379 个字符，正码之外有容错码 15,754 个。
- 《海峰笔画编码规范》1.0。
- 全表和简化版随海峰五笔 10.0.0 一并发布。
- 简化版由全表生成，取代此前公开的那一份。与那一份相比有三点不同：
  - 收入 CJK 符号区的 15 个汉字类字符：々、〆、〇 和苏州码子 〡 至 〩、〸、〹、〺。字符数由 102,364 增至 102,379。
  - 部首 ⺼、⺝、⺿、⻀、⻍ 补收大陆写法作容错码。
  - 文件开头加了几行以 # 起首的说明。读表的程序要跳过这几行。
