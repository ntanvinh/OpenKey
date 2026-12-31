"""The suggestion bar and the abbreviations"""
from e2e import *

target = Target()


def bar():
    return until(lambda: windows("VOpenKey AI - Gợi ý"), 1.5)


def words():
    settings(vSuggestEnabled=1)
    target.clear(); typed("tieengs"); time.sleep(.3)
    check("the bar shows", bool(bar()), True)
    offered = [one.name for one in Ui.window("VOpenKey AI - Gợi ý").all("push button")]
    print("     ", offered)
    check("it offers the word", any("tiếng" in t for t in offered), True)
    shot(os.environ.get("THEME", "light") + "-suggestions")
    keys("Tab"); time.sleep(.3)
    check("Tab takes the first", target.read(), offered[0] + " ")
    typed(","); time.sleep(.2)
    check("a comma takes the place of the space", target.read(), offered[0] + ",")
    target.clear(); typed("vieejt"); time.sleep(.3)
    second = [one.name for one in Ui.window("VOpenKey AI - Gợi ý").all("push button")][1]
    keys("alt+2"); time.sleep(.3)
    check("Alt+2 takes the second", target.read(), second + " ")
    target.clear(); typed("vieejt"); time.sleep(.3); keys("Escape"); time.sleep(.2)
    check("Esc hides it", windows("VOpenKey AI - Gợi ý"), [])
    target.clear(); typed("vieejt"); time.sleep(.3)
    Ui.window("VOpenKey AI - Gợi ý").all("push button")[0].press(); time.sleep(.3)
    check("a click takes a word", target.read().startswith("việt"), True)
    check("the program kept the keyboard", (typed("a"), time.sleep(.2), target.read()[-1])[2], "a")
    target.clear(); typed("tieengs vieejt "); time.sleep(.3)
    check("the next word is offered after a space", bool(bar()), True)
    target.field("password"); typed("tieengs"); time.sleep(.4)
    check("no bar in a password", windows("VOpenKey AI - Gợi ý"), [])
    target.field("text")


def learned():
    target.clear()
    for _ in range(4):
        typed("zuyeenr zuyeenr ")
    stop_app()
    check("words are learned in a file", os.path.exists(DATA + "/learned.txt"), True)
    start_app()


def macro_table():
    settings(vMacroConfirm=0)
    command("macro")
    window = Ui.window("Bảng gõ tắt")
    window.fields()[0].write("vnn")
    window.fields()[1].write("Vieetj Nam ddoocj laapj")
    window.find("+ Thêm").click()
    shot(os.environ.get("THEME", "light") + "-macro-filled")
    check("in the table", any("vnn" in one.name for one in window.all("table cell")), True)
    window.find("Đóng").click()
    focus(target.window)
    check("the abbreviation is replaced", target.types("vnn "), "Việt Nam độc lập ")
    check("and with a full stop", target.types("vnn."), "Việt Nam độc lập.")
    stop_app(); start_app(); focus(target.window)
    check("it is kept", target.types("a vnn "), "a Việt Nam độc lập ")


def macro_confirm():
    command("features")
    window = Ui.window("Gợi ý, snippet")
    window.find("Gõ tắt: chờ bạn chọn").click()
    keys("Escape"); focus(target.window)
    target.clear(); typed("vnn"); time.sleep(.4)
    check("the bar offers the full text", bool(bar()), True)
    keys("Tab"); time.sleep(.3)
    check("Tab writes it", target.read().rstrip(), "Việt Nam độc lập")
    check("a space leaves it", target.types("vnn "), "vnn ")


for part in (words, learned, macro_table, macro_confirm):
    guarded(part)
target.close()
finish()
