# Windows

源码在 `tsf/` 和 `core/`。外壳（`tsf/`）照搬海峰五笔的 Windows 版，底子是微软官方示例库 Windows-classic-samples 里的 SampleIME（MIT 许可，见 `tsf/LICENSE-SampleIME.txt`）；查码（`core/StrokeCore.cpp` 的 `StrokeTable`）和打字的规则（`StrokeEngine`）是海峰笔画自己的，用标准 C++ 写成，与系统无关，同 macOS 版的 `StrokeTable.swift`、`StrokeEngine.swift` 逐条对应。TSF 文本服务和微软拼音、微软五笔属于同一类系统模块，装好后与它们并列在简体中文的键盘列表里，可以与海峰五笔同时装。

系统要求：Windows 10 或 Windows 11，x64、Arm64 和 32 位（x86）版都能装；安装程序最低要求 Windows 10。GitHub Actions 上每次构建都在 Windows Server 2022、2025（输入法框架与 Windows 10、11 相同）和 Arm 版 Windows 11 上真装一遍；32 位版 Windows 和 Arm 版 Windows 10 没有实测。

- 只有一个键盘配置“海峰笔画”，图标是圆角方块上的标志，与海峰五笔同一个标志，中间的斜竖上端出头；底块左深绿（#1e5f3a）、右紫（#7a3fa8），以斜竖的中线为界，字浅灰白（#e8e8e8）。设置里的“码”选五画（简化码，默认）或十画（全息码），换了从下一个字起生效；与 Linux 上的“海峰笔画”“海峰十画”两个输入法相当。
- 码表是 `stroke-haifeng5.tsv`、`stroke-haifeng10.tsv`，由 `tools/lookup_ref.py app` 从全表生成，装在安装目录；第一次打笔画时读入，一个程序里各窗口共用一份。查码照 `tools/lookup_ref.py` 的规则：正好打完的汉字在前，第一页不满的用还没打完的字补满；正好打完的部首、笔画和符号不进第一页，翻一页就在页首。只有单字。
- 键位（设置里二选一）：
  - 字母（默认）：G H T Y N 打横、竖、撇、点、折，十画另用 F J R U B 打相交的横、竖、撇、点、折；数字键 1 至 9 选本页第几个。
  - 主键盘数字行：1 至 5 打横竖撇点折，十画另用 6 至 0 打相交的；Shift 加数字选字。
  - 两种都是：数字锁定打开时，小键盘的数字也打笔画，小键盘的 + - 移动高亮，回车上屏。空格上屏高亮的候选；竖排时 ↑ ↓ 移动高亮、← → 翻页，横排时反过来，`-` `=`、PageUp PageDown 翻页；退格删掉最后一笔；Esc、回车清掉已打的码。五画时相交的五个键不是笔画键。
- 已打的码在预编辑区写成笔形。候选窗（照搬海峰五笔：Direct2D、DirectWrite 绘制，生僻字自动换用别的字体，跟随系统深浅色和强调色，高对比度时用系统配色）默认竖排、每页 9 个；候选旁边用小字写还没打的那一段码，太长的只写前 8 笔，取用的是六码时写成“还没打的前几笔…末笔”。十画里相交的笔画加“+”：“十”是“一+丨+”；五画里只有“一丨”，没有相交的标记。鼠标可以点选候选、点翻页箭头。
- 已打的码在码表里一个字也对不上，就不收这一笔（可以出提示音，默认关）。打码中按了不是笔画键的字母、数字、Tab、功能键等，什么也不发生；带 Ctrl、Alt、Win 的组合键交给程序，已打的码清掉，不上屏。切换输入法、切换程序、点到别处，也清掉已打的码，不上屏。
- 标点、中英文切换、全半角照海峰五笔：默认出全角中文标点，数字后的句号、逗号、冒号保持英文；书名号按层次出，外层《》，里层〈〉；打码中按标点，先上屏高亮的候选，再出标点；新打开的程序里，一开始是中文状态；单按 Shift 切换中英文（或单按 Ctrl、不用；切换时已打的码作为字母上屏或清掉）；Shift+空格切换全半角；Ctrl+. 切换中英文标点。英文状态下所有键原样交给程序。
- 调频默认打开：记的是字用过几次，不分码、不分表；用过的字排到它那一段的前面，但越不出那一段。记录在 `%APPDATA%\HaifengBihua\freq.txt`、`freq.log`：汇总文件加流水文件，在具名互斥量里读写，多个程序同时打字也互相可见、不会覆盖。
- 设置程序 `hfbh-settings.exe`（`tsf/settings/`）：外观（候选窗方向、字体、字号、每页个数、深浅色）、笔画（码、键位、提示音、调频）、输入（中英文切换、半角标点）三页，选项与 macOS 版一致。设置存于 `HKCU\Software\HaifengBihua`，只写改动过的项；输入法至多每秒重读一次，改了马上生效。开始菜单有“海峰笔画设置”，右键单击任务栏的“中/英”图标也能打开，系统的键盘“选项”按钮（`ITfFnConfigure`）同样会打开它。右键菜单另有中文输入、全角字符、中文标点三个开关和“打开主页”。

## 构建

需要 Visual Studio 2022（含 C++ 桌面开发）、CMake 和 Python 3：

```bat
python tools\lookup_ref.py app build\app
cmake -S platforms\windows\tsf -B build\windows\x64 -A x64
cmake --build build\windows\x64 --config Release
cmake -S platforms\windows\tsf -B build\windows\x86 -A Win32
cmake --build build\windows\x86 --config Release
"%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" /DAppVersion=1.1 platforms\windows\installer.iss
```

生成 `build\windows\HaifengBihua-Setup.exe`。版本号取自《全汉字笔画码表》的第一行。GitHub Actions 的 `Windows` 流程做的就是这几步，另外：

- `hfbh-coretest build\app tests\lookup_cases.tsv`：读入两张码表核对行数，跑完检验用例和规格第八节的例子，再把所有的键在各种状态下试一遍，核对 Windows 先问“收不收”（`StrokeEngine::Eats`）、再交给打字规则（`Handle`）时两边的回答一致。`core/` 的三个文件不依赖 Windows，在别的系统上也能编译了先跑。
- `hfbh-selftest`：与输入法同一套代码读入码表，核对调频记录、设置的默认值，把候选窗的几种样式画成图片。

Arm 版 Windows 用 Arm64X 版 DLL（一个文件同时供 Arm64 程序和 x64 程序载入）：先以 `-A ARM64 -DBUILD_AS_ARM64X=ARM64` 构建，再以 `-A ARM64EC -DBUILD_AS_ARM64X=ARM64EC` 构建，第二次得到的 `HaifengBihua.dll` 即 Arm64X 文件（见 `tsf/arm64x.cmake`，需 Visual Studio 17.11 及以上）。

## 安装程序

`installer.iss`（Inno Setup 6.5 及以上，中文界面文字见 `ChineseSimplified.isl`）：

- 装入并注册输入法 DLL：x64 版 Windows 装 x64 版（`x64\`）和 x86 版（`x86\`）；Arm 版 Windows 装 Arm64X 版（`arm64x\`）和 x86 版，设置程序等也换成 Arm64 原生版。两张码表装在安装目录；
- 在开始菜单放“海峰笔画设置”；
- 以当前用户身份运行 `hfbh-setup.exe /install`：“海峰笔画”不在用户的键盘列表里才加入，已经在的（升级安装）不再调用系统的 `InstallLayoutOrTip`；
- 卸载时先移出键盘列表，再注销 DLL；正在使用中的文件在重启后删除。

升级或卸载时，输入法 DLL 若正被程序使用（用它打过字的程序都会载入它），文件要等重启电脑以后才换掉或删掉，安装程序会提示重启；卸载以后要马上重装，也请先重启。

安装目录、注册的文本服务、键盘配置、设置和用户数据都与海峰五笔分开。GitHub Actions 的 `Windows` 流程构建后，在 x64 版和 Arm 版 Windows 上各真装一遍：核对键盘列表原有的键盘一个不少；用 `hfbh-loadtest`（`tsf/test/loadtest.cpp`）分别以 x86、x64、Arm64 程序载入输入法、调用 `ActivateEx` 并像按 Win+空格 那样切换到海峰笔画；用 `hfbh-typetest`（`tsf/test/typetest.cpp`）真的打字，核对上屏的字；核对升级安装不改动键盘列表、卸载干净；再与海峰五笔的最新正式版同时装，核对两个都在，卸掉一个，另一个照常。

## 代码签名

安装程序没有代码签名，安装时 SmartScreen 会提示“Windows 已保护你的电脑”，点“更多信息 → 仍要运行”即可。

## 固定标识（发布以后不能改）

- 文本服务 CLSID：`{E9EF3E59-2F75-4842-B5EA-5F05BF554433}`（安装程序的 AppId 也用它）
- 键盘配置“海峰笔画”：`{B97D57C0-1AA9-4B9C-B816-327CE4522A3B}`
- 保留键：单按 Shift 切换中英文 `{B30D7988-0355-4211-BDF0-2FAEFC686502}`，单按 Ctrl 切换中英文 `{9EE4A86E-3DA8-4786-9A5F-3CF33407EA5B}`，全角、半角 `{3F9F74D5-348F-4F67-9450-CB497FF44C6F}`，中英文标点 `{D8EB0A46-69CB-4F88-BC4A-9CF051F7674F}`
- 隔间：全角、半角 `{F1195FFC-9C39-40C6-B828-EC074F5FFD7A}`，中英文标点 `{DC75912E-B0E9-4C03-B30C-9C24A476D9F2}`
- 语言栏按钮：中英文 `{B97269C4-ADAE-4077-BBF5-504727BC0AE6}`，全角、半角 `{D7FCD71A-27EC-4235-B53B-CAD46D9DDADF}`，标点 `{3E47E934-1EC2-464E-9170-22811BFEE1CD}`
- 显示属性：正在打的码 `{454A693F-C243-4601-85B2-D3B686934BC3}`，已转换 `{D11EE5D2-22D3-447D-8CD2-0C8EA6916E44}`
- 候选窗 UI 元素：`{3ED3B5F6-D76C-445E-8F6A-05AEFF39A99A}`
- 安装目录 `%ProgramFiles%\HaifengBihua`，注册表键 `HKCU\Software\HaifengBihua`，用户数据目录 `%APPDATA%\HaifengBihua`

这些标识都与海峰五笔的不同。
