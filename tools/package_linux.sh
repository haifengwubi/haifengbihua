#!/usr/bin/env bash
# 生成海峰笔画输入法的 Linux 安装包，四个包各出 deb 和 rpm：
#   ibus-table-stroke-haifeng          海峰笔画：简化码表 stroke-haifeng5，IBus（ibus-table）用
#   fcitx5-table-stroke-haifeng        海峰笔画：简化码表 stroke-haifeng5，Fcitx 5 用
#   ibus-table-stroke-haifeng-plus     海峰十画：全息码表 stroke-haifeng10，IBus 用
#   fcitx5-table-stroke-haifeng-plus   海峰十画：全息码表 stroke-haifeng10，Fcitx 5 用
# 前两个是常规的包，后两个单独提供。发行版里没有同名的文件，不用改名挪开，也不取代别的包。
#
# 码表由 tools/export_linux.py 从全表现生成，不进仓库。
# 依赖：python3、ibus-table（ibus-table-createdb）、libime-bin（libime_tabledict）、dpkg-deb；出 rpm 还需要 rpm（rpmbuild）。
# Fcitx 5 码表要用 libime 1.1.2 以前的 libime_tabledict 编：之后的版本写 zstd 压缩的新格式（版本 2），
# Debian 12、Ubuntu 22.04 等发行版的 libime 读不出；旧格式（版本 1）新旧 libime 都能读。环境变量 LIBIME_TABLEDICT
# 可以指定用哪个命令编，CI 里用 Ubuntu 22.04 容器里的（见 .github/workflows/linux.yml）。
# 包的版本号默认取全表第一行的版本号，可用环境变量 PKG_VERSION 另给。
# 产物放在 build/release/，文件名不带版本号。装好以后的实测见 tools/test_linux_packages.sh。
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
TABLE_VERSION="$(sed -n '1s/^# 全汉字笔画码表 //p' 全汉字笔画码表.txt)"
VERSION="${PKG_VERSION:-$TABLE_VERSION}"
B="$ROOT/build"
OUT="$B/release"
MAINT="SUN Haifeng <okuc@163.com>"
HOME_URL="https://github.com/haifengwubi/haifengbihua"
PNG_SIZES="16 22 24 32 48 64 128"
LIBIME_TABLEDICT="${LIBIME_TABLEDICT:-libime_tabledict}"
[ -n "$VERSION" ] || { echo "取不到版本号" >&2; exit 1; }

rm -rf "$B"
mkdir -p "$OUT" "$B/ibus" "$B/fcitx5"
python3 -I tools/export_linux.py --out "$B/linux"

# ---- 编译码表
for n in stroke-haifeng5 stroke-haifeng10; do
  ibus-table-createdb -n "$B/ibus/$n.db" -s "$B/linux/ibus/$n.txt"
  $LIBIME_TABLEDICT "$B/linux/fcitx5/$n.txt" "$B/fcitx5/$n.main.dict"
  ver=$(od -An -tx1 -j4 -N4 "$B/fcitx5/$n.main.dict" | tr -d ' \n')
  if [ "$ver" != 00000001 ] && [ -z "${ALLOW_NEW_LIBIME_FORMAT:-}" ]; then
    echo "Fcitx 5 码表是新格式（版本 $ver），Debian 12、Ubuntu 22.04 等的 libime 读不出。" >&2
    echo "请用 libime 1.1.2 以前的 libime_tabledict 编（设 LIBIME_TABLEDICT，见 .github/workflows/linux.yml）；只为本机试用可设 ALLOW_NEW_LIBIME_FORMAT=1。" >&2
    exit 1
  fi
done

# ---- 安装目录树
stage() {  # $1 = 包名
  local root="$B/root-$1"
  mkdir -p "$root/usr/share/doc/$1"
  cp LICENSE "$root/usr/share/doc/$1/copyright"
  cp README.md CHANGELOG.md NOTICE.md "$root/usr/share/doc/$1/"
  echo "$root"
}
ibus_tree() {  # $1 包名 $2 码表名
  local r; r="$(stage "$1")"
  install -Dm644 "$B/ibus/$2.db" "$r/usr/share/ibus-table/tables/$2.db"
  install -Dm644 "icons/$2.svg" "$r/usr/share/ibus-table/icons/$2.svg"
  install -Dm644 "platforms/linux/metainfo/ibus-table-$2.metainfo.xml" "$r/usr/share/metainfo/ibus-table-$2.metainfo.xml"
}
fcitx_tree() {  # $1 包名 $2 码表名
  local r s; r="$(stage "$1")"
  install -Dm644 "$B/fcitx5/$2.main.dict" "$r/usr/share/fcitx5/table/$2.main.dict"
  install -Dm644 "$B/linux/fcitx5/$2.conf" "$r/usr/share/fcitx5/inputmethod/$2.conf"
  install -Dm644 "icons/$2.svg" "$r/usr/share/icons/hicolor/scalable/apps/fcitx-$2.svg"
  for s in $PNG_SIZES; do
    install -Dm644 "icons/linux/$2-$s.png" "$r/usr/share/icons/hicolor/${s}x${s}/apps/fcitx-$2.png"
  done
}
ibus_tree ibus-table-stroke-haifeng stroke-haifeng5
fcitx_tree fcitx5-table-stroke-haifeng stroke-haifeng5
ibus_tree ibus-table-stroke-haifeng-plus stroke-haifeng10
fcitx_tree fcitx5-table-stroke-haifeng-plus stroke-haifeng10

ABOUT=" Type a character by its strokes in writing order. The table covers all
 102,379 Han characters, radicals and strokes of Unicode 18.0, single
 characters only. Keys: g h t y n for the five stroke classes"
ABOUT5="$ABOUT.
 海峰笔画：照笔顺一笔一笔地打，只分横竖撇点折五类。收 Unicode 18.0
 全部汉字、部首和笔画，共 102,379 个字符，只有单字。"
ABOUT10="$ABOUT; f j r u b
 for the same strokes when they cross another stroke.
 海峰十画，海峰笔画的全息码版：照笔顺一笔一笔地打，横竖撇点折之外，另记每一笔
 是否与别的笔画相交。收 Unicode 18.0 全部汉字、部首和笔画，共 102,379 个字符，
 只有单字。"

# ---- deb
deb() {  # $1 包名 $2 依赖 $3 简介 $4 说明
  local root="$B/root-$1" work="$B/deb-$1"
  rm -rf "$work"; cp -a "$root" "$work"; mkdir -p "$work/DEBIAN"
  cat > "$work/DEBIAN/control" <<EOF
Package: $1
Version: $VERSION
Architecture: all
Maintainer: $MAINT
Depends: $2
Section: utils
Priority: optional
Homepage: $HOME_URL
Installed-Size: $(du -ks "$root" | cut -f1)
Description: $3
$4
EOF
  (cd "$work" && find usr -type f -print0 | sort -z | xargs -0 md5sum) > "$work/DEBIAN/md5sums"
  dpkg-deb --root-owner-group --build "$work" "$OUT/$1.deb" >/dev/null
}
IBUS_DEP="ibus-table (>= 1.16)"
deb ibus-table-stroke-haifeng "$IBUS_DEP" "Haifeng Stroke input method (five stroke classes) for IBus" "$ABOUT5"
deb fcitx5-table-stroke-haifeng "fcitx5-table" "Haifeng Stroke input method (five stroke classes) for Fcitx 5" "$ABOUT5"
deb ibus-table-stroke-haifeng-plus "$IBUS_DEP" "Haifeng Stroke Plus input method (crossing strokes marked) for IBus" "$ABOUT10"
deb fcitx5-table-stroke-haifeng-plus "fcitx5-table" "Haifeng Stroke Plus input method (crossing strokes marked) for Fcitx 5" "$ABOUT10"

# ---- rpm
rpm_pkg() {  # $1 包名 $2 依赖 $3 简介 $4 说明
  local root="$B/root-$1" top="$B/rpm-$1" files
  mkdir -p "$top"/{SPECS,RPMS,BUILD,BUILDROOT}
  files="%dir /usr/share/doc/$1
$(cd "$root" && find . -type f | sed 's#^\.##' | sort)"
  cat > "$top/SPECS/$1.spec" <<EOF
Name: $1
Version: $VERSION
Release: 1
Summary: $3
License: BSD-3-Clause
URL: $HOME_URL
BuildArch: noarch
Requires: $2
%description
$(echo "$4" | sed 's/^ //')
%install
mkdir -p %{buildroot}
cp -a $root/. %{buildroot}/
%files
$files
EOF
  rpmbuild -bb --quiet --define "_topdir $top" "$top/SPECS/$1.spec"
  cp "$top"/RPMS/noarch/*.rpm "$OUT/$1.rpm"
}
if command -v rpmbuild >/dev/null; then
  rpm_pkg ibus-table-stroke-haifeng "ibus-table >= 1.16" "Haifeng Stroke input method (five stroke classes) for IBus" "$ABOUT5"
  rpm_pkg fcitx5-table-stroke-haifeng "fcitx5-chinese-addons" "Haifeng Stroke input method (five stroke classes) for Fcitx 5" "$ABOUT5"
  rpm_pkg ibus-table-stroke-haifeng-plus "ibus-table >= 1.16" "Haifeng Stroke Plus input method (crossing strokes marked) for IBus" "$ABOUT10"
  rpm_pkg fcitx5-table-stroke-haifeng-plus "fcitx5-chinese-addons" "Haifeng Stroke Plus input method (crossing strokes marked) for Fcitx 5" "$ABOUT10"
else
  echo "未找到 rpmbuild，跳过 rpm 包" >&2
fi

(cd "$OUT" && sha256sum * > SHA256SUMS.txt)
echo "海峰笔画 $VERSION 的 Linux 安装包："
ls -l "$OUT"
