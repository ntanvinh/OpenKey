"""The question about a new version (fake-github.sh answers), the tray menu, ending the program and starting it again"""
import gi
from gi.repository import Gio, GLib
from e2e import *

LATEST = "/tmp/github/repos/ntanvinh/OpenKey/releases/latest"
theme = os.environ.get("THEME", "light")


def dialog_texts():
    for i in range(Ui.app().get_child_count()):
        one = Ui(Ui.app().get_child_at_index(i))
        if one.showing() and one.node.get_role_name() in ("alert", "dialog"):
            return one, one.texts()
    return None, []


def ask(answer):
    with open(LATEST, "w") as f:
        f.write(answer)
    command("about")
    Ui.window("Giới thiệu").find("Kiểm tra bản mới...").click()
    found = until(lambda: dialog_texts() if dialog_texts()[0] else None, 5) or (None, [])
    keys("Escape"); time.sleep(.3)
    return " ".join(found[1])


def updates():
    settings()
    check("a new version is offered", "99.1.0 đã có" in ask('{"tag_name":"v99.1.0","assets":[{"name":"VOpenKey-99.1.0-linux-amd64.deb"}]}'), True)
    check("not when it has no package for Linux", "mới nhất" in ask('{"tag_name":"v99.1.0","assets":[{"name":"VOpenKey-99.1.0.dmg"}]}'), True)
    check("not an older one", "mới nhất" in ask('{"tag_name":"v1.0.0","assets":[{"name":"VOpenKey-1.0.0-linux-amd64.deb"}]}'), True)
    check("an answer that is no answer", "mới nhất" in ask("<html>"), True)
    with open(LATEST, "w") as f:
        f.write('{"tag_name":"v99.1.0","assets":[{"name":"VOpenKey-99.1.0-linux-amd64.deb"}]}')
    settings(vCheckNewVersion=1)
    found = until(lambda: dialog_texts() if dialog_texts()[0] else None, 22) or (None, [])
    check("by itself after a start", "99.1.0 đã có" in " ".join(found[1]), True)
    shot(theme + "-update")
    keys("Escape")


# --- the tray: this test is the panel -----------------------------------------------------------------------------------------

WATCHER = """<node><interface name="org.kde.StatusNotifierWatcher">
<method name="RegisterStatusNotifierItem"><arg type="s" direction="in"/></method>
<property name="IsStatusNotifierHostRegistered" type="b" access="read"/><property name="ProtocolVersion" type="i" access="read"/>
<property name="RegisteredStatusNotifierItems" type="as" access="read"/></interface></node>"""
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
items = []


def called(_c, sender, _p, _i, method, args, invocation):
    items.append((sender, args[0]))
    invocation.return_value(None)


def spin(seconds):
    end = time.time() + seconds
    while time.time() < end:
        GLib.MainContext.default().iteration(False)
        time.sleep(.01)


def call(path, interface, method, args, kind=None):
    return bus.call_sync(items[-1][0], path, interface, method, args, None, 0, 3000, None)


def layout():
    menu = call(items[-1][1], "org.freedesktop.DBus.Properties", "Get", GLib.Variant("(ss)", ("org.kde.StatusNotifierItem", "Menu"))).unpack()[0]
    entries = {}

    def walk(node):
        number, properties, children = node
        if properties.get("label"):
            entries[properties["label"]] = (number, properties.get("toggle-state"), properties.get("visible", True))
        for child in children:
            walk(child)
    walk(call(menu, "com.canonical.dbusmenu", "GetLayout", GLib.Variant("(iias)", (0, -1, []))).unpack()[1])
    return menu, entries


def choose(label):
    menu, entries = layout()
    call(menu, "com.canonical.dbusmenu", "Event", GLib.Variant("(isvu)", (entries[label][0], "clicked", GLib.Variant("i", 0), 0)))
    spin(.6)


def icon():
    return call(items[-1][1], "org.freedesktop.DBus.Properties", "Get", GLib.Variant("(ss)", ("org.kde.StatusNotifierItem", "IconName"))).unpack()[0]


def tray():
    info = Gio.DBusNodeInfo.new_for_xml(WATCHER)
    values = {"IsStatusNotifierHostRegistered": GLib.Variant("b", True), "ProtocolVersion": GLib.Variant("i", 0), "RegisteredStatusNotifierItems": GLib.Variant("as", [])}
    bus.register_object("/StatusNotifierWatcher", info.interfaces[0], called, lambda *a: values[a[4]], None)
    Gio.bus_own_name_on_connection(bus, "org.kde.StatusNotifierWatcher", 0, None, None)
    spin(.5)
    stop_app(); sh("ibus", "engine", "vopenkey"); spin(2.5)
    check("the icon is in the tray", len(items) > 0, True)
    menu, entries = layout()
    print("     ", list(entries))
    check("the menu", all(name in entries for name in ("Bật Tiếng Việt", "Mở snippet", "Mở trợ lý AI", "Kiểu gõ", "VNI", "Bảng điều khiển...", "Thoát")), True)
    check("Vietnamese is ticked", entries["Bật Tiếng Việt"][1], 1)
    check("its icon", os.path.basename(icon()), "vopenkey-vi.png")
    choose("Bật Tiếng Việt")
    check("the menu switches to English", (setting("vLanguage"), os.path.basename(icon())), ("0", "vopenkey-en.png"))
    keys("Caps_Lock"); spin(.6)
    check("Caps Lock is in the icon", os.path.basename(icon()), "vopenkey-en-caps.png")
    keys("Caps_Lock"); spin(.4)
    choose("VNI")
    check("the input type from the menu", setting("vInputType"), "1")
    choose("Bật Tiếng Việt")
    choose("Bảng điều khiển...")
    check("the control panel from the menu", bool(windows("Bộ gõ Tiếng Việt")), True)
    keys("Escape")


def quit_and_start():
    choose("Thoát"); spin(1)
    check("it ends", running(), [])
    time.sleep(1.5)
    check("and it is not started again by IBus", running(), [])
    process = subprocess.Popen(["vopenkey"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    window = Ui.window("Bộ gõ Tiếng Việt", 8)
    check("started by hand it says it is not in use yet", any("chưa phải là bộ gõ đang dùng" in t for t in window.texts()), True)
    shot(theme + "-settings-not-chosen")
    window.find("Dùng VOpenKey AI để gõ").click()
    until(lambda: sh("ibus", "engine") == "vopenkey")
    check("one button makes it the input method", sh("ibus", "engine"), "vopenkey")
    keys("Escape")
    target = Target()
    check("typing in Vietnamese (VNI was chosen above)", target.types("tie61ng "), "tiếng ")
    sh("ibus", "restart"); time.sleep(3)
    sh("ibus", "engine", "vopenkey"); time.sleep(1)
    focus(target.window)
    check("after IBus was started again", target.types("tie61ng "), "tiếng ")
    check("one program", len(running()), 1)
    process.terminate(); time.sleep(1)
    target.close()


for part in (updates, tray, quit_and_start):
    guarded(part)
finish()
