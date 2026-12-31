"""The AI that runs on this computer: installing a pretended Ollama (fake-github.sh) and a model, using it, stopping it, removing the model"""
from e2e import *

LATEST = "/tmp/github/repos/ollama/ollama/releases/latest"
OLLAMA = DATA + "/ollama"
theme = os.environ.get("THEME", "light")
settings()


def servers():
    return sh("pgrep", "-f", OLLAMA + "/bin/ollama serve").split()


def log():
    with open(STATE + "/ollama.log") as f:
        return [json.loads(line) for line in f]


def said(window, text, seconds=5):
    found = bool(until(lambda: any(text in one for one in window.texts()), seconds))
    if not found:
        print("     ", window.texts())
    return found


def opened():
    command("ai-settings")
    settings_window = Ui.window("Cài đặt AI")
    check("not installed is said", said(settings_window, "Chưa cài Ollama"), True)
    shot(theme + "-ai-settings-local")
    settings_window.find("Cài AI chạy trên máy...").click()
    window = Ui.window("Cài AI chạy trên máy")
    check("the computer is described", said(window, "GB RAM", 10), True)
    print("     ", window.texts())
    time.sleep(.5)
    shot(theme + "-local-ai")
    return window


def choose_custom(window):
    box = window.find(role="combo box")
    box.node.get_component_iface().grab_focus()
    keys("End"); time.sleep(.5)
    if not window.all("text"):  # a list that is closed opens first
        box.press(); keys("End", "Return"); time.sleep(.5)
    window.find("Tên model", "text").write("khong co")
    keys("Return")
    check("a name that cannot be one", said(window, "Tên không hợp lệ"), True)
    window.find("Tên model", "text").write("khong-co:1b")
    keys("Return")
    check("a model that does not exist", said(window, "Không tìm thấy model này"), True)
    check("it cannot be installed", window.find("Cài đặt", "push button").state("SENSITIVE"), False)
    window.find("Tên model", "text").write("thu-nghiem:1b")
    keys("Return")
    check("its size comes from the library", said(window, "Tìm thấy thu-nghiem:1b: 800 MB"), True)


def wrong_file():
    global window
    window = opened()
    choose_custom(window)
    with open(LATEST) as f:
        good = f.read()
    for name, answer, text in (("without a digest", json.dumps(dict(json.loads(good), assets=[dict(json.loads(good)["assets"][0], digest=None)])), "không cho biết mã kiểm tra"),
                               ("from another address", good.replace("https://github.com/ollama/ollama/", "https://github.com/other/ollama/"), "không cho biết mã kiểm tra"),
                               ("with another digest", good.replace('"sha256:', '"sha256:0000')[:].replace(good.split("sha256:")[1][:64], good.split("sha256:")[1][:60]), "không khớp mã SHA-256")):
        with open(LATEST, "w") as f:
            f.write(answer)
        window.find("Cài đặt", "push button").click()
        check("a file %s is refused" % name, said(window, text, 15), True)
        check("and nothing of it stays", (os.path.exists(OLLAMA), os.path.exists(DATA + "/ollama-install")), (False, False))
    shot(theme + "-local-ai-refused")
    with open(LATEST, "w") as f:
        f.write(good)


def install():
    window.find("Cài đặt", "push button").click()
    check("the download that was cut is tried again", said(window, "Tự thử lại sau 3 giây", 20), True)
    check("the signed address is not shown", any("bi-mat" in one for one in window.texts()), False)
    check("and shows how far it is", said(window, "800 MB (", 8), True)
    shot(theme + "-local-ai-installing")
    check("it is done", said(window, "Xong. Trợ lý AI giờ dùng thu-nghiem:1b", 20), True)
    time.sleep(.5)
    shot(theme + "-local-ai-done")
    check("what only an NVIDIA card uses is left out", sorted(os.listdir(OLLAMA + "/lib/ollama")), ["libggml-cpu.so"])
    check("the work folder is gone", os.path.exists(DATA + "/ollama-install"), False)
    check("the assistant uses it", (setting("AI.provider"), setting("AI.ollama.model")), ("ollama", "thu-nghiem:1b"))
    check("one server, for this computer only", (len(servers()), sh("sh", "-c", "grep -c ':2CAA .* 0A ' /proc/net/tcp"), sh("sh", "-c", "grep ':2CAA .* 0A ' /proc/net/tcp").split()[1]),
          (1, "1", "0100007F:2CAA"))
    keys("Escape")
    settings_window = Ui.window("Cài đặt AI")
    focus(windows("Cài đặt AI")[0])
    check("the settings show it", said(settings_window, "do VOpenKey AI mở"), True)
    shot(theme + "-ai-settings-local-running")
    settings_window.find("Giải phóng bộ nhớ").click()
    check("the memory is given back", said(settings_window, "Chưa nạp model nào"), True)
    settings_window.find("Dừng Ollama").click()
    check("stopped", said(settings_window, "đang tắt"), True)
    check("no server is left", servers(), [])
    keys("Escape")


def used():
    target = Target()
    keys("ctrl+alt+a")
    assistant = Ui.window("Trợ lý AI"); time.sleep(.4)
    typed("Chaof"); keys("ctrl+Return")
    until(lambda: assistant.fields()[-1].text == "Chào bạn, mình khoẻ.", 10)
    check("the assistant starts the server and answers", assistant.fields()[-1].text, "Chào bạn, mình khoẻ.")
    check("with the model", log()[-1]["body"]["model"], "thu-nghiem:1b")
    keys("Escape")
    target.close()
    sh("pkill", "-9", "-x", "vopenkey"); time.sleep(1)
    check("a program that was killed leaves no server", servers(), [])


def removed():
    settings(**{"AI.provider": "ollama", "AI.ollama.model": "thu-nghiem:1b"})
    command("ai-settings")
    Ui.window("Cài đặt AI").find("Cài AI chạy trên máy...").click()
    window = Ui.window("Cài AI chạy trên máy")
    said(window, "GB RAM", 10)
    choose_custom(window)
    window.find("Dùng model này").click()
    check("a model that is there is not downloaded again", said(window, "Model đã có sẵn trên máy", 10), True)
    said(window, "Xong.", 10)
    window.find("Xoá model này khỏi máy...").click()
    time.sleep(.5)
    dialog = until(lambda: next((one for one in (Ui(Ui.app().get_child_at_index(i)) for i in range(Ui.app().get_child_count()))
                                 if one.showing() and one.node.get_role_name() in ("alert", "dialog")), None))
    shot(theme + "-local-ai-remove")
    dialog.find("Xoá", "push button").click()
    check("removed", said(window, "Đã xoá thu-nghiem:1b"), True)
    check("asked of Ollama", (log()[-1]["method"], log()[-1]["body"]), ("DELETE", {"model": "thu-nghiem:1b"}))
    check("it can be installed again", bool(window.find("Cài đặt", "push button")), True)
    keys("Escape")
    stop_app(); time.sleep(.5)
    check("ended with the program", servers(), [])


for part in (wrong_file, install, used, removed):
    guarded(part)
finish()
