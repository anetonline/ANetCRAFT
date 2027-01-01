#!/usr/bin/env python3
"""Calls the door over a socket, the way a BBS does, and plays it.

    tests/play.py anetcraft                  plain ANSI, two callers in the shared
                                             world, HD in every cell size, a screen
                                             mode without HD, hang-ups

HD is tested by answering the way SyncTERM 2.0 does.  Anything before the
program is run as a prefix: tests/play.py arch -x86_64 ./anetcraft"""
import atexit, os, re, select, shutil, socket, subprocess, sys, tempfile, time

APC, ST = b"\x1b_SyncTERM:", b"\x1b\\"
REV, VER = (b"1;333", b"RGTERM v1.17 (Linux)") if os.environ.get("PLAY_AS") == "rgterm" else (b"1;332", b"SyncTERM 1.10a") if os.environ.get("PLAY_AS") == "1.10" else (b"2;0", b"SyncTERM 2.0")      # who answers


class Call:
    def __init__(self, cmd, hd=None, name="Tester", env=None):
        self.dir = tempfile.mkdtemp(prefix="craft-play-")
        self.cwd = self.dir
        if hd:                                        # and from a long path: OpenDoors has room for 59 characters
            self.cwd = os.path.join(self.dir, "a-folder-with-a-long-name-" * 3)
            os.mkdir(self.cwd)
        self.hd, self.raw, self.new, self.held, self.files = hd, b"", b"", b"", set()
        lis = socket.create_server(("127.0.0.1", 0))
        self.s = socket.create_connection(lis.getsockname())
        door, _ = lis.accept()
        lis.close()
        with open(os.path.join(self.cwd, "door32.sys"), "w") as f:
            f.write("2\n%d\n38400\nTEST\n1\n%s\n%s\n100\n120\n1\n1\n" % (door.fileno(), name, name))
        self.p = subprocess.Popen(cmd + ["-D", "door32.sys"], cwd=self.cwd, pass_fds=(door.fileno(),),
                                  env=dict(os.environ, **(env or {})))
        door.close()

    def answer(self, d):
        """what SyncTERM 2.0 (or, without hd, a plain ANSI terminal) replies"""
        self.held += d
        out = b""
        while True:
            m = re.search(rb"\x1b\[([<>=?]?)([0-9;]*)([a-zA-Z])|\x1b_(.*?)\x1b\\", self.held, re.S)
            a = self.held.find(b"\x1b_")
            if a >= 0 and (not m or a < m.start()):
                self.held = self.held[a:]             # an APC still arriving
                break
            if not m:
                self.held = self.held[-40:]
                break
            pre, arg, end, apc = m.groups()
            self.held = self.held[m.end():]
            if end == b"n" and arg == b"6":
                out += b"\x1b[1;1R"
            elif end == b"n" and arg == b"5":
                out += b"\x1b[0n"
            elif not self.hd:
                continue
            elif end == b"c" and pre == b"":
                out += b"\x1b[=67;84;101;114;109;%sc" % REV
            elif end == b"c" and pre == b"<":
                out += b"\x1b[<0;1;2;3;4;6;7c"
            elif end == b"n" and pre == b"=" and arg == b"3":
                out += b"\x1b[=3;%d;%dn" % (self.hd[1], self.hd[0])
            elif end == b"t" and arg == b"16":
                if VER != b"SyncTERM 1.10a":               # it has no answer to this one
                    out += b"\x1b[6;%d;%dt" % (self.hd[1], self.hd[0])
            elif apc and apc.startswith(b"SyncTERM:"):
                part = apc.split(b";")
                if apc == b"SyncTERM:VER":
                    out += APC + b"VER;" + VER + ST
                elif apc == b"SyncTERM:Q;JXL":
                    out += b"\x1b[=1;1-n"
                elif apc == b"SyncTERM:Q;midi":
                    out += b"\x1b[=7;102;1n"
                elif apc == b"SyncTERM:Q;libsndfile":
                    out += b"\x1b[=7;100;1n"
                elif part[0] == b"SyncTERM:C" and part[1] == b"L":
                    have = [n for n in self.files if n == part[2]]
                    out += APC + b"C;L\n" + b"".join(n + b"\tx\n" for n in have) + ST
                elif part[0] == b"SyncTERM:C" and part[1] == b"S":
                    self.files.add(part[2])
        if out:
            self.s.sendall(out)

    def until(self, want, secs, what):
        """read until want (a regex on the text, or a function) is there"""
        end = time.time() + secs
        while time.time() < end:
            if select.select([self.s], [], [], 0.1)[0]:
                try:
                    d = self.s.recv(65536)
                except OSError:
                    d = b""
                if not d:
                    self.fail("%s: the door hung up" % what)
                self.raw += d
                assert not VER.startswith(b"RGTERM") or b"\x1bP" not in self.raw[-len(d) - 1:], "RGTerm runs a macro by itself: half a command spills on the screen"
                self.new += d
                self.answer(d)
            if want() if callable(want) else re.search(want, self.text()):
                print("  ok:", what, flush=True)
                return
        self.fail("%s: not within %d seconds" % (what, secs))

    def text(self):
        t = re.sub(rb"\x1b_.*?\x1b\\", b"", self.new, flags=re.S)
        return re.sub(r"\s+", " ", re.sub(rb"\x1b\[[0-9;?=<>]*[A-Za-z]", b" ", t).decode("cp437"))

    def key(self, k):
        self.new = b""
        self.s.sendall(k)

    def fail(self, why):
        print("FAILED:", why, "| program:", self.p.poll(), "\n last text:", self.text()[-1500:], flush=True)
        self.p.kill()
        sys.exit(1)

    def hang_up(self):
        self.s.close()
        try:
            rc = self.p.wait(20)
        except subprocess.TimeoutExpired:
            self.fail("still running 20 seconds after the caller hung up")
        if rc < 0:
            self.fail("killed by signal %d after the caller hung up" % -rc)
        print("  ok: ends after a hang-up, exit code", rc, flush=True)
        shutil.rmtree(self.dir, ignore_errors=True)

    def enter(self, item):
        self.until("How to play", 30, "title and menu")
        self.key(item)

    def leave(self):
        self.key(b"Q")
        self.until("LEAVE THE WORLD", 10, "asks before it leaves")
        self.key(b"Y")
        self.until("Best survivors", 10, "back in the menu")


cmd = sys.argv[1:]
if not cmd:
    sys.exit(__doc__)
home = tempfile.mkdtemp(prefix="craft-home-")            # the door keeps its worlds beside the program
atexit.register(shutil.rmtree, home, ignore_errors=True)
cmd[-1] = shutil.copy2(cmd[-1], home)
print(subprocess.run(cmd + ["--version"], check=True, capture_output=True, text=True).stdout.strip(), flush=True)
worlds = os.path.join(home, "data", "worlds")

print("plain ANSI")
c = Call(cmd)
c.enter(b"S")
c.until("Welcome! Dig into a tree", 20, "in a new world")
c.until("Surface", 10, "on the surface")
c.key(b"d" * 3)
c.until(lambda: len(c.new) > 40, 10, "walking")
if b"\x1b_" in c.raw:
    c.fail("sent SyncTERM codes to a plain terminal")
c.key(b"C")
c.until("Table", 10, "crafting")
c.key(b"\x1b")
time.sleep(1)
c.leave()
c.key(b"S")
c.until("Welcome back", 20, "the world is still there")
c.key(b"d")
time.sleep(1)
before = {f: os.path.getmtime(os.path.join(worlds, f)) for f in os.listdir(worlds) if f.endswith("-survive.sav")}
c.hang_up()
if not before or any(os.path.getmtime(os.path.join(worlds, f)) <= t for f, t in before.items()):
    sys.exit("FAILED: the world was not saved after a hang-up")
print("  ok: the world was saved after the hang-up")

print("the same player on two nodes")
a = Call(cmd, name="Twice")
a.enter(b"S")
a.until("Surface", 20, "in a new world")
a.leave()
a.key(b"S")
a.until("Welcome back", 20, "and back in it")
b = Call(cmd, name="Twice")
b.enter(b"S")
b.until("Welcome back", 20, "the second call has it now")
a.until("ON ANOTHER NODE", 15, "the first one is told")
b.leave()
files = lambda: {f: open(os.path.join(worlds, f), "rb").read() for f in os.listdir(worlds) if f.endswith(".sav")}
now = files()
a.hang_up()
if files() != now:
    sys.exit("FAILED: the old session wrote over the new one")
print("  ok: the old session wrote nothing")
b.hang_up()

print("two callers in the shared world")
a, b = Call(cmd, name="Alice"), Call(cmd, name="Bob")
a.enter(b"T")
a.until("Surface", 20, "Alice is in")
b.enter(b"T")
b.until("Surface", 20, "Bob is in")
a.until("Bob comes into the world", 10, "Alice is told")
b.key(b"t")
b.until("Say:", 10, "Bob talks")
b.key(b"hello there\r")
a.until("Bob: hello there", 15, "Alice hears it")
a.hang_up()
b.until("Alice leaves", 25, "Bob is told Alice is gone")
b.leave()
b.hang_up()
if not os.path.exists(os.path.join(worlds, "together.sav")):
    sys.exit("FAILED: the shared world was not saved")
print("  ok: the shared world was saved")

for cell in () if VER == b"SyncTERM 1.10a" else ((8, 16), (9, 16), (8, 14), (8, 8)):      # there HD is only for who picks it
    print("HD, %dx%d characters" % cell)
    c = Call(cmd, hd=cell)
    c.enter(b"S")
    c.until(lambda: b"SyncTERM:P;" in c.new and "Day" in c.text(), 60, "the world in pictures")
    if b"LoadPBM" not in c.raw:
        c.fail("no mask sent: SyncTERM ignores a JXL's alpha")
    if VER == b"SyncTERM 1.10a":                       # it has no MIDI
        c.until(lambda: time.sleep(3) or True, 9, "no music, and none sent")
        if b"QueueMIDI" in c.raw: sys.exit("FAILED: music sent to a SyncTERM 1.10")
    else:
        c.until(lambda: re.search(rb"QueueMIDI;anetcraft-(day|night)", c.raw), 30, "with music")
    c.hang_up()
print("a screen mode without HD")
c = Call(cmd, hd=(16, 16))
c.enter(b"S")
c.until("Day", 20, "in the world")
if b"SyncTERM:P;" in c.raw:
    c.fail("sent HD pictures anyway")
c.hang_up()
print("all passed")
