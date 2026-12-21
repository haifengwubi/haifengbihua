#!/usr/bin/env bash
# 在发行版的容器里实测海峰笔画的四个 Linux 安装包（CI 里以 root 身份运行，见 .github/workflows/linux.yml）。
#
#   1. 装 IBus 的两个包：文件齐全；ibus-table 列出两个输入法，名称、状态栏符号、图标对；
#      装好的码表与源文件逐条一致；ibus-table 默认显示全部字符（模式 4）。
#   2. 装 Fcitx 5 的两个包：文件齐全；本机的 libime 读得出码表，每个码下的候选和先后与源文件一致。
#   3. 在真的 IBus、Fcitx 5 里打字（tools/linux_ui_test.py）：候选、上屏、预编辑区的笔形、部首的位置、没有候选时按空格。
#      框架或绑定装不上的发行版跳过这一步，并说明。
#   4. 全部卸载，不留残余。
#
# 用法：tools/test_linux_packages.sh 安装包目录 [ibus|fcitx5|ui]（默认全做）
set -euo pipefail

PKGS="$(cd "$1" && pwd)"
WHICH="${2:-all}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T=/usr/share/ibus-table/tables
I=/usr/share/ibus-table/icons
F=/usr/share/fcitx5
IBUS_PKGS="ibus-table-stroke-haifeng ibus-table-stroke-haifeng-plus"
FCITX_PKGS="fcitx5-table-stroke-haifeng fcitx5-table-stroke-haifeng-plus"
. /etc/os-release
echo "== $PRETTY_NAME"

fail() { echo "失败：$*" >&2; exit 1; }
ok() { echo "  ✓ $*"; }
step() { echo; echo "== $*"; }

if command -v apt-get >/dev/null; then
  PM=apt; EXT=deb
  export DEBIAN_FRONTEND=noninteractive
elif command -v dnf >/dev/null; then
  PM=dnf; EXT=rpm
elif command -v zypper >/dev/null; then
  PM=zypper; EXT=rpm
else
  fail "不认识的发行版"
fi

pm() {  # pm 动作 包…；出错时显示包管理器的输出。镜像卡住超时（刷新 5 分钟，装、卸 10 分钟）的，重试一次
  local act=$1 out rc; shift
  echo "  · $PM $act $*"
  out=$(_pm "$act" "$@" 2>&1) && rc=0 || rc=$?
  if [ $rc = 124 ] || [ $rc = 137 ]; then
    echo "  · 超时，重试一次"
    if [ "$PM" = zypper ]; then rm -f /run/zypp.pid /var/run/zypp.pid; fi
    out=$(_pm "$act" "$@" 2>&1) && rc=0 || rc=$?
  fi
  [ $rc = 0 ] || { echo "$out" | tail -n 30 >&2; return 1; }
}
_pm() {
  local act=$1 t=600; shift
  [ "$act" = refresh ] && t=300
  case $PM:$act in
    apt:refresh) timeout -k 10 $t apt-get update -qq ;;
    apt:install) timeout -k 10 $t apt-get install -y -qq --no-install-recommends "$@" ;;
    apt:remove) timeout -k 10 $t apt-get purge -y -qq "$@" ;;
    dnf:refresh) timeout -k 10 $t dnf -q -y makecache ;;
    dnf:install) timeout -k 10 $t dnf -q -y install "$@" ;;
    dnf:remove) timeout -k 10 $t dnf -q -y remove "$@" ;;
    zypper:refresh) timeout -k 10 $t zypper -n -q --gpg-auto-import-keys refresh ;;
    zypper:install) timeout -k 10 $t zypper -n -q install --allow-unsigned-rpm --no-recommends "$@" ;;
    zypper:remove) timeout -k 10 $t zypper -n -q remove "$@" ;;
  esac
}
pkgver() {  # 已装的包的版本
  case $PM in
    apt) dpkg-query -W -f='${Version}' "$1" 2>/dev/null ;;
    *) rpm -q --quiet "$1" 2>/dev/null && rpm -q --qf '%{VERSION}-%{RELEASE}' "$1" ;;
  esac
}
files_of() { for p in "$@"; do echo "$PKGS/$p.$EXT"; done; }

# 源文件：由仓库里的全表现生成，与打包时的一样（装好 python3 以后再生成，见文末）
SRC=/tmp/hfbh-src

# ---------------------------------------------------------------- IBus
engines() {  # ibus-table 列出的笔画输入法：引擎名、显示名、符号、图标
  local exe
  exe=$(sed -n "s/.*<engines exec=['\"]\([^'\"]*\)['\"].*/\1/p" /usr/share/ibus/component/table.xml)
  LC_ALL=C.UTF-8 $exe 2>/dev/null | python3 -c '
import sys, xml.etree.ElementTree as ET
for e in ET.fromstring(sys.stdin.buffer.read()).iter("engine"):
    if "stroke-haifeng" in e.findtext("name"):
        print(e.findtext("name"), e.findtext("longname"), e.findtext("symbol"), e.findtext("icon"))' | sort
}

test_ibus() {
  step "IBus：装 $IBUS_PKGS"
  pm install python3 $(files_of $IBUS_PKGS)
  echo "  ibus-table $(pkgver ibus-table)"
  for n in stroke-haifeng5 stroke-haifeng10; do
    for f in $T/$n.db $I/$n.svg /usr/share/metainfo/ibus-table-$n.metainfo.xml; do [ -f "$f" ] || fail "缺少 $f"; done
  done
  ok "码表、图标、软件信息齐全"
  local want got
  want="table:stroke-haifeng10 Haifeng Stroke Plus 十 $I/stroke-haifeng10.svg
table:stroke-haifeng5 Haifeng Stroke 笔 $I/stroke-haifeng5.svg"
  got=$(engines)
  [ "$got" = "$want" ] || fail "ibus-table 列出的是：$got"
  ok "ibus-table 列出两个输入法，显示名、状态栏符号（笔、十）、图标路径正确"
  python3 - "$T" "$SRC/ibus" <<'PY'
import os, shutil, sqlite3, sys, tempfile
from pathlib import Path
for n in ('stroke-haifeng5', 'stroke-haifeng10'):
    db = sqlite3.connect('file:%s/%s.db?mode=ro' % (sys.argv[1], n), uri=True)
    got = sorted(db.execute('select tabkeys, phrase, freq from phrases'))
    text = Path(sys.argv[2], n + '.txt').read_text(encoding='utf-8')
    body = text.split('BEGIN_TABLE\n', 1)[1].split('END_TABLE\n', 1)[0]
    want = sorted((c, w, int(f)) for c, w, f in (l.split('\t') for l in body.splitlines()))
    if got != want:
        sys.exit('%s.db 的内容与源文件不一致：%d/%d 条' % (n, len(got), len(want)))
    attrs = dict(db.execute('select attr, val from ime'))
    print('  ✓ %s.db 与源文件逐条一致：%d 条；UUID %s，序列号 %s' % (n, len(got), attrs.get('uuid'), attrs.get('serial_number')))
# 用本机 ibus-table 自己的代码读码表：默认显示全部字符（cm4），扩展区的字照样出来
sys.path.insert(0, '/usr/share/ibus-table/engine')
os.environ.setdefault('XDG_DATA_HOME', tempfile.mkdtemp())
import tabsqlitedb
for n, code, ch in (('stroke-haifeng10', 'hbfjggthngggty', '頔'), ('stroke-haifeng5', 'hnghggthngggty', '頔')):
    copy = Path(tempfile.mkdtemp(), n + '.db')
    shutil.copy('%s/%s.db' % (sys.argv[1], n), copy)
    db = tabsqlitedb.TabSqliteDb(filename=str(copy), user_db=':memory:')
    mode = db.get_chinese_mode()
    if mode != 4:
        sys.exit('%s：ibus-table 取到的默认简繁模式是 %s，应为 4（显示全部字符）' % (n, mode))
    if ch:
        words = [r[1] for r in db.select_words(code, chinese_mode=mode)]
        if ch not in words:
            sys.exit('%s：打 %s 选不出 %s，只有 %s' % (n, code, ch, words[:10]))
print('  ✓ ibus-table 默认显示全部字符（模式 4）；两张表打“頔”的全码都选得出它')
PY
}

# ---------------------------------------------------------------- Fcitx 5
test_fcitx5() {
  step "Fcitx 5：装 $FCITX_PKGS"
  pm install python3 $(files_of $FCITX_PKGS)
  echo "  码表引擎 $(pkgver fcitx5-table || pkgver fcitx5-chinese-addons || true)"
  for n in stroke-haifeng5 stroke-haifeng10; do
    for f in $F/table/$n.main.dict $F/inputmethod/$n.conf /usr/share/icons/hicolor/scalable/apps/fcitx-$n.svg \
             /usr/share/icons/hicolor/24x24/apps/fcitx-$n.png; do
      [ -f "$f" ] || fail "缺少 $f"
    done
  done
  grep -qx 'Name\[zh_CN\]=海峰笔画' $F/inputmethod/stroke-haifeng5.conf || fail "海峰笔画的名称不对"
  grep -qx 'Name\[zh_CN\]=海峰十画' $F/inputmethod/stroke-haifeng10.conf || fail "海峰十画的名称不对"
  grep -qx 'Icon=fcitx-stroke-haifeng10' $F/inputmethod/stroke-haifeng10.conf || fail "全息码表的图标名不对"
  ok "码表、输入法配置、图标齐全"
  if ! command -v libime_tabledict >/dev/null; then
    case $PM in
      apt) pm install libime-bin || true ;;
      *) pm install /usr/bin/libime_tabledict 2>/dev/null || true ;;
    esac
  fi
  if command -v libime_tabledict >/dev/null; then
    for n in stroke-haifeng5 stroke-haifeng10; do
      libime_tabledict -d $F/table/$n.main.dict /tmp/dump-$n.txt || fail "本机的 libime 读不出 $n.main.dict"
    done
    python3 - "$SRC/fcitx5" <<'PY'
import sys
from collections import defaultdict
from pathlib import Path
def read(text):
    lines = text.split('\n')
    groups, prompts = defaultdict(list), set()
    for x in lines[lines.index('[Data]') + 1:]:
        if not x:
            continue
        a, b = x.split(' ', 1)
        if a.startswith('&'):
            prompts.add(frozenset((a[1:], b)))       # 提示条目：源文件是“&键 提示”，倒出来是“&提示 键”
        else:
            groups[a].append(b)
    return groups, prompts
for n in ('stroke-haifeng5', 'stroke-haifeng10'):
    got, gp = read(Path('/tmp/dump-%s.txt' % n).read_text(encoding='utf-8'))
    want, wp = read(Path(sys.argv[1], n + '.txt').read_text(encoding='utf-8'))
    if got != want:
        bad = next(c for c in sorted(set(got) | set(want)) if got.get(c) != want.get(c))
        sys.exit('%s.main.dict 读出后与源文件不一致，码 %s：%s ≠ %s' % (n, bad, got.get(bad), want.get(bad)))
    if gp != wp:
        sys.exit('%s.main.dict 的键位提示与源文件不一致' % n)
    print('  ✓ 本机的 libime 读出 %s.main.dict：%d 个码下的候选及先后、%d 条键位提示与源文件一致' % (n, len(got), len(gp)))
PY
  else
    echo "  （这个发行版没有 libime_tabledict，跳过读出比对）"
  fi
}

# ---------------------------------------------------------------- 在真的框架里打字
ui_run() {  # ui_run ibus|fcitx5：在单独的 D-Bus 会话里打字，限时 300 秒；输出先写进文件再显示，残留的进程占不住管道
  local log=/tmp/hfbh-ui-$1.out rc=0
  (cd /tmp && timeout -k 10 300 dbus-run-session -- python3 -u "$ROOT/tools/linux_ui_test.py" "$1" >"$log" 2>&1) || rc=$?
  grep -v -E 'dbus-daemon\[|DeprecationWarning|^  if element' "$log" || true
  if [ $rc -ne 0 ]; then
    [ $rc -ne 124 ] && [ $rc -ne 137 ] || echo "  ✗ 300 秒没有跑完"
    echo "  -- 框架的输出（最后 40 行）："
    tail -n 40 /tmp/hfbh-ui-$1.log 2>/dev/null | sed 's/^/     /' || true
  fi
  return $rc
}

test_ui() {
  step "在真的 IBus、Fcitx 5 里打字"
  local deps_ibus deps_fcitx
  case $PM in
    apt) deps_ibus="ibus python3-gi gir1.2-ibus-1.0 dbus"; deps_fcitx="fcitx5 python3-gi dbus" ;;
    dnf) deps_ibus="ibus ibus-libs python3-gobject /usr/bin/dbus-run-session"; deps_fcitx="fcitx5 python3-gobject /usr/bin/dbus-run-session" ;;
    zypper) deps_ibus="ibus typelib-1_0-IBus-1_0 python3-gobject"; deps_fcitx="fcitx5 python3-gobject" ;;
  esac
  if [ $PM = zypper ] && ! command -v dbus-run-session >/dev/null; then   # openSUSE 各版放 dbus-run-session 的包名不一
    for p in dbus-1-daemon dbus-1 dbus-1-tools; do command -v dbus-run-session >/dev/null || pm install $p || true; done
  fi
  export GSETTINGS_BACKEND=memory NO_AT_BRIDGE=1
  export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-$(mktemp -d)}"
  local rc=0
  if pm install $deps_ibus $(files_of $IBUS_PKGS); then
    echo "  ibus $(pkgver ibus)，ibus-table $(pkgver ibus-table)"
    ui_run ibus || rc=1
  else
    echo "  （装不上 IBus 的框架或绑定，跳过）"
  fi
  if pm install $deps_fcitx $(files_of $FCITX_PKGS); then
    echo "  fcitx5 $(pkgver fcitx5)"
    ui_run fcitx5 || rc=1
  else
    echo "  （装不上 Fcitx 5，跳过）"
  fi
  return $rc
}

remove_all() {
  step "全部卸载"
  local installed=""
  for p in $IBUS_PKGS $FCITX_PKGS; do [ -n "$(pkgver $p)" ] && installed="$installed $p"; done
  [ -z "$installed" ] || pm remove $installed
  for n in stroke-haifeng5 stroke-haifeng10; do
    for f in $T/$n.db $I/$n.svg /usr/share/metainfo/ibus-table-$n.metainfo.xml $F/table/$n.main.dict $F/inputmethod/$n.conf \
             /usr/share/icons/hicolor/scalable/apps/fcitx-$n.svg; do
      [ ! -e "$f" ] || fail "$f 卸载后还在"
    done
  done
  [ -z "$(engines 2>/dev/null || true)" ] || fail "卸载后 ibus-table 仍列出笔画输入法"
  ok "没有残留"
}

pm refresh
pm install python3
[ -d $SRC ] || python3 -I "$ROOT/tools/export_linux.py" --out $SRC >/dev/null
case $WHICH in
  ibus) test_ibus ;;
  fcitx5) test_fcitx5 ;;
  ui) test_ui ;;
  *) test_ibus; test_fcitx5; UI_RC=0; test_ui || UI_RC=$?; remove_all
     [ "$UI_RC" = 0 ] || fail "在真的框架里打字有没有通过的项目（见上）" ;;
esac
echo
echo "== 全部通过：$PRETTY_NAME"
