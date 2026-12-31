"""Snippets, the list that changes the case of selected text, and quick conversion"""
from e2e import *

settings()
target = Target()
theme = os.environ.get("THEME", "light")


def snippets():
    target.types("Xin chaof ")
    keys("ctrl+alt+s")
    window = Ui.window("Snippet")
    time.sleep(.3)
    shot(theme + "-snippets")
    typed("tieengs"); time.sleep(.3)
    typed("zzz"); time.sleep(.3)
    check("nothing found is said", any("Không có snippet nào khớp" in t for t in window.texts()), True)
    keys("Escape"); time.sleep(.2)
    first = window.all("label")[0].text
    keys("Return")
    time.sleep(.8)
    got = target.read()
    print("     ", repr(first), repr(got[:120]))
    check("Enter writes the snippet", got.startswith("Xin chào ") and len(got) > 20, True)


def own_snippet():
    command("snippets")
    Ui.window("Snippet").find("Quản lý snippet...").click()
    window = Ui.window("Quản lý snippet")
    shot(theme + "-snippet-editor")
    window.find("Thêm").click()
    fields = window.fields()
    print("     ", [one.name for one in fields])
    fields[1].write("Chuwx kys rieeng")
    fields[3].write("Traan trongj, {clipboard} {date}")
    shot(theme + "-snippet-editor-new")
    keys("Escape"); time.sleep(.3)
    set_clipboard("ABC")
    focus(target.window); target.clear()
    keys("ctrl+alt+s"); Ui.window("Snippet"); time.sleep(.3)
    typed("chu ky rieng"); time.sleep(.3)
    keys("Return")
    until(target.read, 3)
    check("own snippet with the clipboard and the date", target.read(), "Trân trọng, ABC " + time.strftime("%d/%m/%Y"))
    with open(DATA + "/Snippets/snippets.json") as f:
        check("saved", "Chữ ký riêng" in f.read(), True)


def case_list():
    target.types("xin chaof vieetj nam")
    keys("ctrl+a"); time.sleep(.8)
    check("the list comes up when text is selected", bool(windows("Đổi chữ hoa thường")), True)
    shot(theme + "-case")
    rows = [one.name for one in Ui.window("Đổi chữ hoa thường").all("push button")]
    print("     ", rows)
    keys("alt+3"); time.sleep(.6)
    check("Alt+3 changes the case", target.read(), "XIN CHÀO VIỆT NAM")
    keys("ctrl+a"); time.sleep(.8)
    typed("a"); time.sleep(.3)
    check("a letter replaces the selection and hides the list", (target.read(), windows("Đổi chữ hoa thường")), ("a", []))
    target.types("mootj hai")
    keys("ctrl+a"); time.sleep(.7); keys("ctrl+alt+c"); time.sleep(.4)
    keys("Down", "Return"); time.sleep(.6)
    print("     ", repr(target.read()))
    check("the shortcut hands it the arrows and Enter", target.read() != "một hai" and target.read().lower() == "một hai", True)
    keys("End"); time.sleep(.6); keys("ctrl+alt+c"); time.sleep(.5)
    check("nothing selected is said", bool(windows("Đổi chữ hoa thường")), True)
    shot(theme + "-case-empty")
    keys("Escape"); time.sleep(.3)


def copy_row():
    target.types("sao cheps"); keys("ctrl+a"); time.sleep(.8)
    Ui.window("Đổi chữ hoa thường").all("push button")[0].press(); time.sleep(.3)
    check("copy", clipboard(), "sao chép")
    check("the text is as it was", target.read(), "sao chép")


def convert():
    set_clipboard("Tiếng Việt")
    command("convert")
    window = Ui.window("Công cụ chuyển mã")
    window.find("Loại bỏ dấu câu").click()
    window.find("Chuyển mã", "push button").click()
    time.sleep(.4)
    shot(theme + "-convert-done")
    check("marks are taken off", clipboard(), "Tieng Viet")
    keys("Escape"); time.sleep(.3); keys("Escape")
    set_clipboard("Đường phố")
    command("quick-convert"); time.sleep(.6)
    check("quick conversion", clipboard(), "Duong pho")


for part in (snippets, own_snippet, case_list, copy_row, convert):
    guarded(part)
target.close()
finish()
