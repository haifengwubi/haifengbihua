# 更新记录

版本号与海峰五笔各自独立。规范和码表共用一个版本号。

## 1.1（2026-12-22）

- 新增 Windows 输入法：安装程序 `HaifengBihua-Setup.exe`，用于 Windows 10、11，x64 版和 Arm 版 Windows 都能装，32 位、64 位程序里都能用。说明见 `platforms/windows/README.md`。
- Windows 安装程序 2026-12-23 重打过，打包号 1.1-2：新打开的程序里，一开始就是中文状态。原来是英文状态，要先按一下 Shift。码表和其他安装包没有变。
- 新增 macOS 输入法：`HaifengBihua-macOS.zip`，用于 macOS 11 及以后，Apple 芯片与 Intel 通用，只装在当前用户名下；也可以在“终端”里用一条命令安装。说明见 `platforms/macos/README.md`。
- 两个程序只有一个输入法“海峰笔画”，在设置里选五画（简化码，默认）或十画（全息码）；可与海峰五笔同时装。键位可选字母键（五画用 G H T Y N，十画另用 F J R U B）或主键盘的数字行；候选窗默认竖排、每页 9 个，候选旁边写还没打的那一段码。查码的规则与 `tools/lookup_ref.py` 相同。
- 新增 Linux 安装包，两个输入法：“海峰笔画”打五画（简化码），“海峰十画”打十画（全息码）。IBus 用的是 `ibus-table-stroke-haifeng5`、`ibus-table-stroke-haifeng10`，Fcitx 5 用的是 `fcitx5-table-stroke-haifeng5`、`fcitx5-table-stroke-haifeng10`，各有 deb、rpm。安装和用法见 `platforms/linux/README.md`。
- 新增输入法码表的导出脚本 `tools/export_linux.py`：由全表生成 ibus-table、Fcitx 5 用的 `stroke-haifeng5`（简化码）和 `stroke-haifeng10`（全息码）。只有单字，收字与全表相同；每个字的正码、容错码都收，超过六笔的字另有“前五笔加末笔”的六码。
- 新增单字次序表 `tools/char_order.txt` 和生成它的 `tools/make_char_order.py`，只用来排候选的先后；来源只有 Unihan 数据库：其中的字频、《通用规范汉字表》的序号和《通用规范汉字字典》的读音。
- 新增查码的参考实现 `tools/lookup_ref.py` 和检验用例 `tests/lookup_cases.tsv`。
- 全表、简化版各字的码没有改动，只有第一行的版本号改为 1.1。规范改了四处：版本号；第二节加了“五画、十画”“海峰十画”两条名称；第十一节第 5 条的版本规则补了“增加配套的输入法码表和程序也升第二位”；第十三节第 3 条改为输入法的现状。

## 1.0（2026-12-20）

第一个版本。

- 《全汉字笔画码表》全表首次公开：全息码，区分交叉，依 Unicode 18.0，102,379 个字符，正码之外有容错码 15,754 个。
- 《海峰笔画编码规范》1.0。
- 全表和简化版随海峰五笔 10.0.0 一并发布。
- 简化版由全表生成，取代此前公开的那一份。与那一份相比有三点不同：
  - 收入 CJK 符号区的 15 个汉字类字符：々、〆、〇 和苏州码子 〡 至 〩、〸、〹、〺。字符数由 102,364 增至 102,379。
  - 部首 ⺼、⺝、⺿、⻀、⻍ 补收大陆写法作容错码。
  - 文件开头加了几行以 # 起首的说明。读表的程序要跳过这几行。
