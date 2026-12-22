# Linux

Linux 上的海峰笔画用系统自带的码表引擎：IBus 的 ibus-table 和 Fcitx 5 的码表引擎。两张码表各是一个输入法：“海峰笔画”打五画，只分横竖撇点折（简化码）；“海峰十画”是它的全息码版，另分与别的笔画相交的五类。只有单字，收字与全表相同。

## 安装包

| 包名 | 输入法 | 依赖 | 装入的文件 |
|---|---|---|---|
| `ibus-table-stroke-haifeng5` | 海峰笔画（简化码） | ibus-table 1.16 以上 | `/usr/share/ibus-table/tables/stroke-haifeng5.db`，图标 `/usr/share/ibus-table/icons/stroke-haifeng5.svg`，`/usr/share/metainfo/` 下的软件信息 |
| `ibus-table-stroke-haifeng10` | 海峰十画（全息码） | ibus-table 1.16 以上 | `stroke-haifeng10.db` 等，位置同上 |
| `fcitx5-table-stroke-haifeng5` | 海峰笔画（简化码） | deb 为 fcitx5-table，rpm 为 fcitx5-chinese-addons | `/usr/share/fcitx5/table/stroke-haifeng5.main.dict`、`/usr/share/fcitx5/inputmethod/stroke-haifeng5.conf`，hicolor 主题里的图标 `fcitx-stroke-haifeng5` |
| `fcitx5-table-stroke-haifeng10` | 海峰十画（全息码） | deb 为 fcitx5-table，rpm 为 fcitx5-chinese-addons | `stroke-haifeng10.main.dict` 等，位置同上 |

每个包都有 deb（Debian、Ubuntu 等）和 rpm（Fedora、openSUSE 等）两种，在 [GitHub 发布页](https://github.com/haifengwubi/haifengbihua/releases) 下载，各文件的 SHA-256 见 `SHA256SUMS.txt`。

## 安装

GNOME 等桌面一般用 IBus，KDE 等桌面一般用 Fcitx 5。两个输入法各打各的：海峰十画里，相交的笔画要用 f j r u b 打，照五画打不出来。两种都要用就都装。下面以 IBus 的两个包为例，Fcitx 5 的把包名换成 `fcitx5-table-stroke-haifeng5`、`fcitx5-table-stroke-haifeng10`。

```sh
# Debian、Ubuntu
sudo apt install ./ibus-table-stroke-haifeng5.deb ./ibus-table-stroke-haifeng10.deb
# Fedora
sudo dnf install ./ibus-table-stroke-haifeng5.rpm ./ibus-table-stroke-haifeng10.rpm
# openSUSE（安装包没有签名）
sudo zypper install --allow-unsigned-rpm ./ibus-table-stroke-haifeng5.rpm ./ibus-table-stroke-haifeng10.rpm
```

**IBus**：装好后注销重新登录，在“设置 → 键盘 → 输入源”里添加，在“汉语”一类下找“海峰笔画”或“海峰十画”。不是 GNOME 的桌面，在 IBus 首选项（`ibus-setup`）的“输入法”页里添加。

**Fcitx 5**：装好后重启 Fcitx 5，在 Fcitx 5 配置的输入法列表里添加“海峰笔画”或“海峰十画”。

## 用法

| 笔画 | 横 | 竖 | 撇 | 点 | 折 |
|---|---|---|---|---|---|
| 键 | g | h | t | y | n |
| 相交的（只用于海峰十画） | f | j | r | u | b |

- 切换以后，状态栏上海峰笔画显示“笔”，海峰十画显示“画”。
- 照笔顺一笔一笔打，要的字出现在候选里就选。空格选第一个，数字键 1 至 9、0 选本页第几个，`-` `=` 翻页（IBus 上 PageUp、PageDown 也行，Fcitx 5 上 ↑ ↓ 也行）。退格删掉最后一笔，Esc 清掉已打的码。
- 海峰笔画只用 g h t y n 五个键，海峰十画十个键都用：打“十”，海峰笔画是 g h，海峰十画是 f j。
- 已打的码显示成笔形，候选旁边显示还没打的那一段码。海峰十画里，相交的笔画后面带“+”，f j 显示成“一+丨+”。
- 超过六笔的字，也可以只打前五笔加末笔。
- 部首、笔画排在同码的汉字后面、其余候选前面：海峰笔画打 g，第一页是“一 ⼀ ㇀ ㇐”等，按空格上屏的是汉字“一”。
- 用过的字往前排。
- 打错了、没有候选的时候按退格，不要按空格；Fcitx 5（码表引擎 5.1 起）这时按空格会把已打的字母上屏，IBus 不会。

## 卸载

```sh
sudo apt remove ibus-table-stroke-haifeng5 ibus-table-stroke-haifeng10      # Debian、Ubuntu
sudo dnf remove ibus-table-stroke-haifeng5 ibus-table-stroke-haifeng10      # Fedora
sudo zypper remove ibus-table-stroke-haifeng5 ibus-table-stroke-haifeng10   # openSUSE
```

## 码表、打包和测试

- 两张码表由 `tools/export_linux.py` 从全表生成：每个字的正码、容错码都收，超过六笔的字另有前五笔加末笔的六码；候选的先后按 `tools/char_order.txt`。
- 打包脚本是 `tools/package_linux.sh`，需要 ibus-table、libime-bin、dpkg-deb 和 rpm。Fcitx 5 码表用 libime 1.1.2 以前的 `libime_tabledict` 编成旧格式：之后的版本写的新格式，Debian 12、Ubuntu 22.04 的 libime 读不出，旧格式则新旧都能读。
- 自动构建（`.github/workflows/linux.yml`）在 Ubuntu 22.04、24.04、26.04，Debian 12、13、sid，Fedora 43、最新版、rawhide，openSUSE Leap 16.0、Tumbleweed 的容器里逐一实测（`tools/test_linux_packages.sh`）：装上四个包，核对文件和输入法列表；用本机的 ibus-table、libime 把码表读出来，与源文件逐条比对；在真的 IBus、Fcitx 5 里打字，核对候选、上屏和预编辑区（`tools/linux_ui_test.py`）；最后卸载，查有无残留。
- 图标与海峰五笔同一画法，标志中间的斜竖上端出头；海峰笔画深绿底，海峰十画紫底。Fcitx 5 另装 16 到 128 像素各尺寸单独对齐像素的 PNG。
