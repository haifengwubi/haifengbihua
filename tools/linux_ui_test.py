#!/usr/bin/env python3
"""在真的 IBus、Fcitx 5 里打字，核对候选、上屏和预编辑区的显示。

起输入法框架（ibus-daemon 或 fcitx5），像应用程序那样建一个输入上下文，一个一个地送按键，
记下框架送回来的预编辑区、候选和上屏的字，再与预期比对。用的是发行版装好的框架和引擎，
走的是应用程序与输入法之间真实的 D-Bus 接口；只是没有画出来的候选窗。

要在一个单独的 D-Bus 会话里跑：
    dbus-run-session -- python3 tools/linux_ui_test.py ibus
    dbus-run-session -- python3 tools/linux_ui_test.py fcitx5
依赖：IBus 要 ibus、ibus-table 和 IBus 的 GObject 绑定；Fcitx 5 要 fcitx5 和它的码表引擎；两样都要 python3-gi。
框架的输出写到 /tmp/hfbh-ui-ibus.log、/tmp/hfbh-ui-fcitx5.log；240 秒还没跑完，就打出各线程停在哪里并退出。

核对的三项（甲、乙要通过；丙只记下引擎的做法）：
    甲 打几个字：全息码表打 f j 第一个是“十”，空格上屏；打 h b f j 第一个是“中”；打 h b f j g g t 只有四个候选，
       “頔”在 ibus-table 上是第三个、在 Fcitx 5 上是第四个；简化码表打 g h 第一个是“十”。已打的码显示成笔形，交叉的带“+”。
    乙 部首排在哪里：简化码表打一个 g，ibus-table 上是“一 ⼀ ㇀ ㇐ 不 在”，Fcitx 5 上是“一 ⼀ ㇀ ㇐ 十”；
       空格上屏的是汉字“一”（U+4E00），不是康熙部首“⼀”（U+2F00）。
    丙 打一串没有候选的码再按空格，看引擎会不会把字母送上屏：全息码表里单按 u；先打 f j 再按 u（十 后面没有点交）。
"""
import faulthandler
import os
import re
import signal
import subprocess
import sys
import tempfile
import time

import gi
from gi.repository import Gio, GLib

# X 的键码（evdev + 8），pc105 键盘
KEYCODES = dict(g=42, h=43, t=28, y=29, n=57, f=41, j=44, r=27, u=30, b=56, space=65)
KEYSYMS = dict(space=0x20)


def daemon(cmd, log, **kw):
    """起框架的守护进程：输出写到文件（没人读的管道写满了，守护进程就会卡住）；单独一个进程组，关的时候连同它起的子进程一起收拾。"""
    with open(log, 'ab') as f:
        return subprocess.Popen(cmd, stdout=f, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, start_new_session=True, **kw)


def stop(proc):
    """结束守护进程和它的子进程：先请它们退出，10 秒不退就强行结束。"""
    for sig in (signal.SIGTERM, signal.SIGKILL):
        try:
            os.killpg(proc.pid, sig)
        except ProcessLookupError:
            break
        try:
            proc.wait(10)
        except subprocess.TimeoutExpired:
            pass


def spin(seconds):
    """跑一会儿主循环，收下框架送回来的信号。"""
    end = time.time() + seconds
    ctx = GLib.MainContext.default()
    while time.time() < end:
        while ctx.pending():
            ctx.iteration(False)
        time.sleep(0.01)


def wait(cond, seconds, what):
    end = time.time() + seconds
    while time.time() < end:
        if cond():
            return
        spin(0.1)
    raise RuntimeError('等不到：%s' % what)


class Result:
    """一次按键之后的状态。"""

    def __init__(self, handled, shown, cands, commits):
        self.handled, self.shown, self.cands, self.commits = handled, shown, cands, commits


class IBusSide:
    name = 'IBus'

    def __init__(self):
        gi.require_version('IBus', '1.0')
        from gi.repository import IBus
        self.IBus = IBus
        self.proc = daemon(['ibus-daemon', '--panel=disable', '--emoji-extension=disable', '--config=disable',
                            '--replace', '--cache=refresh', '--verbose'], '/tmp/hfbh-ui-ibus.log')
        IBus.init()
        self.bus = None

        def connected():
            b = IBus.Bus()
            if b.is_connected():
                self.bus = b
            return self.bus is not None
        wait(connected, 20, 'ibus-daemon 起来')
        self.ic = None

    def engines(self):
        return [e.get_name() for e in self.bus.list_engines()]

    def start(self, table):
        IBus = self.IBus
        ic = self.bus.create_input_context('haifengbihua-test')
        C = IBus.Capabilite
        ic.set_capabilities(C.PREEDIT_TEXT | C.AUXILIARY_TEXT | C.LOOKUP_TABLE | C.FOCUS)
        self.ev = []
        ic.connect('commit-text', lambda _, t: self.ev.append(('commit', t.get_text())))
        ic.connect('update-preedit-text', lambda _, t, c, v: self.ev.append(('preedit', t.get_text() if v else '')))
        ic.connect('update-auxiliary-text', lambda _, t, v: self.ev.append(('aux', t.get_text() if v else '')))
        ic.connect('hide-auxiliary-text', lambda _: self.ev.append(('aux', '')))
        ic.connect('update-lookup-table', lambda _, t, v: self.ev.append(
            ('cands', [t.get_candidate(i).get_text() for i in range(t.get_number_of_candidates())] if v else [])))
        ic.connect('hide-lookup-table', lambda _: self.ev.append(('cands', [])))
        ic.focus_in()
        name = 'table:' + table
        # 新版 IBus（1.5.30 前后起）不再理会客户端自己的 set_engine，改由全局引擎切换；两样都做，哪样生效都行
        self.bus.set_global_engine(name)
        ic.set_engine(name)

        def switched():
            e = ic.get_engine()
            if e is not None and e.get_name() == name:
                return True
            g = self.bus.get_global_engine()
            return g is not None and g.get_name() == name
        wait(switched, 20, '切到 ' + name)
        spin(1.0)
        self.ic, self.aux, self.cands = ic, '', []

    def key(self, k):
        IBus = self.IBus
        self.ev = []
        kv = IBus.keyval_from_name(k)
        handled = self.ic.process_key_event(kv, KEYCODES[k] - 8, 0)
        spin(0.3)
        self.ic.process_key_event(kv, KEYCODES[k] - 8, IBus.ModifierType.RELEASE_MASK)
        spin(0.2)
        for e in self.ev:
            if e[0] == 'aux':
                self.aux = e[1]
            elif e[0] == 'cands':
                self.cands = e[1]
        # ibus-table 的候选是“字 还没打的码”，只取字；辅助文字是已打的码，后面带着页码“(1 / 6)”，去掉
        cands = [c.strip().split(' ')[0] for c in self.cands]
        shown = re.sub(r'\s*\(\d+\s*/\s*\d+\)\s*$', '', self.aux)
        return Result(handled, shown, cands, [e[1] for e in self.ev if e[0] == 'commit'])

    def stop_ic(self):
        if self.ic:
            self.ic.focus_out()
            self.ic.destroy()
            self.ic = None

    def close(self):
        try:
            self.stop_ic()
        finally:
            stop(self.proc)


class FcitxSide:
    name = 'Fcitx 5'
    BUS = 'org.fcitx.Fcitx5'
    # Preedit、FormattedPreedit、ClientSideInputPanel：预编辑和候选都由客户端显示，框架就把它们发过来
    CAPS = (1 << 1) | (1 << 4) | (1 << 39)

    def __init__(self):
        self.cfg = tempfile.mkdtemp()
        os.makedirs(os.path.join(self.cfg, 'fcitx5'))
        self.bus = Gio.bus_get_sync(Gio.BusType.SESSION)
        self.proc = None
        self.path = None

    def _launch(self, table):
        if self.proc:
            self.close()
        with open(os.path.join(self.cfg, 'fcitx5', 'profile'), 'w', encoding='utf-8') as f:
            f.write('[Groups/0]\nName=Default\nDefault Layout=us\nDefaultIM=%s\n\n'
                    '[Groups/0/Items/0]\nName=keyboard-us\nLayout=\n\n'
                    '[Groups/0/Items/1]\nName=%s\nLayout=\n\n[GroupOrder]\n0=Default\n' % (table, table))
        env = dict(os.environ, XDG_CONFIG_HOME=self.cfg, XDG_DATA_HOME=tempfile.mkdtemp())
        self.proc = daemon(['fcitx5', '--disable=wayland,waylandim,xcb,xim,classicui,kimpanel,notificationitem,'
                            'ibusfrontend,fcitx4frontend', '--verbose=default=2'], '/tmp/hfbh-ui-fcitx5.log', env=env)
        wait(lambda: self._has(self.BUS), 20, 'fcitx5 起来')

    def _has(self, name):
        r = self.bus.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus', 'org.freedesktop.DBus', 'NameHasOwner',
                               GLib.Variant('(s)', (name,)), None, 0, -1)
        return r.unpack()[0]

    def _ctl(self, method, args=None, rtype=None):
        return self.bus.call_sync(self.BUS, '/controller', 'org.fcitx.Fcitx.Controller1', method, args, rtype, 0, -1)

    def _ic(self, method, args=None, rtype=None):
        return self.bus.call_sync(self.BUS, self.path, 'org.fcitx.Fcitx.InputContext1', method, args, rtype, 0, -1)

    def engines(self):
        r = self._ctl('AvailableInputMethods', None, GLib.VariantType('(a(ssssssb))'))
        return [x[0] for x in r.unpack()[0]]

    def start(self, table):
        self._launch(table)
        r = self.bus.call_sync(self.BUS, '/org/freedesktop/portal/inputmethod', 'org.fcitx.Fcitx.InputMethod1',
                               'CreateInputContext', GLib.Variant('(a(ss))', ([('program', 'haifengbihua-test')],)),
                               GLib.VariantType('(oay)'), 0, -1)
        self.path = r.unpack()[0]
        self.ev = []
        self.sub = self.bus.signal_subscribe(None, 'org.fcitx.Fcitx.InputContext1', None, self.path, None, 0,
                                             lambda c, s, o, i, sig, p, d: self.ev.append((sig, p.unpack())), None)
        self._ic('SetCapability', GLib.Variant('(t)', (self.CAPS,)))
        self._ic('FocusIn')
        spin(0.3)
        self._ctl('Activate')
        wait(lambda: self._ctl('CurrentInputMethod', None, GLib.VariantType('(s)')).unpack()[0] == table, 20, '切到 ' + table)
        spin(0.3)
        self.shown, self.cands = '', []

    def key(self, k):
        self.ev = []
        sym = KEYSYMS[k] if k in KEYSYMS else ord(k)
        handled = self._ic('ProcessKeyEvent', GLib.Variant('(uuubu)', (sym, KEYCODES[k], 0, False, 0)),
                           GLib.VariantType('(b)')).unpack()[0]
        spin(0.3)
        self._ic('ProcessKeyEvent', GLib.Variant('(uuubu)', (sym, KEYCODES[k], 0, True, 0)), GLib.VariantType('(b)'))
        spin(0.2)
        for sig, p in self.ev:
            if sig == 'UpdateClientSideUI':
                self.shown = ''.join(t for t, fmt in p[0])
                self.cands = [text for label, text in p[4]]
        # 候选是“字”加上还没打的码（笔形），只取头一个字符
        cands = [c[:1] for c in self.cands]
        return Result(handled, self.shown, cands, [p[0] for sig, p in self.ev if sig == 'CommitString'])

    def stop_ic(self):
        if self.path:
            try:
                self._ic('FocusOut')
                self._ic('DestroyIC')
            except GLib.Error:
                pass
            self.bus.signal_unsubscribe(self.sub)
            self.path = None

    def close(self):
        self.stop_ic()
        if self.proc:
            try:
                self._ctl('Exit')
                self.proc.wait(10)
            except (GLib.Error, subprocess.TimeoutExpired):
                pass
            stop(self.proc)
            self.proc = None


def main():
    which = sys.argv[1]
    faulthandler.dump_traceback_later(240, exit=True)
    side = IBusSide() if which == 'ibus' else FcitxSide()
    failed = []

    def check(cond, text):
        print('  %s %s' % ('✓' if cond else '✗', text))
        if not cond:
            failed.append(text)

    def typed(table, keys):
        side.start(table)
        res = [side.key(k) for k in keys]
        return res

    try:
        if which == 'ibus':
            names = side.engines()
            check('table:stroke-haifeng5' in names and 'table:stroke-haifeng10' in names, 'IBus 列出 table:stroke-haifeng5、table:stroke-haifeng10')
        else:
            side._launch('stroke-haifeng10')
            names = side.engines()
            check('stroke-haifeng5' in names and 'stroke-haifeng10' in names, 'Fcitx 5 列出 stroke-haifeng5、stroke-haifeng10')

        print('甲 打几个字')
        r = typed('stroke-haifeng10', ['f', 'j', 'space'])
        check(r[1].cands[:1] == ['十'], '全息码表打 f j，第一个候选是“十”（第一页：%s）' % ' '.join(r[1].cands[:6]))
        check(r[1].shown.replace(' ', '') == '一+丨+', '已打的码显示成笔形：%s' % r[1].shown)
        check(r[2].commits == ['十'], '空格上屏“十”（上屏：%s）' % r[2].commits)
        side.stop_ic()
        r = typed('stroke-haifeng10', list('hbfj'))
        check(r[-1].cands[:1] == ['中'], '全息码表打 h b f j，第一个候选是“中”（第一页：%s）' % ' '.join(r[-1].cands[:6]))
        side.stop_ic()
        r = typed('stroke-haifeng10', list('hbfjggt'))
        pos = r[-1].cands.index('頔') + 1 if '頔' in r[-1].cands else 0
        want = 3 if which == 'ibus' else 4
        check(len(r[-1].cands) == 4 and pos == want,
              '全息码表打 h b f j g g t，候选只有四个，“頔”是第 %d 个（候选：%s）' % (want, ' '.join(r[-1].cands)))
        side.stop_ic()
        r = typed('stroke-haifeng5', ['g', 'h'])
        check(r[-1].cands[:1] == ['十'], '简化码表打 g h，第一个候选是“十”（第一页：%s）' % ' '.join(r[-1].cands[:6]))
        check(r[-1].shown.replace(' ', '') == '一丨', '已打的码显示成笔形：%s' % r[-1].shown)
        side.stop_ic()

        print('乙 部首排在哪里')
        r = typed('stroke-haifeng5', ['g', 'space'])
        want = ['一', '⼀', '㇀', '㇐', '不', '在'] if which == 'ibus' else ['一', '⼀', '㇀', '㇐', '十']
        check(r[0].cands[:len(want)] == want, '简化码表打 g，第一页是 %s（实际：%s）' % (' '.join(want), ' '.join(r[0].cands[:len(want)])))
        check(r[1].commits == ['\u4e00'], '空格上屏的是汉字“一”U+4E00（上屏：%s）'
              % ' '.join('%s U+%04X' % (c, ord(c)) for c in ''.join(r[1].commits)))
        side.stop_ic()

        print('丙 打一串没有候选的码再按空格')
        r = typed('stroke-haifeng10', ['u', 'space'])
        print('  按 u：引擎%s收下，候选 %d 个，显示“%s”' % ('' if r[0].handled else '没有', len(r[0].cands), r[0].shown))
        print('  再按空格：引擎%s收下，上屏 %r' % ('' if r[1].handled else '没有', r[1].commits))
        if r[1].commits or not r[1].handled:
            print('  ！注意：空格之后%s' % ('有字母上屏' if any(c.isascii() for c in ''.join(r[1].commits)) else '空格交回给了程序'
                                        if not r[1].handled else '有东西上屏'))
        side.stop_ic()
        r = typed('stroke-haifeng10', ['f', 'j', 'u', 'space'])
        print('  先打 f j（第一个候选“%s”），再按 u：引擎%s收下，候选 %d 个，显示“%s”'
              % (r[1].cands[0] if r[1].cands else '', '' if r[2].handled else '没有', len(r[2].cands), r[2].shown))
        print('  再按空格：引擎%s收下，上屏 %r' % ('' if r[3].handled else '没有', r[3].commits))
        side.stop_ic()
    finally:
        side.close()
    print('%s：%s' % (side.name, '全部通过' if not failed else '有 %d 项没有通过' % len(failed)))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
