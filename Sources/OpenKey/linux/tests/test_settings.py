"""The control panel, recording a shortcut, the switch per program, export and import, the reset, Caps Lock, start-up"""
from e2e import *

settings()
target = Target()
theme = os.environ.get("THEME", "light")
AUTOSTART = os.path.expanduser("~/.config/autostart/vn.io.lssoft.vopenkey.desktop")


def panel():
    command("settings")
    window = Ui.window("Bộ gõ Tiếng Việt")
    window.find("Đặt dấu oà, uý (thay vì òa, úy)").click()
    check("saved at once", setting("vUseModernOrthography"), "1")
    window.find("Tiếng Anh", "radio button").click()
    check("the language too", setting("vLanguage"), "0")
    window.find("Tiếng Việt", "radio button").click()
    window.find("Hệ thống", "page tab").press()
    shot(theme + "-settings-system")
    check("start-up file", os.path.exists(AUTOSTART), True)
    window.find("Khởi động cùng Linux").click()
    check("start-up file is taken away", os.path.exists(AUTOSTART), False)
    window.find("Gõ tắt", "page tab").press()
    shot(theme + "-settings-macro")
    keys("Escape")
    focus(target.window)
    check("in use at once", target.types("hoaf "), "hoà ")


def shortcut():
    command("features")
    window = Ui.window("Gợi ý, snippet")
    button = window.find("Mở snippet", "push button")
    button.press()
    keys("ctrl+alt+c"); time.sleep(.3)
    shot(theme + "-shortcut-conflict")
    check("a shortcut in use is refused", any("đang dùng để" in t for t in window.texts()), True)
    keys("ctrl+alt+k"); time.sleep(.3)
    check("a new shortcut", setting("vSnippetHotKey"), str(0x300 | ord("K")))
    keys("Escape"); focus(target.window)
    keys("ctrl+alt+k")
    check("it opens the snippets", bool(Ui.window("Snippet - ")), True)
    keys("Escape")
    focus(target.window)


def modifiers_only():
    command("settings")
    window = Ui.window("Bộ gõ Tiếng Việt")
    window.all("push button")[0].press()
    sh("xdotool", "keydown", "ctrl", "keydown", "shift", "keyup", "shift", "keyup", "ctrl"); time.sleep(.4)
    check("Ctrl + Shift alone is recorded", setting("vSwitchKeyStatus"), str(0x9FE))
    keys("Escape"); focus(target.window)
    sh("xdotool", "keydown", "ctrl", "keydown", "shift", "keyup", "shift", "keyup", "ctrl"); time.sleep(.4)
    check("it switches", target.types("tieengs "), "tieengs ")
    typed("ABC "); time.sleep(.2)
    keys("ctrl+shift+Left"); time.sleep(.2)
    check("not when another key was pressed", target.types("tieengs "), "tieengs ")
    sh("xdotool", "keydown", "ctrl", "keydown", "shift", "keyup", "shift", "keyup", "ctrl"); time.sleep(.4)
    check("and back", target.types("tieengs "), "tiếng ")


def per_program():
    settings(vUseSmartSwitchKey=1)
    focus(target.window); target.types("a ")
    keys("alt+z"); time.sleep(.3)
    other = subprocess.Popen([sys.executable, HERE + "/target.py", "Vok-other"], env=dict(os.environ, VOK_TARGET=STATE + "/other.json"),
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    atexit.register(other.kill)
    window = until(lambda: [w for w in windows("Đích gõ thử") if w != target.window], 8)[0]
    focus(window); typed("a"); keys("alt+z"); time.sleep(.3)
    keys("ctrl+a"); typed("tieengs "); time.sleep(.3)
    with open(STATE + "/other.json") as f:
        check("Vietnamese in one program", json.load(f)["text"], "tiếng ")
    focus(target.window); time.sleep(.3)
    check("English in the other", target.types("tieengs "), "tieengs ")
    focus(window); keys("ctrl+a"); typed("tieengs "); time.sleep(.3)
    with open(STATE + "/other.json") as f:
        check("and back again", json.load(f)["text"], "tiếng ")
    other.kill(); other.wait()
    focus(target.window)


def capslock():
    settings()
    focus(target.window); target.clear()
    keys("Caps_Lock"); time.sleep(.5)
    check("a notice for Caps Lock", any("Caps Lock" in t for t in Ui.window("VOpenKey AI").texts()) or bool(windows("VOpenKey AI")), True)
    shot(theme + "-capslock")
    typed("tieengs "); time.sleep(.3)
    check("capitals with marks", target.read(), "TIẾNG ")
    keys("Caps_Lock"); time.sleep(.3)


def reset():
    settings(vInputType=1, vUseModernOrthography=1)
    command("settings")
    window = Ui.window("Bộ gõ Tiếng Việt")
    window.find("Cài đặt gốc").click()
    time.sleep(.6); shot(theme + "-reset")
    check("it did not end", len(running()), 1)
    dialog = until(lambda: next((one for one in (Ui(Ui.app().get_child_at_index(i)) for i in range(Ui.app().get_child_count()))
                                 if one.showing() and one.all("push button", "Thiết lập lại")), None))
    dialog.find("Thiết lập lại", "push button").click()
    time.sleep(.4)
    check("the settings are as they were at first", (setting("vInputType"), setting("vUseModernOrthography")), ("0", "0"))


def one_program():
    check("one program", len(running()), 1)
    subprocess.run(["vopenkey", "--wrong"], timeout=5, stderr=subprocess.DEVNULL)
    check("a wrong command changes nothing", len(running()), 1)
    check("version", sh("vopenkey", "--version").startswith("VOpenKey AI 3."), True)


for part in (panel, shortcut, modifiers_only, per_program, capslock, one_program, reset):
    guarded(part)
target.close()
finish()
