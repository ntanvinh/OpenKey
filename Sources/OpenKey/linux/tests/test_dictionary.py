"""The dictionaries: one from a file, one from the internet, looking up from another program; export and import of the settings"""
import struct, zipfile
from e2e import *

settings()
target = Target()
theme = os.environ.get("THEME", "light")


def choose(path):
    """In the file window of GTK"""
    time.sleep(.6)
    set_clipboard(path)
    keys("ctrl+l"); time.sleep(.3)
    keys("ctrl+a", "ctrl+v"); time.sleep(.3)
    keys("Return"); time.sleep(.8)


def small_dictionary():
    words = [("hello", "xin chào"), ("house", "ngôi nhà"), ("world", "thế giới")]
    data, index = b"", b""
    for word, meaning in words:
        text = meaning.encode()
        index += word.encode() + b"\0" + struct.pack(">II", len(data), len(text))
        data += text
    ifo = "StarDict's dict ifo file\nversion=2.4.2\nwordcount=%d\nidxfilesize=%d\nbookname=Từ điển thử\nsametypesequence=m\n" % (len(words), len(index))
    with zipfile.ZipFile("/tmp/thu.zip", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("thu.ifo", ifo); z.writestr("thu.idx", index); z.writestr("thu.dict", data)


def import_file():
    small_dictionary()
    command("dictionary")
    window = Ui.window("Từ điển VOpenKey AI")
    window.find("Thêm từ máy...").click()
    choose("/tmp/thu.zip")
    check("it is in the list", bool(until(lambda: any("Từ điển thử" in t for t in window.texts()), 5)), True)
    shot(theme + "-dictionary-manager")
    keys("Escape"); time.sleep(.3)


def look_up():
    focus(target.window)
    target.types("hello ")
    keys("ctrl+a"); time.sleep(.5)
    keys("ctrl+alt+d")
    window = Ui.window("Từ điển VOpenKey AI"); time.sleep(.8)
    shot(theme + "-dictionary-entry")
    check("the meaning of the selected word", any("xin chào" in t for t in window.texts()), True)
    window.find("☆ Lưu").click()
    window.find("Phát âm").click(); time.sleep(1)
    check("speech is asked for", bool(sh("pgrep", "-f", "speech-dispatcher|spd-say|espeak")) or any("Phát âm" in t or "đọc" in t for t in window.texts()), True)
    window.find("Từ cần tra").write("hous"); time.sleep(.5)
    check("while typing", any("house" in t for t in window.texts()), True)
    window.find("Từ cần tra").write("zzzz"); time.sleep(.5)
    shot(theme + "-dictionary-none")
    print("     ", window.texts()[:8])
    keys("Escape"); keys("Escape"); time.sleep(.3)


def download():
    command("dictionary")
    window = Ui.window("Từ điển VOpenKey AI"); time.sleep(.4)
    if not window.all(name="Tra cứu"):
        window.find("Bộ từ điển").click()
    row = [one for one in window.all("push button", "Tải bộ này")]
    row[1].click(); time.sleep(.2)
    shot(theme + "-dictionary-download")
    done = until(lambda: any(name.startswith("vi-en") and name.endswith(".vdict") for name in os.listdir(DATA + "/LookupDictionaries")), 45)
    check("a dictionary from the internet", bool(done), True)
    window.find("Tra cứu").click()
    window.find("Từ cần tra").write("nhaf"); time.sleep(1)
    shot(theme + "-dictionary-real")
    check("a real entry", any("house" in t for t in window.texts()), True)
    keys("Escape"); keys("Escape"); time.sleep(.3)


def export_import():
    settings(vInputType=1, vSuggestEnabled=1, vAIHotKey=0x34A)
    command("features")
    window = Ui.window("Gợi ý, snippet")
    window.find("Xuất cấu hình...").click()
    choose("/tmp/cau-hinh.json")
    check("exported", os.path.exists("/tmp/cau-hinh.json"), True)
    exported = json.load(open("/tmp/cau-hinh.json"))
    check("what is in it", (exported["platform"], "key" in json.dumps(exported["ai"]).lower().replace("hotkey", "")), ("linux", False))
    settings()
    command("features")
    window = Ui.window("Gợi ý, snippet")
    window.find("Nhập cấu hình...").click()
    choose("/tmp/cau-hinh.json")
    shot(theme + "-import")
    dialog = until(lambda: next((one for one in (Ui(Ui.app().get_child_at_index(i)) for i in range(Ui.app().get_child_count()))
                                 if one.showing() and one.all("push button", "Áp dụng")), None))
    dialog.find("Áp dụng", "push button").click(); time.sleep(.6)
    check("imported", (setting("vInputType"), setting("vSuggestEnabled"), setting("vAIHotKey")), ("1", "1", str(0x34A)))
    keys("Escape"); focus(target.window)
    check("in use at once", target.types("tie61ng "), "tiếng ")


for part in (import_file, look_up, download, export_import):
    guarded(part)
target.close()
finish()
