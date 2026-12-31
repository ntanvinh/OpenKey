"""What the end-to-end tests share: the keyboard, the program they type into, the settings of VOpenKey AI, and the count of what passed."""
import atexit, configparser, json, os, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
STATE = "/tmp/vok-e2e"
TARGET = STATE + "/target.json"
OUT = os.environ.get("VOK_OUT", "/out")
SETTINGS = os.path.expanduser("~/.config/VOpenKey/settings.ini")
DATA = os.path.expanduser("~/.local/share/VOpenKey")
passed, failed = 0, []


def sh(*args, check=False, **more):
    return subprocess.run(args, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, check=check,
                          timeout=30, **more).stdout.strip()


def check(name, got, want):
    global passed
    if got == want:
        passed += 1
        print("ok   %s" % name, flush=True)
    else:
        failed.append(name)
        print("FAIL %s\n     got  %r\n     want %r" % (name, got, want), flush=True)


def until(condition, seconds=4):
    end = time.time() + seconds
    while time.time() < end:
        value = condition()
        if value:
            return value
        time.sleep(0.05)
    return condition()


def finish():
    print("%d passed, %d failed%s" % (passed, len(failed), "".join("\n  " + name for name in failed)))
    sys.exit(1 if failed else 0)


# --- the keyboard -------------------------------------------------------------------------------------------------------------

def keys(*names):
    sh("xdotool", "key", "--delay", "25", *names)


def typed(text, delay=25):
    sh("xdotool", "type", "--delay", str(delay), "--", text)


def windows(name):
    return [w for w in sh("xdotool", "search", "--onlyvisible", "--name", name).split() if w]


def focus(window):
    sh("xdotool", "windowactivate", "--sync", window)
    time.sleep(0.25)


def shot(name):
    os.makedirs(OUT, exist_ok=True)
    path = "%s/%s.png" % (OUT, name)
    if os.path.exists(path):
        os.remove(path)
    sh("scrot", path)
    return path


# --- VOpenKey AI --------------------------------------------------------------------------------------------------------------

def running():
    return sh("pgrep", "-x", "vopenkey").split()


def stop_app():
    sh("ibus", "engine", "xkb:us::eng")
    sh("pkill", "-x", "vopenkey")
    until(lambda: not running())


def start_app():
    sh("ibus", "engine", "vopenkey")
    until(running)
    until(lambda: sh("ibus", "engine") == "vopenkey")
    time.sleep(0.6)


def setting(name):
    file = configparser.RawConfigParser()
    file.optionxform = str
    file.read(SETTINGS)
    return file.get("VOpenKey", name, fallback=None)


def settings(**values):
    """Starts the program again with these settings and nothing else"""
    stop_app()
    os.makedirs(os.path.dirname(SETTINGS), exist_ok=True)
    values = dict({"vCheckNewVersion": 0, "vUseSmartSwitchKey": 0, "vShowOnStartup": 0}, **values)
    with open(SETTINGS, "w") as f:
        f.write("[VOpenKey]\n" + "".join("%s=%s\n" % one for one in values.items()))
    start_app()


# --- the program that is typed into --------------------------------------------------------------------------------------------

class Target:
    def __init__(self, wm_class="Vok-target"):
        if os.path.exists(TARGET):
            os.remove(TARGET)
        self.process = subprocess.Popen([sys.executable, HERE + "/target.py", wm_class], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                        stderr=subprocess.DEVNULL)
        atexit.register(self.process.kill)
        self.window = until(lambda: windows("Đích gõ thử"), 8)[0]
        focus(self.window)
        until(lambda: os.path.exists(TARGET))

    def read(self, field="text"):
        with open(TARGET) as f:
            return json.load(f)[field]

    def clear(self):
        """An empty field with the keyboard, and no word in the memory of the input method"""
        keys("ctrl+a", "Delete")
        until(lambda: self.read(self.read("focus") or "text") == "")
        time.sleep(0.05)

    def field(self, name):
        for _ in range(5):
            if self.read("focus") == name:
                return
            keys("ctrl+Tab")
            time.sleep(0.15)

    def types(self, text, field="text", delay=25):
        self.clear()
        typed(text, delay)
        time.sleep(0.25)
        return self.read(field)

    def close(self):
        self.process.terminate()
        self.process.wait()


# --- the windows of VOpenKey AI, through what a screen reader sees ------------------------------------------------------------

class Ui:
    """A widget (or a whole window) found by its name and role"""
    def __init__(self, node):
        self.node = node

    @staticmethod
    def app():
        import gi
        gi.require_version("Atspi", "2.0")
        from gi.repository import Atspi
        desktop = Atspi.get_desktop(0)
        desktop.clear_cache()
        for i in range(desktop.get_child_count()):
            child = desktop.get_child_at_index(i)
            if child and child.get_name() == "vopenkey":
                return child
        return None

    @staticmethod
    def window(title, seconds=5):
        def look():
            app = Ui.app()
            if not app:
                return None
            app.clear_cache()
            for i in range(app.get_child_count()):
                child = app.get_child_at_index(i)
                if child and title in (child.get_name() or "") and Ui(child).showing():
                    return Ui(child)
        found = until(look, seconds)
        if not found:
            print("     no window %r; there are %r" % (title, [Ui.app().get_child_at_index(i).get_name() for i in range(Ui.app().get_child_count())]))
        return found

    def showing(self):
        from gi.repository import Atspi
        return self.node.get_state_set().contains(Atspi.StateType.SHOWING)

    def state(self, name):
        from gi.repository import Atspi
        self.node.clear_cache()
        return self.node.get_state_set().contains(getattr(Atspi.StateType, name))

    def all(self, role=None, name=None, hidden=False):
        found, stack = [], [self.node]
        while stack:
            node = stack.pop()
            if node is None:
                continue
            if node is not self.node:
                one = Ui(node)
                if not hidden and not one.showing():
                    continue
                if (role is None or node.get_role_name() == role) and (name is None or name in (node.get_name() or "")):
                    found.append(one)
            stack.extend(node.get_child_at_index(i) for i in reversed(range(min(node.get_child_count(), 400))))
        return found

    def find(self, name=None, role=None, seconds=4):
        def look():
            self.node.clear_cache()
            found = self.all(role, name)
            exact = [one for one in found if one.name == name]
            return (exact or found or [None])[0]
        found = until(look, seconds)
        if found is None:
            raise LookupError("%s %r is not in %r" % (role, name, self.name))
        return found

    @property
    def name(self):
        return self.node.get_name() or ""

    @property
    def text(self):
        from gi.repository import Atspi
        self.node.clear_cache()
        return Atspi.Text.get_text(self.node, 0, -1) if self.node.get_text_iface() else self.name

    def texts(self):
        return [one.text for one in self.all() if one.node.get_role_name() in ("label", "status bar", "text")]

    def fields(self):
        """The text fields as they are read, line by line"""
        from gi.repository import Atspi
        def place(one):
            box = one.node.get_component_iface().get_extents(Atspi.CoordType.WINDOW)
            return box.y // 8, box.x
        return sorted(self.all("text"), key=place)

    def click(self):
        self.node.get_action_iface().do_action(0)
        time.sleep(.25)
        return self

    def press(self):
        """With the mouse, as a person does"""
        from gi.repository import Atspi
        place = self.node.get_component_iface().get_extents(Atspi.CoordType.SCREEN)
        sh("xdotool", "mousemove", str(place.x + place.width // 2), str(place.y + place.height // 2), "click", "1")
        time.sleep(.25)
        return self

    def write(self, text):
        self.node.get_component_iface().grab_focus()
        time.sleep(.1)
        keys("ctrl+a", "Delete")
        typed(text)
        time.sleep(.15)
        return self

    def tree(self, depth=0):
        for i in range(self.node.get_child_count()):
            child = self.node.get_child_at_index(i)
            if child:
                print("  " * depth, child.get_role_name(), repr(child.get_name()), "" if Ui(child).showing() else "(hidden)")
                Ui(child).tree(depth + 1)


def command(name):
    subprocess.run(["vopenkey", "--" + name], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10)


def clipboard():
    return sh("sh", "-c", "timeout 2 xclip -o -selection clipboard; echo .")[:-1]


def set_clipboard(text):
    subprocess.run(["xclip", "-selection", "clipboard"], input=text, text=True, stdout=subprocess.DEVNULL, timeout=5)


def guarded(function):
    """One part of a test file: when it breaks the others still run"""
    try:
        function()
    except Exception as error:
        import traceback
        failed.append(function.__name__)
        print("FAIL %s: %s" % (function.__name__, traceback.format_exc().strip()), flush=True)
        shot("fail-" + function.__name__)
        keys("Escape")
