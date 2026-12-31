"""Every window opens from the command line; a picture of each is kept"""
from e2e import *

WINDOWS = {"settings": "", "features": "", "macro": "", "convert": "", "donate": "", "about": "", "ai-settings": "", "dictionary": "", "snippets": "", "ai": ""}
LOWEST = {"settings": 760, "donate": 640}  # they were as high as the screen, half of it empty
theme = os.environ.get("THEME", "light")
height = int(sh("xdotool", "getdisplaygeometry").split()[1])
settings()
target = Target()
target.types("Xin chaof ")
for name in WINDOWS:
    before = set(windows("."))
    sh("vopenkey", "--" + name)
    new = until(lambda: set(windows(".")) - before, 4)
    check("%s opens" % name, bool(new), True)
    time.sleep(.8)
    shot("%s-%s" % (theme, name))
    for window in new or []:
        size = sh("xdotool", "getwindowgeometry", "--shell", window).split("\n")[3:5]
        print("     ", sh("xdotool", "getwindowname", window), size)
        check("%s is not higher than the screen" % name, int(size[1].split("=")[1]) <= height - 20, True)
        check("%s has no empty space below" % name, int(size[1].split("=")[1]) <= LOWEST.get(name, 9999), True)
    keys("Escape"); time.sleep(.3)
    for window in set(windows(".")) & set(new or []):
        sh("wmctrl", "-i", "-c", hex(int(window)))
    time.sleep(.3)
check("still the same program", len(running()), 1)
finish()
