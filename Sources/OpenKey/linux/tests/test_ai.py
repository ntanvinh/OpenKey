"""The assistant with a service (a pretended one on this computer), the key store, and Codex (a pretended program)"""
import shutil
from e2e import *

PORT = "18765"
server = subprocess.Popen([sys.executable, HERE + "/fake_ai.py", PORT], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
atexit.register(server.kill)
theme = os.environ.get("THEME", "light")
KEY = "sk-thu-nghiem-khong-that-123456"
settings(**{"AI.provider": "custom", "AI.custom.baseURL": "http://127.0.0.1:%s/v1" % PORT, "AI.custom.model": "thu-nghiem-1"})
target = Target()


def log(name="ai"):
    try:
        with open(STATE + "/%s.log" % name) as f:
            return [json.loads(line) for line in f]
    except FileNotFoundError:
        return []


def assistant():
    return Ui.window("Trợ lý AI")


def result(window):
    return window.fields()[-1].text


def key_store():
    command("ai-settings")
    window = Ui.window("Cài đặt AI")
    window.find("API key", "password text").write(KEY)
    window.find("Lưu key").click()
    time.sleep(1)
    shot(theme + "-ai-settings-key")
    print("     ", window.texts())
    check("the key is in the keyring", sh("secret-tool", "lookup", "provider", "custom"), KEY)
    everything = sh("grep", "-rl", KEY, os.path.expanduser("~/.config/VOpenKey"), DATA)
    check("and in no file of ours", everything, "")
    window.find("Kiểm tra kết nối").click()
    check("the connection test answers", bool(until(lambda: any("Kết nối tốt" in t for t in window.texts()), 5)), True)
    check("the key goes with the request", log()[-1]["auth"], "Bearer " + KEY)
    check("the models of the service were asked", any(one["path"] == "/v1/models" for one in log() if isinstance(one, dict)), True)
    shot(theme + "-ai-settings-tested")
    keys("Escape")


def write_and_insert():
    focus(target.window); target.types("Thuw: ")
    keys("ctrl+alt+a")
    window = assistant()
    time.sleep(.4)
    typed("Vieets thuw camr own")
    time.sleep(.2)
    keys("ctrl+Return")
    want = "Kính gửi anh chị,\ncảm ơn vì đã chờ."
    until(lambda: result(window) == want, 6)
    check("the answer", result(window), want)
    until(lambda: any(t.startswith("Xong.") for t in window.texts()), 4)
    time.sleep(.5)  # the buttons change colour slowly
    shot(theme + "-ai-answer")
    check("the request in Vietnamese", "Viết thư cảm ơn" in json.dumps(log()[-1]["body"], ensure_ascii=False), True)
    keys("ctrl+shift+Return"); time.sleep(1)
    check("written into the program", target.read(), "Thư: " + want)


def selection_and_preset():
    target.types("cho toi hoi")
    keys("ctrl+a"); time.sleep(.6)
    keys("ctrl+alt+a")
    window = assistant(); time.sleep(.5)
    check("the selected text is taken", any("cho toi hoi" in one.text for one in window.fields()), True)
    window.find("Lịch sự", "toggle button").click()
    until(lambda: result(window).endswith("chờ."), 6)
    body = json.dumps(log()[-1]["body"], ensure_ascii=False)
    check("the preset sends its instruction and the text", "cho toi hoi" in body and "Chỉ trả về nội dung" in body, True)
    until(lambda: any(t.startswith("Xong.") for t in window.texts()), 4)
    keys("ctrl+shift+c"); time.sleep(.5)
    check("copied and closed", (clipboard(), windows("Trợ lý AI")), ("Kính gửi anh chị,\ncảm ơn vì đã chờ.", []))


def stop_and_error():
    focus(target.window)
    keys("ctrl+alt+a")
    window = assistant(); time.sleep(.3)
    keys("ctrl+a"); typed("vieets chaamj"); time.sleep(.2); keys("ctrl+Return"); time.sleep(1)
    window.find("Dừng").click(); time.sleep(.6)
    check("stopped is said", any("Đã dừng" in t for t in window.texts()), True)
    check("the service was let go", bool(until(lambda: log()[-1] == "stopped", 3)), True)
    window.fields()[0].write("sai key"); keys("ctrl+Return"); time.sleep(1)
    print("     ", [t for t in window.texts() if "key" in t])
    check("a refused key is said", any("key" in t and "không" in t for t in window.texts()), True)
    shot(theme + "-ai-error")
    keys("Escape"); time.sleep(.3)


def own_presets():
    keys("ctrl+alt+a")
    window = assistant(); time.sleep(.3)
    window.find("Tuỳ chỉnh...").click()
    sheet = Ui.window("Kiểu chuyển đổi của bạn")
    sheet.find("Thêm", "push button").click()
    fields = [one for one in sheet.fields() if one.state("EDITABLE")]
    fields[0].write("Kieeur cuar tooi")
    fields[-1].write("Vieets laij thaatj ngawns")
    shot(theme + "-ai-own-preset")
    sheet.find("Xong").click()
    time.sleep(.3)
    tab = window.find("Yêu thích")
    tab.click(); time.sleep(.3)
    check("own preset under favourites", bool(window.all("toggle button", "Kiểu của tôi")), True)
    shot(theme + "-ai-favourites")
    keys("Escape"); time.sleep(.3)


def codex():
    os.makedirs(os.path.expanduser("~/.local/bin"), exist_ok=True)
    shutil.copy(HERE + "/fake_codex.py", os.path.expanduser("~/.local/bin/codex"))
    os.chmod(os.path.expanduser("~/.local/bin/codex"), 0o755)
    settings(**{"AI.provider": "codex-cli"})
    command("ai-settings")
    window = Ui.window("Cài đặt AI"); time.sleep(2)
    print("     ", window.texts())
    check("signed in is seen", any("ChatGPT" in t for t in window.texts()), True)
    shot(theme + "-ai-settings-codex")
    keys("Escape"); time.sleep(.3)
    focus(target.window); target.clear()
    keys("ctrl+alt+a")
    window = assistant(); time.sleep(.5)
    keys("ctrl+a"); typed("chaof"); time.sleep(.2); keys("ctrl+Return")
    until(lambda: "Codex giả" in result(window), 6)
    check("Codex answers", result(window).strip(), "Câu trả lời từ Codex giả")
    run = [one for one in log("codex") if one["args"][:1] == ["exec"]][-1]
    check("in an empty folder, reading only", (run["files"], "read-only" in run["args"]), ([], True))
    window.fields()[0].write("vex con mef"); keys("ctrl+alt+Return")
    check("a picture is made", bool(until(lambda: window.all(name="Lưu vào Downloads"), 8)), True)
    time.sleep(.5); shot(theme + "-ai-picture")
    window.find("Lưu vào Downloads").click(); time.sleep(.5)
    print("     ", [t for t in window.texts() if "Đã lưu" in t])
    check("and saved", any("Đã lưu vào" in t for t in window.texts()), True)
    window.fields()[0].write("maix maix"); time.sleep(.2); keys("ctrl+Return")
    until(lambda: os.path.exists(STATE + "/codex.pid"), 4); time.sleep(.3)
    pid = open(STATE + "/codex.pid").read()
    window.find("Dừng").click()
    check("stopping ends the program", bool(until(lambda: not os.path.exists("/proc/" + pid), 4)), True)
    keys("Escape")


def remove_key():
    settings(**{"AI.provider": "custom", "AI.custom.baseURL": "http://127.0.0.1:%s/v1" % PORT, "AI.custom.model": "thu-nghiem-1"})
    command("ai-settings")
    window = Ui.window("Cài đặt AI"); time.sleep(.6)
    window.find("Xoá key").click(); time.sleep(.6)
    dialog = [one for one in (Ui(Ui.app().get_child_at_index(i)) for i in range(Ui.app().get_child_count())) if one.node.get_role_name() in ("alert", "dialog")]
    for one in dialog:
        for button in one.all("push button", "Xoá"):
            button.click()
    time.sleep(.6)
    check("the key is taken out of the keyring", sh("secret-tool", "lookup", "provider", "custom"), "")


for part in (key_store, write_and_insert, selection_and_preset, stop_and_error, own_presets, codex, remove_key):
    guarded(part)
target.close()
finish()
