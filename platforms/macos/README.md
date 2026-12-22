# macOS

源码在 `imk/`，用 Swift 写成，依靠苹果的 InputMethodKit 框架运行，和系统自带的中文输入法属于同一类模块。外壳照搬海峰五笔的 macOS 版；查码（`StrokeTable.swift`）和打字的规则（`StrokeEngine.swift`）是海峰笔画自己的。

系统要求：macOS 11（Big Sur）及以后；程序是通用二进制，Apple 芯片和 Intel 芯片的 Mac 都能用。GitHub Actions 上每次构建都在 macOS 15、26 上跑自检和安装，Apple 芯片、Intel 各测一遍。

- 程序包 `HaifengBihua.app` 只有一个输入模式“海峰笔画”，归在简体中文下，可以与海峰五笔同时装。设置里的“码”选五画（简化码，默认）或十画（全息码），换了从下一个字起生效；与 Linux 上的“海峰笔画”“海峰十画”两个输入法相当。菜单栏图标是圆角方块里镂空的标志，与海峰五笔同一个标志，中间的斜竖上端出头；作为模板图随菜单栏深浅色变化。
- 码表是 `stroke-haifeng5.tsv`、`stroke-haifeng10.tsv`，由 `tools/lookup_ref.py app` 从全表生成，首次用到时读入。查码照 `tools/lookup_ref.py` 的规则：正好打完的汉字在前，第一页不满的用还没打完的字补满；正好打完的部首、笔画和符号不进第一页，翻一页就在页首。只有单字。
- 键位（设置里二选一）：
  - 字母（默认）：G H T Y N 打横、竖、撇、点、折，十画另用 F J R U B 打相交的横、竖、撇、点、折；数字键 1 至 9、0 选本页第几个。
  - 主键盘数字行：1 至 5 打横竖撇点折，十画另用 6 至 0 打相交的；Shift 加数字选字。
  - 两种都是：小键盘的数字也打笔画，小键盘的 + - 移动高亮，回车上屏。空格上屏高亮的候选；横排时 ← → 移动高亮、↑ ↓ 翻页，竖排时反过来，`-` `=`、PageUp PageDown 翻页；退格删掉最后一笔；Esc、回车清掉已打的码。五画时相交的五个键不是笔画键。
- 已打的码显示成笔形，候选旁边写还没打的那一段码，太长的只写前 8 笔，取用的是六码时写成“还没打的前几笔…末笔”。十画里相交的笔画加“+”：“十”是“一+丨+”；五画里只有“一丨”，没有相交的标记。
- 已打的码在码表里一个字也对不上，就不收这一笔（可以出提示音，默认关）。打码中按了不是笔画键的字母、数字，什么也不发生；带 Command、Control、Option 的组合键交给程序，已打的码清掉，不上屏。
- 标点、中英文切换照海峰五笔：默认出全角中文标点，数字后的句号、逗号、冒号保持英文；书名号按层次出，外层《》，里层〈〉；打码中按标点，先上屏高亮的候选，再出标点；单按 Shift 切换中英文（或单按 Control、不用）。
- 调频默认打开：记的是字用过几次，不分码、不分表；用过的字排到它那一段的前面，但越不出那一段。记录在 `~/Library/Application Support/HaifengBihua/`。
- 设置窗口：菜单栏输入法菜单 →“海峰笔画设置…”。分外观（候选窗方向、字体、字号、每页个数、深浅色；默认竖排、每页 9 个）、笔画（码、键位、提示音、调频）、输入（中英文切换、半角标点）三页，改动即时生效。

### 安装

没有苹果开发者证书，程序只做临时签名，只装到当前用户名下（`~/Library/Input Methods`），不需要管理员权限。装法有两种：

一、在“终端”里运行：

```sh
curl -fsSL https://okuc.net/haifengbihua/mac.sh | bash
```

脚本（本目录的 `install.sh`）从 okuc.net 下载最新版，下不到再从 GitHub 下载，核对 SHA-256 以后安装。用终端下载的文件不带“来自互联网”的标记，不会被系统拦下。

二、下载 `HaifengBihua-macOS.zip`，解压后双击“海峰笔画”。程序发现自己不在输入法文件夹里，就会问一句，然后把自己装进 `~/Library/Input Methods`（有旧版的先停掉、替换），去掉“来自互联网”的隔离标记，向系统注册、启用并切换到“海峰笔画”，最后弹窗告知结果。经浏览器下载的文件第一次打开会被系统拦下：到“系统设置 → 隐私与安全性”，在页面下方点“仍要打开”，再打开一次即可。

程序本身还支持：

- `HaifengBihua --status`：列出系统里登记的海峰笔画输入模式及其状态；
- `HaifengBihua --uninstall`：停用海峰笔画，之后删除程序包、注销重新登录即彻底移除；
- `HaifengBihua --selftest`：读入两张码表核对行数，跑完检验用例 `tests/lookup_cases.tsv`（程序包里带着一份）和按键的例子，构建时用；
- `HaifengBihua --self-install`：与双击安装相同，只是不弹窗，终端安装用的就是它。

### 构建

在装有 Xcode 命令行工具的 Mac 上运行 `platforms/macos/build.sh`，生成 `build/macos/HaifengBihua-macOS.zip`（Apple 芯片与 Intel 通用）。GitHub Actions 的 `macOS` 流程做的就是这一步。

菜单栏图标 `imk/Resources/hb.pdf` 与程序包图标 `imk/Resources/HaifengBihua.icns`，由海峰五笔仓库（haifengwubi/haifengwubi）的 `tools/make_bihua_icons.py` 生成：中间的斜竖上端出头；程序包图标的底块左深绿 #1e5f3a、右紫 #7a3fa8，以斜竖的中线为界，字 #e8e8e8。

### 固定标识（发布以后不能改）

- 程序包标识：`com.haifengbihua.inputmethod.HaifengBihua`
- 输入模式：`com.haifengbihua.inputmethod.HaifengBihua.stroke`
- 连接名：`HaifengBihua_1_Connection`
