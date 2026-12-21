#!/bin/bash
# 海峰笔画 macOS 安装脚本
#
# 用法（在“终端”里运行）：
#   curl -fsSL https://okuc.net/haifengbihua/mac.sh | bash
#
# 先从 okuc.net 下载最新版，下不到再从 GitHub 下载；核对 SHA-256 无误后，
# 由程序自己装到 ~/Library/Input Methods，启用并切换到“海峰笔画”（与双击安装是同一段代码）。
# 用终端下载的文件不带“来自互联网”的标记，所以不会被系统拦下。
# 检查时可以用环境变量 HFBH_BASE 指定别处的下载目录，里面要有安装包和 SHA256SUMS.txt。
set -euo pipefail

# 从一处下载安装包和校验清单，校验值相符才算成功
fetch() {
  curl -fL --connect-timeout 10 --retry 2 --progress-bar -o "$tmp/$file" "$1/$file" || return 1
  curl -fsSL --connect-timeout 10 --retry 2 -o "$tmp/SHA256SUMS.txt" "$1/SHA256SUMS.txt" || return 1
  want=$(awk -v f="$file" '$2 == f {print $1}' "$tmp/SHA256SUMS.txt")
  got=$(shasum -a 256 "$tmp/$file" | awk '{print $1}')
  [ -n "$want" ] && [ "$want" = "$got" ]
}

main() {
  file=HaifengBihua-macOS.zip
  if [ "$(uname -s)" != Darwin ]; then
    echo "这个脚本只用于 macOS。" >&2
    exit 1
  fi
  if [ "$(sw_vers -productVersion | cut -d. -f1)" -lt 11 ]; then
    echo "海峰笔画需要 macOS 11 或更新的系统。" >&2
    exit 1
  fi
  tmp=$(mktemp -d)
  trap 'rm -rf "$tmp"' EXIT

  echo "正在下载海峰笔画……"
  if [ -n "${HFBH_BASE:-}" ]; then
    fetch "$HFBH_BASE" || { echo "下载失败，或文件校验不符：$HFBH_BASE" >&2; exit 1; }
  elif fetch https://okuc.net/haifengbihua/download; then
    :
  elif echo "改从 GitHub 下载……" && fetch https://github.com/haifengwubi/haifengbihua/releases/latest/download; then
    :
  else
    echo "下载失败，或文件校验不符。请稍后重试，或到主页手动下载。" >&2
    exit 1
  fi
  ditto -x -k "$tmp/$file" "$tmp"
  if [ ! -x "$tmp/HaifengBihua.app/Contents/MacOS/HaifengBihua" ]; then
    echo "下载的文件不完整，请重试。" >&2
    exit 1
  fi
  "$tmp/HaifengBihua.app/Contents/MacOS/HaifengBihua" --self-install </dev/null
}

# 放在最后：脚本没有下载完整时，什么也不做
main
