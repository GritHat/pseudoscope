#!/usr/bin/env python3
"""The interface in a real terminal: what it sends to it, and how it leaves it.

    terminal.py PSEUDOSCOPE

Runs the interface in a pseudo-terminal, as a terminal would, and checks what
the tests without one (--keys) cannot see: that the terminal is given back as
it was, however the interface ends; that Ctrl-Z stops it and fg brings it back;
that the colour of the background is asked, and followed; that answers that
come late are not taken for keys; that what is typed meanwhile is not lost;
that a folder shows what is saved in it; that a new size is drawn again.
"""
import fcntl
import os
import pty
import re
import select
import shutil
import signal
import struct
import sys
import tempfile
import termios
import time

failures = 0
checks = 0


def check(what, ok, detail=""):
    global failures, checks
    checks += 1
    if not ok:
        failures += 1
        print(f"FAIL terminal: {what}" + (f"\n    {detail}" if detail else ""))


class Terminal:
    """The interface, in a pseudo-terminal of rows x columns, started as a shell
    starts what it runs: in a group of its own, which has the keyboard. (A group
    without a shell above it would not be stopped by Ctrl-Z: nobody could bring
    it back.)"""

    def __init__(self, binary, args, env, rows=30, columns=100):
        self.output, self.news = b"", b""
        news, tell = os.pipe()
        leader, fd = pty.fork()
        if leader == 0:  # the shell: its terminal has a size before anything looks
            os.close(news)
            fcntl.ioctl(0, termios.TIOCSWINSZ, struct.pack("HHHH", rows, columns, 0, 0))
            child = os.fork()
            if child == 0:
                os.setpgid(0, 0)
                signal.signal(signal.SIGTTOU, signal.SIG_IGN)
                os.tcsetpgrp(0, os.getpid())
                for each in (signal.SIGTTOU, signal.SIGPIPE, signal.SIGINT):
                    signal.signal(each, signal.SIG_DFL)
                os.execve(binary, [binary, *args], env)
            os.write(tell, b"%d\n" % child)
            while True:  # what a shell sees of it
                _, status = os.waitpid(child, os.WUNTRACED)
                if os.WIFSTOPPED(status):
                    os.write(tell, b"stopped\n")
                    continue
                os._exit(os.waitstatus_to_exitcode(status) if os.WIFEXITED(status) else 128 + os.WTERMSIG(status))
        os.close(tell)
        self.leader, self.fd, self.pipe, self.status = leader, fd, news, None
        line = b""
        while not line.endswith(b"\n"):
            line += os.read(news, 1)
        self.pid = int(line)
        os.set_blocking(news, False)

    def read(self, seconds=0.2):
        end = time.time() + seconds
        while time.time() < end:
            ready, _, _ = select.select([self.fd], [], [], max(0, end - time.time()))
            if not ready:
                break
            try:
                data = os.read(self.fd, 65536)
            except OSError:
                break
            if not data:
                break
            self.output += data

    def wait_for(self, pattern, seconds=5.0, since=0):
        """Reads until pattern (bytes or a compiled regular expression) is sent; True if it was."""
        end = time.time() + seconds
        while True:
            found = pattern.search(self.output, since) if hasattr(pattern, "search") else self.output.find(pattern, since) >= 0
            if found or time.time() > end:
                return bool(found)
            self.read(0.05)

    def send(self, data):
        os.write(self.fd, data)

    def modes(self):
        return termios.tcgetattr(self.fd)

    def resize(self, rows, columns):
        fcntl.ioctl(self.fd, termios.TIOCSWINSZ, struct.pack("HHHH", rows, columns, 0, 0))
        os.kill(self.pid, signal.SIGWINCH)

    def stopped(self, seconds=3.0):
        end = time.time() + seconds
        while time.time() < end:
            self.read(0.05)
            try:
                self.news += os.read(self.pipe, 64)
            except BlockingIOError:
                pass
            if b"stopped\n" in self.news:
                self.news = self.news.replace(b"stopped\n", b"", 1)
                return True
        return False

    def finish(self, seconds=5.0):
        """The exit status, once it has ended (None if it did not)."""
        end = time.time() + seconds
        while self.status is None and time.time() < end:
            self.read(0.05)
            pid, status = os.waitpid(self.leader, os.WNOHANG)
            if pid:
                self.status = status
        self.read(0.1)
        if self.status is None:
            self.close()
            return None
        return os.waitstatus_to_exitcode(self.status)

    def running(self):
        return self.status is None and os.waitpid(self.leader, os.WNOHANG) == (0, 0)

    def close(self):
        for pid in (self.pid, self.leader):
            try:
                os.kill(pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        if self.status is None:
            try:
                _, self.status = os.waitpid(self.leader, 0)
            except ChildProcessError:
                pass
        for fd in (self.fd, self.pipe):
            try:
                os.close(fd)
            except OSError:
                pass


def cooked(modes):
    """The terminal as a shell wants it: lines, and what is typed shown."""
    return bool(modes[3] & termios.ICANON) and bool(modes[3] & termios.ECHO)


QUERY = b"\033]11;?"
LIGHT = b"\033]11;rgb:ffff/ffff/ffff\033\\"
DARK = b"\033]11;rgb:1e1e/1e1e/2e2e\007"
ATTRIBUTES = b"\033[?62;22c"
ENTER, LEAVE = b"\033[?1049h", b"\033[?1049l"


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    binary = os.path.abspath(sys.argv[1])
    folder = tempfile.mkdtemp(prefix="pseudoscope-terminal-")
    try:
        with open(os.path.join(folder, "hello.pscope"), "w") as out:
            out.write('procedure main()\nbegin\n    print("Hello!")\nend main\n')
        base = {k: v for k, v in os.environ.items() if not k.startswith(("PSEUDOSCOPE_", "COLORFGBG", "COLORTERM", "NO_COLOR",
                                                                            "TMUX", "VTE_", "KONSOLE", "WT_SESSION", "TERM_PROGRAM"))}
        base.update(LANG="C.UTF-8", LC_ALL="C.UTF-8", PSEUDOSCOPE_LANG="en", TERM="xterm-256color", HOME=folder)
        ui = ["ui", folder]

        # ---- a terminal that answers, with a light background ----
        t = Terminal(binary, ui, base)
        try:
            before = t.modes()
            check("the colour of the background is asked", t.wait_for(QUERY), repr(t.output[:200]))
            check("with a question every terminal answers after it", t.wait_for(b"\033[c"))
            check("the other screen is used", ENTER in t.output)
            t.send(LIGHT + ATTRIBUTES)
            check("it draws", t.wait_for(b"hello.pscope"))
            check("on white, the text is dark", t.wait_for(b"38;5;236"), repr(t.output[-300:]))
            check("and not light", b"38;5;252m" not in t.output.split(ATTRIBUTES[:3])[-1])
            check("the window is named", t.wait_for(re.compile(rb"\033\]2;Pseudoscope \xc2\xb7 pseudoscope-terminal-\w+\007")))
            check("its old name is kept, to be given back", b"\033[22;0t" in t.output)
            check("the keys come one at a time, unseen", not cooked(t.modes()))

            # answers that come late are not keys: an 'f' or a 'q' in them does nothing
            mark = len(t.output)
            t.send(DARK + b"\033[?1;2c" + b"\033[<0;5;5M")
            t.read(0.4)
            check("late answers are not keys", t.running())
            check("nor do they change the colours", b"38;5;252m" not in t.output[mark:])

            # what is saved in the folder shows, without a key
            mark = len(t.output)
            with open(os.path.join(folder, "zz_new.pscope"), "w") as out:
                out.write('procedure main()\nbegin\nend main\n')
            check("a file saved meanwhile appears", t.wait_for(b"zz_new.pscope", 4.0, mark))

            # another size, drawn again whole
            mark = len(t.output)
            t.resize(40, 120)
            t.send(b"j")
            check("a new size clears and draws again", t.wait_for(b"\033[2J", 3.0, mark))
            check("as tall as it is now", t.wait_for(b"\033[40;1H", 3.0, mark))

            # Ctrl-Z: the shell gets its terminal back; SIGCONT, as fg sends it, gives it to us again
            mark = len(t.output)
            t.send(b"\x1a")
            check("Ctrl-Z stops it", t.stopped())
            check("leaving the other screen first", LEAVE in t.output[mark:])
            check("and the terminal as it was", cooked(t.modes()))
            mark = len(t.output)
            os.kill(t.pid, signal.SIGCONT)
            check("fg brings it back", t.wait_for(ENTER, 3.0, mark))
            t.send(b"j")
            check("drawn again", t.wait_for(b"hello.pscope", 3.0, mark))
            check("taking the keys again", not cooked(t.modes()))

            # stopped by somebody else, and continued: the terminal is made ours again
            os.kill(t.pid, signal.SIGSTOP)
            check("stopped from outside", t.stopped())
            attributes = t.modes()
            attributes[3] |= termios.ICANON | termios.ECHO  # as a shell would leave it
            termios.tcsetattr(t.fd, termios.TCSANOW, attributes)
            mark = len(t.output)
            os.kill(t.pid, signal.SIGCONT)
            t.send(b"j")
            check("continued, it draws again", t.wait_for(b"hello.pscope", 3.0, mark))
            t.read(0.3)
            check("and takes the keys back", not cooked(t.modes()))

            mark = len(t.output)
            t.send(b"q")
            check("q quits", t.finish() == 0)
            check("leaving the other screen", LEAVE in t.output[mark:])
            check("giving the window its name back", b"\033[23;0t" in t.output[mark:])
            check("showing the cursor", b"\033[?25h" in t.output[mark:])
            check("with the terminal as it was", cooked(t.modes()) and t.modes()[3] == before[3])
        finally:
            t.close()
        os.remove(os.path.join(folder, "zz_new.pscope"))

        # ---- a dark background, and keys typed before the answer ----
        t = Terminal(binary, ui, base)
        try:
            t.wait_for(QUERY)
            t.send(b"q" + DARK + ATTRIBUTES)  # q typed while it waits: kept, and obeyed
            check("a key typed while it asks is kept", t.finish() == 0)
            check("dark: the text is light", b"38;5;252" in t.output)
        finally:
            t.close()

        # ---- an arrow typed before the answer: kept whole, not taken for one ----
        t = Terminal(binary, ui, base)
        try:
            t.wait_for(QUERY)
            t.send(b"\033[A\033[B" + LIGHT + b"\033OA\033OB" + ATTRIBUTES)
            check("arrows typed while it asks are kept", t.wait_for(b"Preview", 3.0), repr(t.output[-300:]))
            check("and the answer among them still heard", b"38;5;236" in t.output)
            t.send(b"q")
            t.finish()
        finally:
            t.close()

        # ---- a terminal that never answers: it does not wait long ----
        t = Terminal(binary, ui, base)
        try:
            began = time.time()
            check("without answers it starts anyway", t.wait_for(b"hello.pscope", 3.0))
            check("and soon", time.time() - began < 1.5, f"{time.time() - began:.2f} s")
            check("dark when nobody says", b"38;5;252" in t.output)
            t.send(b"q")
            check("and quits", t.finish() == 0)
        finally:
            t.close()

        # ---- what the environment says is not asked again ----
        for name, env, wanted, unwanted in [
            ("COLORFGBG says white", dict(base, COLORFGBG="0;15"), b"38;5;236", QUERY),
            ("COLORFGBG says black", dict(base, COLORFGBG="15;default;0"), b"38;5;252", QUERY),
            ("PSEUDOSCOPE_THEME says light", dict(base, PSEUDOSCOPE_THEME="light"), b"38;5;236", QUERY),
            ("any colour, said by COLORTERM", dict(base, COLORTERM="truecolor", PSEUDOSCOPE_THEME="dark"), b"38;2;211;215;223", b"38;5;"),
            ("any colour, but in GNU screen", dict(base, COLORTERM="truecolor", TERM="screen-256color", PSEUDOSCOPE_THEME="dark"),
             b"38;5;252", b"38;2;"),
            ("NO_COLOR", dict(base, NO_COLOR="1"), b"\033[0;1;7m", b"38;5;"),
            ("the Linux console", dict(base, TERM="linux"), "┌".encode(), ENTER),
            ("a terminal of ASCII", dict(base, LANG="C", LC_ALL="C", PSEUDOSCOPE_THEME="dark"), b"+-", "╭".encode()),
        ]:
            t = Terminal(binary, ui, env)
            try:
                t.wait_for(b"hello.pscope", 3.0)
                t.read(0.2)
                check(f"{name}: as it says", wanted in t.output, repr(t.output[:300]))
                check(f"{name}: nothing it does not", unwanted not in t.output, repr(t.output[:300]))
                t.send(b"q")
                check(f"{name}: quits", t.finish() == 0)
                if env.get("TERM") == "linux":
                    check("the console keeps its title", b"\033]2;" not in t.output)
            finally:
                t.close()

        # ---- the ways out: each gives the terminal back ----
        for name, how in [("SIGTERM", signal.SIGTERM), ("SIGHUP", signal.SIGHUP), ("SIGINT", signal.SIGINT)]:
            t = Terminal(binary, ui, dict(base, PSEUDOSCOPE_THEME="dark"))
            try:
                t.wait_for(b"hello.pscope", 3.0)
                mark = len(t.output)
                os.kill(t.pid, how)
                status = t.finish()
                check(f"{name} ends it", status is not None, repr(status))
                check(f"{name} leaves the other screen", LEAVE in t.output[mark:])
                check(f"{name} gives the terminal back", cooked(t.modes()))
            finally:
                t.close()

        t = Terminal(binary, ui, dict(base, PSEUDOSCOPE_THEME="dark"))
        try:
            t.wait_for(b"hello.pscope", 3.0)
            mark = len(t.output)
            t.send(b"\x03")  # Ctrl-C, as typed
            check("Ctrl-C quits", t.finish() is not None)
            check("Ctrl-C gives the terminal back", LEAVE in t.output[mark:] and cooked(t.modes()))
        finally:
            t.close()

        # ---- a window too small, and then large enough ----
        t = Terminal(binary, ui, dict(base, PSEUDOSCOPE_THEME="dark"), rows=10, columns=40)
        try:
            check("a small window says so", t.wait_for(b"Window too small", 3.0))
            mark = len(t.output)
            t.resize(30, 100)
            t.send(b"j")
            check("and grown, it shows the folder", t.wait_for(b"hello.pscope", 3.0, mark))
            t.send(b"q")
            t.finish()
        finally:
            t.close()

        # ---- what cannot be opened is said before the screen changes ----
        t = Terminal(binary, ["ui", os.path.join(folder, "missing.pscope")], base)
        try:
            status = t.finish()
            check("a file that is not there: status 3", status == 3, repr(status))
            check("said plainly", b"No such file" in t.output and ENTER not in t.output, repr(t.output))
        finally:
            t.close()
    finally:
        shutil.rmtree(folder, ignore_errors=True)

    print(f"terminal: {checks} checks, {failures} failed")
    sys.exit(failures != 0)


main()
