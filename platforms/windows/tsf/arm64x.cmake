# Arm 版 Windows：把输入法 DLL 编成 Arm64X 文件，同一个文件既能载入 Arm64 程序，也能载入 x64、Arm64EC 程序。
# 做法取自微软文档《Build Arm64X binaries》（learn.microsoft.com/windows/arm/arm64x-build）：
#   1. cmake -A ARM64   -DBUILD_AS_ARM64X=ARM64    先编 Arm64 版，链接时用 /LINKREPROFULLPATHRSP 记下全部输入；
#   2. cmake -A ARM64EC -DBUILD_AS_ARM64X=ARM64EC  再编 Arm64EC 版，链接时并入第 1 步的目标文件、库和 .def，
#      以 /machine:arm64x 合成 Arm64X。第 2 步的输出就是 Arm64X 文件。
# 需要 Visual Studio 17.11 及以上的链接器。两次构建的目录须同在一个上级目录下（默认共用 ../arm64x-repro）。

if(DEFINED ARM64X_REPRO_DIR)
    set(arm64ReproDir "${ARM64X_REPRO_DIR}")
else()
    get_filename_component(arm64ReproDir "${CMAKE_BINARY_DIR}/../arm64x-repro" ABSOLUTE)
endif()

function(set_arm64_dependencies n)
    set(REPRO_FILE "${arm64ReproDir}/${n}.rsp")
    if(NOT EXISTS "${REPRO_FILE}")
        message(FATAL_ERROR "找不到 ${REPRO_FILE}：须先以 -DBUILD_AS_ARM64X=ARM64 构建 Arm64 版")
    endif()
    # 响应文件每行一个参数，带不带引号都有可能；只取目标文件、库文件和 /def:，
    # /def: 改成 /defArm64Native:（链接器写出的选项大小写不定）
    file(STRINGS "${REPRO_FILE}" lines)
    set(ARM64_OBJS "")
    set(ARM64_LIBS "")
    set(ARM64_DEF "")
    foreach(line IN LISTS lines)
        string(STRIP "${line}" line)
        string(REPLACE "\"" "" item "${line}")
        if(item MATCHES "^[/-][dD][eE][fF]:(.+)$")
            list(APPEND ARM64_DEF "/defArm64Native:${CMAKE_MATCH_1}")
        elseif(item MATCHES "^[/-]")
            # 其他选项（/out:、/implib: 等）不要
        elseif(item MATCHES "\\.[oO][bB][jJ]$")
            list(APPEND ARM64_OBJS "${item}")
        elseif(item MATCHES "\\.[lL][iI][bB]$")
            list(APPEND ARM64_LIBS "${item}")
        endif()
    endforeach()
    list(LENGTH ARM64_OBJS objCount)
    list(LENGTH ARM64_LIBS libCount)
    message(STATUS "Arm64X ${n}：并入 Arm64 目标文件 ${objCount} 个、库 ${libCount} 个，导出 ${ARM64_DEF}")
    if(objCount EQUAL 0 OR NOT ARM64_DEF)
        message(FATAL_ERROR "${REPRO_FILE} 里没找到 Arm64 目标文件或 .def")
    endif()
    target_sources(${n} PRIVATE ${ARM64_OBJS})
    target_link_options(${n} PRIVATE /machine:arm64x ${ARM64_DEF} ${ARM64_LIBS})
endfunction()

if("${BUILD_AS_ARM64X}" STREQUAL "ARM64")
    file(MAKE_DIRECTORY "${arm64ReproDir}")
    foreach(n ${ARM64X_TARGETS})
        # 让链接器写出一个列有全部输入（目标文件、.def、库）绝对路径的响应文件
        target_link_options(${n} PRIVATE "/LINKREPROFULLPATHRSP:${arm64ReproDir}/${n}.rsp")
    endforeach()
elseif("${BUILD_AS_ARM64X}" STREQUAL "ARM64EC")
    foreach(n ${ARM64X_TARGETS})
        set_arm64_dependencies(${n})
    endforeach()
else()
    message(FATAL_ERROR "BUILD_AS_ARM64X 只能是 ARM64 或 ARM64EC")
endif()
