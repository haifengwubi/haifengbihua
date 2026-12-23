; 海峰笔画 Windows 安装程序（Inno Setup 6.5 及以上），照搬海峰五笔的安装程序
; 由 GitHub Actions 调用：ISCC /DAppVersion=1.1 platforms\windows\installer.iss
; 版本不变、只重打安装包时：ISCC /DAppVersion=1.1-2 /DFileVersion=1.1.0.2，文件版本的第四位是打包号（取自 RESPIN，见 RELEASING.md）
; 装入并注册输入法 DLL，再把“海峰笔画”加进当前用户的键盘列表（简化码、全息码在设置里选）：
;   x64 版 Windows：x64 版 DLL 供 64 位程序用，x86 版供 32 位程序用；
;   Arm 版 Windows：Arm64X 版 DLL 一个文件同时供 Arm64 程序和 x64 程序用，x86 版供 32 位程序用。
; 与海峰五笔各装各的：安装目录、注册的文本服务、键盘配置、设置、用户数据都分开。

#ifndef AppVersion
  #define AppVersion "0.0"
#endif
#ifndef FileVersion
  #define FileVersion AppVersion
#endif
#define Root "..\.."

[Setup]
AppId={{E9EF3E59-2F75-4842-B5EA-5F05BF554433}
AppName=海峰笔画
AppVersion={#AppVersion}
AppVerName=海峰笔画 {#AppVersion}
AppPublisher=孙海峰
AppPublisherURL=https://okuc.net/haifengbihua/
AppSupportURL=https://github.com/haifengwubi/haifengbihua/issues
DefaultDirName={autopf}\HaifengBihua
DisableProgramGroupPage=yes
DisableDirPage=auto
OutputDir={#Root}\build\windows
OutputBaseFilename=HaifengBihua-Setup
SetupIconFile=tsf\image\hb.ico
UninstallDisplayName=海峰笔画
UninstallDisplayIcon={app}\hb.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
ArchitecturesAllowed=x86compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
CloseApplications=no
ShowLanguageDialog=no
VersionInfoVersion={#FileVersion}
VersionInfoCompany=孙海峰
VersionInfoDescription=海峰笔画安装程序
VersionInfoCopyright=© 孙海峰，以 BSD 三条款许可发布

[Languages]
Name: "chs"; MessagesFile: "ChineseSimplified.isl"

[Messages]
FinishedLabel=海峰笔画已经装好。按 Win+空格 切换输入法，选“海峰笔画”。%n%n简化码、全息码和键位在设置里选：右键单击任务栏上的“中/英”图标，或在开始菜单里打开“海峰笔画设置”。%n%n如果输入法列表里没有，请到“设置 → 时间和语言”里添加：Windows 11 在“语言和区域 → 中文（简体）→ 语言选项 → 键盘 → 添加键盘”，Windows 10 在“语言 → 中文（中华人民共和国）→ 选项 → 添加键盘”。

[Files]
Source: "{#Root}\build\windows\x64\Release\HaifengBihua.dll"; DestDir: "{app}\x64"; Flags: ignoreversion regserver restartreplace uninsrestartdelete 64bit; Check: Is64BitInstallMode and not IsArm64
Source: "{#Root}\build\windows\arm64ec\Release\HaifengBihua.dll"; DestDir: "{app}\arm64x"; Flags: ignoreversion regserver restartreplace uninsrestartdelete 64bit; Check: Is64BitInstallMode and IsArm64
Source: "{#Root}\build\windows\x86\Release\HaifengBihua.dll"; DestDir: "{app}\x86"; Flags: ignoreversion regserver restartreplace uninsrestartdelete 32bit
Source: "{#Root}\build\windows\x64\Release\hfbh-setup.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: Is64BitInstallMode and not IsArm64
Source: "{#Root}\build\windows\arm64\Release\hfbh-setup.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: Is64BitInstallMode and IsArm64
Source: "{#Root}\build\windows\x86\Release\hfbh-setup.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: not Is64BitInstallMode
Source: "{#Root}\build\windows\x64\Release\hfbh-settings.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: Is64BitInstallMode and not IsArm64
Source: "{#Root}\build\windows\arm64\Release\hfbh-settings.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: Is64BitInstallMode and IsArm64
Source: "{#Root}\build\windows\x86\Release\hfbh-settings.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: not Is64BitInstallMode
; 两张码表由 tools/lookup_ref.py app 从全表生成；输入法首次打笔画时整个读入内存，不占着文件
Source: "{#Root}\build\app\stroke-haifeng5.tsv"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Root}\build\app\stroke-haifeng10.tsv"; DestDir: "{app}"; Flags: ignoreversion
Source: "tsf\image\hb.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Root}\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "tsf\LICENSE-SampleIME.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "LICENSE-ChineseSimplified.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\海峰笔画设置"; Filename: "{app}\hfbh-settings.exe"; IconFilename: "{app}\hb.ico"; Comment: "简化码、全息码、键位、候选窗、切换键等设置"

[Run]
Filename: "{app}\hfbh-setup.exe"; Parameters: "/install"; Flags: runhidden runasoriginaluser waituntilterminated; StatusMsg: "正在把海峰笔画加入键盘列表……"

[UninstallRun]
Filename: "{app}\hfbh-setup.exe"; Parameters: "/uninstall"; Flags: runhidden waituntilterminated; RunOnceId: "RemoveKeyboards"
