#!/bin/bash
# 在 macOS 上编译海峰笔画输入法，生成 build/macos/HaifengBihua-macOS.zip。
# 需要 Xcode 命令行工具和 python3。没有苹果开发者证书，只做临时签名（ad hoc）。
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
src="$root/platforms/macos/imk"
out="$root/build/macos"
app="$out/HaifengBihua.app"
# 版本号取自全表第一行，构建号取自 CHANGELOG 里这一版的日期
version=$(sed -n '1s/^# 全汉字笔画码表 //p' "$root/全汉字笔画码表.txt")
build=$(sed -n "s/^## ${version//./\\.}（\([0-9]\{4\}\)-\([0-9]\{2\}\)-\([0-9]\{2\}\)）.*/\1\2\3/p" "$root/CHANGELOG.md" | head -n1)
[ -n "$version" ] && [ -n "$build" ] || { echo "取不到版本号或日期" >&2; exit 1; }

rm -rf "$out"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"

# 编译 Apple 芯片和 Intel 两套，合成通用二进制
for arch in arm64 x86_64; do
  xcrun swiftc -O -whole-module-optimization -module-name HaifengBihua \
    -target "$arch-apple-macos11.0" \
    -framework Cocoa -framework InputMethodKit -framework Carbon \
    -o "$out/HaifengBihua-$arch" "$src"/Sources/*.swift
done
lipo -create -output "$app/Contents/MacOS/HaifengBihua" "$out/HaifengBihua-arm64" "$out/HaifengBihua-x86_64"
rm "$out/HaifengBihua-arm64" "$out/HaifengBihua-x86_64"

sed -e "s/@VERSION@/$version/" -e "s/@BUILD@/$build/" "$src/Info.plist" > "$app/Contents/Info.plist"
printf 'APPL????' > "$app/Contents/PkgInfo"
cp -R "$src/Resources/." "$app/Contents/Resources/"
# 程序用码表由 tools/lookup_ref.py 从全表生成；检验用例一并放进去，自检用
python3 "$root/tools/lookup_ref.py" app "$out/dist"
cp "$out/dist/stroke-haifeng5.tsv" "$out/dist/stroke-haifeng10.tsv" "$root/tests/lookup_cases.tsv" "$app/Contents/Resources/"
cp "$root/LICENSE" "$app/Contents/Resources/LICENSE.txt"

plutil -lint "$app/Contents/Info.plist" "$app"/Contents/Resources/*.lproj/InfoPlist.strings
"$app/Contents/MacOS/HaifengBihua" --selftest

codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict --verbose=2 "$app"

(cd "$out" && ditto -c -k --sequesterRsrc --keepParent HaifengBihua.app HaifengBihua-macOS.zip)
ls -l "$out"
