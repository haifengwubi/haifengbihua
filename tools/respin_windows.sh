#!/usr/bin/env bash
# 版本不变，换掉发布页上这一版的 Windows 安装程序和 SHA256SUMS.txt，再按 CHANGELOG 更新说明。标签和别的文件不动。
# 由 .github/workflows/respin-windows.yml 调用，用到 gh（要有写发布页的权限）和 python3。
# 用法：tools/respin_windows.sh 新安装程序所在的目录
set -euo pipefail
NEW="$(cd "$1" && pwd)"
cd "$(dirname "$0")/.."
VERSION="$(head -n1 全汉字笔画码表.txt | sed -n 's/^# 全汉字笔画码表 \([0-9][0-9.]*\)$/\1/p')"
[ -n "$VERSION" ] || { echo "全表第一行没有版本号" >&2; exit 1; }
TAG="v$VERSION"
F=HaifengBihua-Setup.exe
T="$(mktemp -d)"
mkdir "$T/old" "$T/new"

# 安装程序的文件版本，四位，如 1.1.0.2；第四位是打包号，没有重打过的是 0
file_version() {
  python3 -I - "$1" <<'PY'
import struct, sys
data = open(sys.argv[1], 'rb').read()
at = data.index(struct.pack('<II', 0xFEEF04BD, 0x00010000))     # 版本资源 VS_FIXEDFILEINFO 的开头
high, low = struct.unpack_from('<II', data, at + 8)
print('%d.%d.%d.%d' % (high >> 16, high & 0xFFFF, low >> 16, low & 0xFFFF))
PY
}

gh release download "$TAG" -D "$T/old" -p "$F" -p SHA256SUMS.txt
(cd "$T/old" && sha256sum --quiet --strict --ignore-missing -c SHA256SUMS.txt)

# 打包号要比发布页上的大，版本要相同
was="$(file_version "$T/old/$F")"
now="$(file_version "$NEW/$F")"
want="$(python3 -I -c 'import sys; print(".".join((sys.argv[1].split(".") + ["0"])[:3]))' "$VERSION")"
[ "${was%.*}" = "$want" ] && [ "${now%.*}" = "$want" ] || { echo "发布页上是 $was，新的是 $now，版本应为 $VERSION" >&2; exit 1; }
[ "${now##*.}" -gt "${was##*.}" ] || { echo "发布页上已经是 $was，新的是 $now，不用换" >&2; exit 1; }
FULL="$VERSION-${now##*.}"

# 校验清单只换这一行
cp "$NEW/$F" "$T/new/"
while read -r sum name; do
  if [ "$name" = "$F" ]; then sum="$(sha256sum "$T/new/$F" | cut -d' ' -f1)"; fi
  printf '%s  %s\n' "$sum" "$name"
done < "$T/old/SHA256SUMS.txt" > "$T/new/SHA256SUMS.txt"
(cd "$T/new" && sha256sum --strict --ignore-missing -c SHA256SUMS.txt)
[ "$(diff "$T/old/SHA256SUMS.txt" "$T/new/SHA256SUMS.txt" | grep -c '^>')" = 1 ] || { echo "校验清单应当只变一行" >&2; exit 1; }

python3 tools/release_notes.py "$VERSION" > "$T/notes.md"
grep -qF "$FULL" "$T/notes.md" || { echo "CHANGELOG 里还没有写 $FULL 换了什么" >&2; exit 1; }

gh release upload "$TAG" "$T/new/$F" "$T/new/SHA256SUMS.txt" --clobber
gh release edit "$TAG" --notes-file "$T/notes.md"
echo "$TAG 的 Windows 安装程序：$was 换成 $now"
