"""Typing in programs people use: Mousepad (GTK), FeatherPad (Qt), xterm (XIM), GNOME Terminal (VTE) and Chrome"""
import re, signal
from e2e import *

SOURCE, WANT = "Tieengs Vieetj ddeejp lawms, windows ddaays ", "Tiếng Việt đẹp lắm, windows đấy "
SOURCE = SOURCE.replace("ddeejp", "ddejp")


def program(name, args, title, read, before=lambda: None, source=SOURCE, want=WANT, delay=30):
    process = subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    atexit.register(lambda: process.poll() is None and os.killpg(process.pid, signal.SIGKILL))
    found = until(lambda: windows(title), 20)
    if not found:
        shot("fail-" + name)
        check(name + " opens", False, True)
        return
    time.sleep(1.5)
    focus(found[-1])
    before()
    typed(source, delay)
    time.sleep(.5)
    got = read(found[-1])
    check(name, got, want)
    if got != want:
        shot("fail-" + name)
    os.killpg(process.pid, signal.SIGKILL)
    process.wait()
    time.sleep(.3)


def copied(_):
    sh("ibus", "engine")
    keys("ctrl+a", "ctrl+c")
    time.sleep(.4)
    return sh("sh", "-c", "timeout 2 xclip -o -selection clipboard; echo .")[:-1]


def from_file(_):
    keys("Return", "ctrl+d")
    time.sleep(.4)
    with open("/tmp/typed.txt") as f:
        return f.read().rstrip("\n")


settings()
program("mousepad", ["mousepad", "--disable-server"], "Mousepad|Không tên|Untitled", copied)
program("featherpad", ["featherpad"], "FeatherPad|Untitled", copied)
program("xterm", ["xterm", "-fa", "DejaVu Sans Mono", "-T", "vokxterm", "-e", "sh", "-c", "cat > /tmp/typed.txt"], "vokxterm", from_file)
program("xterm, fast", ["xterm", "-fa", "DejaVu Sans Mono", "-T", "vokxterm", "-e", "sh", "-c", "cat > /tmp/typed.txt"], "vokxterm", from_file, delay=20)
program("gnome-terminal, fast", ["gnome-terminal", "--wait", "--title=vokterm", "--", "sh", "-c", "cat > /tmp/typed.txt"], "vokterm", from_file, delay=5)
program("featherpad, fast", ["featherpad"], "FeatherPad|Untitled", copied, delay=5)
program("gnome-terminal", ["gnome-terminal", "--wait", "--title=vokterm", "--", "sh", "-c", "cat > /tmp/typed.txt"], "vokterm", from_file)
if os.path.exists("/opt/google/chrome/chrome"):
    page = "data:text/html;charset=utf-8,<title>trang</title><textarea id=t autofocus rows=9 cols=60 oninput=\"document.title='['+t.value+']'\"></textarea>"
    title = lambda window: re.sub(r"\] - Google Chrome$", "", sh("xdotool", "getwindowname", window) + "")[1:]
    program("chrome", ["/opt/google/chrome/chrome", "--no-sandbox", "--no-first-run", "--disable-gpu", "--user-data-dir=/tmp/chrome", page],
            "trang", title)
    program("chrome, fast", ["/opt/google/chrome/chrome", "--no-sandbox", "--no-first-run", "--disable-gpu", "--user-data-dir=/tmp/chrome2", page],
            "trang", title, delay=5)
finish()
