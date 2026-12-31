"""The MCP server, spoken to as an AI program does"""
from e2e import *


class Server:
    def __init__(self):
        self.process = subprocess.Popen(["vopenkey", "--mcp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.number = 0

    def raw(self, line):
        self.process.stdin.write(line + "\n")
        self.process.stdin.flush()
        return json.loads(self.process.stdout.readline())

    def ask(self, method, **params):
        self.number += 1
        reply = self.raw(json.dumps({"jsonrpc": "2.0", "id": self.number, "method": method, "params": params}))
        assert reply["id"] == self.number and reply["jsonrpc"] == "2.0"
        return reply

    def tool(self, name, **arguments):
        result = self.ask("tools/call", name=name, arguments=arguments)["result"]
        text = result["content"][0]["text"]
        return "error: " + text if result.get("isError") else json.loads(text)


settings()
server = Server()


def protocol():
    answer = server.ask("initialize", protocolVersion="2024-11-05", capabilities={}, clientInfo={"name": "test", "version": "1"})["result"]
    check("the version that was asked for", (answer["protocolVersion"], answer["serverInfo"]["name"]), ("2024-11-05", "vopenkey-ai"))
    check("another version gets ours", server.ask("initialize", protocolVersion="2099-01-01")["result"]["protocolVersion"], "2025-03-26")
    server.process.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
    check("a notification has no answer", server.ask("ping")["result"], {})
    tools = server.ask("tools/list")["result"]["tools"]
    check("the tools", [one["name"] for one in tools], ["get_app_status", "launch_app", "quit_app", "get_preferences", "list_windows", "set_preference"])
    check("each has a schema", all(one["inputSchema"]["type"] == "object" for one in tools), True)
    check("no such method", server.ask("resources/list")["error"]["code"], -32601)
    check("no such tool", server.ask("tools/call", name="eval_js")["error"]["code"], -32602)
    check("no JSON", server.raw("{")["error"]["code"], -32700)


def preferences():
    status = server.tool("get_app_status")
    check("it runs", (status["running"], [str(status["pid"])], status["inputMethod"]), (True, programs(), "in use"))
    before = server.tool("get_preferences")
    check("the preferences", before, {"Language": True, "InputType": 0, "CodeTable": 0, "ModernOrthography": False, "QuickTelex": False, "SpellingCheck": True,
                                       "GrayIcon": False, "SmartSwitch": False})
    check("VNI", server.tool("set_preference", key="InputType", value=1)["InputType"], 1)
    check("it is saved", setting("vInputType"), "1")
    target = Target()
    check("and used at once", target.types("tie61ng "), "tiếng ")
    check("English", server.tool("set_preference", key="Language", value=False)["Language"], False)
    check("typed as it is", target.types("tie61ng "), "tie61ng ")
    server.tool("set_preference", key="Language", value=True)
    target.close()
    for key, value in (("InputType", 3), ("InputType", True), ("InputType", 0.5), ("InputType", "1"), ("CodeTable", -1), ("QuickTelex", 2)):
        check("%s = %r is refused" % (key, value), server.tool("set_preference", key=key, value=value).startswith("error: " + key), True)
    check("other settings are out of reach", server.tool("set_preference", key="macroData", value=1), "error: This preference cannot be changed: macroData\n")
    check("nothing changed", server.tool("get_preferences"), dict(before, InputType=1))


def programs():
    """without the server, which is the same program"""
    return [one for one in running() if one != str(server.process.pid)]


def windows_and_end():
    check("no window", server.tool("list_windows"), [])
    server.tool("launch_app")
    until(lambda: windows("Bộ gõ Tiếng Việt"))
    check("launch_app opens the control panel", [one for one in server.tool("list_windows") if "Bộ gõ Tiếng Việt" in one] != [], True)
    check("quit", (server.tool("quit_app"), programs()), ({"running": False}, []))
    check("it is not started by a question", (server.tool("get_app_status")["running"], programs()), (False, []))
    check("nothing to read then", server.tool("get_preferences").startswith("error: VOpenKey AI is not running"), True)
    check("launch", server.tool("launch_app"), {"running": True})
    server.process.stdin.close()
    server.process.wait(5)
    time.sleep(1)
    check("it stays when the server ends", len(running()), 1)


for part in (protocol, preferences, windows_and_end):
    guarded(part)
finish()
