# 海峰笔画 Windows 输入法（TSF 文本服务），外壳照搬海峰五笔；查码和打字规则在 ../core
#   cmake -S platforms/windows/tsf -B build/windows/x64 -A x64
#   cmake --build build/windows/x64 --config Release
# Arm 版 Windows 用 Arm64X 文件（Arm64 程序与 x64 程序共用一个 DLL），分两步构建，见 arm64x.cmake：
#   cmake -S platforms/windows/tsf -B build/windows/arm64 -A ARM64 -DBUILD_AS_ARM64X=ARM64
#   cmake --build build/windows/arm64 --config Release
#   cmake -S platforms/windows/tsf -B build/windows/arm64ec -A ARM64EC -DBUILD_AS_ARM64X=ARM64EC
#   cmake --build build/windows/arm64ec --config Release --target HaifengBihua
cmake_minimum_required(VERSION 3.20)
project(HaifengBihua LANGUAGES CXX RC)

# 版本号取自仓库根目录《全汉字笔画码表》的第一行“# 全汉字笔画码表 1.1”
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../../../全汉字笔画码表.txt" HFBH_FIRST_LINE LIMIT_COUNT 1 ENCODING UTF-8)
string(REGEX MATCH "([0-9]+)\\.([0-9]+)(\\.([0-9]+))?$" HFBH_VERSION "${HFBH_FIRST_LINE}")
if(NOT HFBH_VERSION)
    message(FATAL_ERROR "全汉字笔画码表.txt 第一行取不到版本号：${HFBH_FIRST_LINE}")
endif()
set(HFBH_PATCH "${CMAKE_MATCH_4}")
if(HFBH_PATCH STREQUAL "")
    set(HFBH_PATCH 0)
endif()
set(HFBH_VERSION_COMMA "${CMAKE_MATCH_1},${CMAKE_MATCH_2},${HFBH_PATCH}")

# 版本不变、只重打 Windows 安装包时，../RESPIN 写成“版本:打包号”，打包号从 2 起；版本一换，自动作废（见 RELEASING.md）。
# 重打过的，版本显示成 1.1-2，文件版本的第四位也是打包号
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../RESPIN" HFBH_RESPIN LIMIT_COUNT 1)
string(REGEX REPLACE ":.*" "" HFBH_RESPIN_VERSION "${HFBH_RESPIN}")
string(REGEX REPLACE ".*:" "" HFBH_RESPIN_NUMBER "${HFBH_RESPIN}")
if("${HFBH_RESPIN_VERSION}" STREQUAL "${HFBH_VERSION}")
    set(HFBH_VERSION_COMMA "${HFBH_VERSION_COMMA},${HFBH_RESPIN_NUMBER}")
    set(HFBH_VERSION "${HFBH_VERSION}-${HFBH_RESPIN_NUMBER}")
else()
    set(HFBH_VERSION_COMMA "${HFBH_VERSION_COMMA},0")
endif()
message(STATUS "海峰笔画 ${HFBH_VERSION}（${HFBH_VERSION_COMMA}）")
configure_file(hfbh_version.h.in "${CMAKE_CURRENT_BINARY_DIR}/hfbh_version.h" @ONLY)

# 静态链接 C 运行库：输入法 DLL 会被载入各种程序，不能依赖目标机器装了 VC 运行库
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CORE "${CMAKE_CURRENT_SOURCE_DIR}/../core")

set(SOURCES
    ActiveLanguageProfileNotifySink.cpp BaseWindow.cpp
    CandidateListUIPresenter.cpp CandidateRenderer.cpp CandidateWindow.cpp Compartment.cpp Composition.cpp
    CompositionProcessorEngine.cpp DisplayAttribute.cpp
    DisplayAttributeInfo.cpp DisplayAttributeProvider.cpp DllMain.cpp EditSession.cpp EndComposition.cpp
    EnumDisplayAttributeInfo.cpp FunctionProviderSink.cpp
    GetTextExtentEditSession.cpp Globals.cpp HfbhData.cpp HfbhEngine.cpp HfbhSettings.cpp KeyEventSink.cpp
    KeyHandler.cpp KeyHandlerEditSession.cpp LangBarMenu.cpp LanguageBar.cpp RegKey.cpp
    Register.cpp SampleIME.cpp SampleIMEBaseStructure.cpp Server.cpp
    StartComposition.cpp TextEditSink.cpp TfInputProcessorProfile.cpp
    TfTextLayoutSink.cpp ThreadFocusSink.cpp ThreadMgrEventSink.cpp
    ${CORE}/StrokeCore.cpp
)

add_library(HaifengBihua SHARED ${SOURCES} HaifengBihua.rc HaifengBihua.def)
target_include_directories(HaifengBihua PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}" "${CORE}")
target_compile_definitions(HaifengBihua PRIVATE UNICODE _UNICODE _WINDOWS _USRDLL NDEBUG)
target_compile_options(HaifengBihua PRIVATE /utf-8 /W3 /EHsc /GS /wd4996)
# 候选窗用 Direct2D、DirectWrite 绘制，圆角与边框色交给 DWM
target_link_libraries(HaifengBihua PRIVATE shlwapi advapi32 user32 gdi32 ole32 oleaut32 uuid imm32 shell32 d2d1 dwrite dwmapi)
set_property(TARGET HaifengBihua APPEND_STRING PROPERTY LINK_FLAGS " /DYNAMICBASE /NXCOMPAT")

# 安装时把“海峰笔画”加进用户的键盘列表（已在列表里就不动）
add_executable(hfbh-setup hfbh-setup.cpp)
target_compile_definitions(hfbh-setup PRIVATE UNICODE _UNICODE)
target_compile_options(hfbh-setup PRIVATE /utf-8 /W3)
set_target_properties(hfbh-setup PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE")

# 设置程序：外观、笔画、输入三页，与输入法共用设置和数据代码
add_executable(hfbh-settings WIN32 settings/SettingsApp.cpp settings/settings.rc settings/settings.manifest
    HfbhSettings.cpp HfbhData.cpp)
target_include_directories(hfbh-settings PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/settings" "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(hfbh-settings PRIVATE UNICODE _UNICODE NDEBUG)
target_compile_options(hfbh-settings PRIVATE /utf-8 /W3 /EHsc /wd4996)
target_link_libraries(hfbh-settings PRIVATE comctl32 shell32 ole32 advapi32 user32 gdi32)

# 查码和打字规则的自检：读两张码表，跑完 tests/lookup_cases.tsv 和规格第八节的例子（与 macOS 版的 --selftest 同样的项目）
add_executable(hfbh-coretest ${CORE}/CoreSelfTest.cpp ${CORE}/StrokeCore.cpp)
target_include_directories(hfbh-coretest PRIVATE "${CORE}")
target_compile_options(hfbh-coretest PRIVATE /utf-8 /W3 /EHsc)

# 自检：码表读入、调频记录、设置、候选窗排版与绘制（构建时运行，不随安装包发布）
add_executable(hfbh-selftest test/selftest.cpp CandidateRenderer.cpp HfbhSettings.cpp HfbhData.cpp HfbhEngine.cpp ${CORE}/StrokeCore.cpp)
target_include_directories(hfbh-selftest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}" "${CORE}")
target_compile_definitions(hfbh-selftest PRIVATE UNICODE _UNICODE NDEBUG)
target_compile_options(hfbh-selftest PRIVATE /utf-8 /W3 /EHsc /wd4996)
target_link_libraries(hfbh-selftest PRIVATE d2d1 dwrite shell32 ole32 advapi32 user32 gdi32)

# 载入测试：装好后分别以 x86、x64、Arm64 版运行，检查各类程序里输入法能否载入、激活（CI 用，不随安装包发布）
add_executable(hfbh-loadtest test/loadtest.cpp)
target_compile_definitions(hfbh-loadtest PRIVATE UNICODE _UNICODE NDEBUG)
target_compile_options(hfbh-loadtest PRIVATE /utf-8 /W3 /EHsc)
target_link_libraries(hfbh-loadtest PRIVATE ole32 oleaut32 uuid)

# 打字测试：装好后运行，把按键交给输入法，核对上屏的字（CI 用，不随安装包发布）
add_executable(hfbh-typetest test/typetest.cpp)
target_compile_definitions(hfbh-typetest PRIVATE UNICODE _UNICODE NDEBUG)
target_compile_options(hfbh-typetest PRIVATE /utf-8 /W3 /EHsc)
target_link_libraries(hfbh-typetest PRIVATE ole32 oleaut32 uuid user32)

if(DEFINED BUILD_AS_ARM64X)
    set(ARM64X_TARGETS HaifengBihua)
    include("${CMAKE_CURRENT_SOURCE_DIR}/arm64x.cmake")
endif()
