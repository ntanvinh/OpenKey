//
//  Mcp.cpp
//  VOpenKey AI, Linux
//
#include "Mcp.h"
#include "App.h"
#include "Typing.h"
#include "../../engine/MiniJson.h"
#include <gtk/gtk.h>
#include <gtk/gtkx.h>
#undef Status //a macro of X11
#include <iostream>
#include <math.h>
#include <unistd.h>

using std::string;
using vjson::Value;

namespace {

//The names an AI program sees are those of macOS. `last`: 1 is a switch
const struct { const char* name; int* variable; const char* setting; int last; } kPreferences[] = {
    {"Language", &vLanguage, "vLanguage", 1},
    {"InputType", &vInputType, "vInputType", 2},
    {"CodeTable", &vCodeTable, "vCodeTable", 4},
    {"ModernOrthography", &vUseModernOrthography, "vUseModernOrthography", 1},
    {"QuickTelex", &vQuickTelex, "vQuickTelex", 1},
    {"SpellingCheck", &vCheckSpelling, "vCheckSpelling", 1},
    {"GrayIcon", &vUseWhiteIcon, "vUseWhiteIcon", 1},
    {"SmartSwitch", &vUseSmartSwitchKey, "vUseSmartSwitchKey", 1},
};

// --- the server -------------------------------------------------------------------------------------------------------------

struct Answer { bool ok; string text; };

//this program; its real name, so that it is not called "exe" in the list of processes
string self() {
    gchar* link = g_file_read_link("/proc/self/exe", NULL);
    string path = link ? link : "vopenkey";
    g_free(link);
    return path.substr(0, path.find(" (deleted)")); //it was updated meanwhile
}

//what the VOpenKey AI that runs answers to one of its hidden commands; not ok when none runs
Answer ask(const std::vector<string>& command) {
    string program = self();
    std::vector<gchar*> arguments = {(gchar*)program.c_str()};
    for (const string& one : command)
        arguments.push_back((gchar*)one.c_str());
    arguments.push_back(NULL);
    gchar *text = NULL, *problem = NULL;
    int status = -1;
    bool ran = g_spawn_sync(NULL, arguments.data(), NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, &text, &problem, &status, NULL);
    Answer answer = {ran && status == 0, ran ? (status == 0 ? text : problem) : ""};
    g_free(text);
    g_free(problem);
    return answer;
}

bool running(Value& state) {
    Answer answer = ask({"--state"});
    return answer.ok && vjson::parse(answer.text, state) && state.isObject();
}

bool waitFor(bool wanted) {
    Value state;
    for (int i = 0; i < 40; i++) {
        if (running(state) == wanted)
            return true;
        g_usleep(250000);
    }
    return false;
}

string launch() {
    Value state;
    if (running(state)) {
        ask({"--settings"});
        return string();
    }
    string program = self();
    gchar* arguments[] = {(gchar*)program.c_str(), NULL};
    GError* error = NULL;
    //its own session: it stays when the AI program ends
    if (!g_spawn_async(NULL, arguments, NULL, (GSpawnFlags)(G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL), [](gpointer) { setsid(); }, NULL, NULL, &error)) {
        string problem = error->message;
        g_error_free(error);
        return problem;
    }
    return waitFor(true) ? string() : string(VOK_APP_NAME) + " did not start. It needs a desktop session.";
}

const char* const kNotRunning = VOK_APP_NAME " is not running. Call launch_app first.";

//A tool: the text it gives back; `failed` when it is what went wrong
string call(const string& tool, const Value& arguments, bool& failed) {
    Value state, result = Value::object();
    bool runs = running(state);
    failed = false;
    if (tool == "get_app_status") {
        result.set("app", Value::string(VOK_APP_NAME));
        result.set("version", Value::string(runs ? state["version"].asString() : App::version()));
        result.set("running", Value::boolean(runs));
        if (runs) {
            result.set("pid", state["pid"]);
            result.set("inputMethod", state["inputMethod"]);
        }
    } else if (tool == "launch_app" || tool == "quit_app") {
        string problem;
        if (tool == "launch_app") {
            problem = launch();
        } else if (runs) {
            ask({"--quit"});
            problem = waitFor(false) ? "" : VOK_APP_NAME " did not end.";
        }
        failed = !problem.empty();
        if (failed)
            return problem;
        result.set("running", Value::boolean(tool == "launch_app"));
    } else if (tool == "get_preferences" || tool == "list_windows") {
        failed = !runs;
        if (failed)
            return kNotRunning;
        result = state[tool == "list_windows" ? "windows" : "preferences"];
    } else if (tool == "set_preference") {
        failed = !runs;
        if (failed)
            return kNotRunning;
        Answer answer = ask({"--set", arguments["key"].asString(), vjson::write(arguments["value"], false)});
        failed = !answer.ok || !vjson::parse(answer.text, state);
        if (failed)
            return answer.text;
        result = state["preferences"];
    }
    return vjson::write(result, true);
}

Value tools() {
    string names;
    for (const auto& preference : kPreferences)
        names += (names.empty() ? "" : ", ") + string(preference.name) + (preference.last == 1 ? "" : " (0-" + std::to_string(preference.last) + ")");
    const struct { const char* name; string description; bool readOnly; } all[] = {
        {"get_app_status", "Check whether " VOK_APP_NAME " is running, its version and whether it is the input method in use.", true},
        {"launch_app", "Launch " VOK_APP_NAME ", or open its control panel when it runs.", false},
        {"quit_app", "Cleanly quit " VOK_APP_NAME ". The input method used before it comes back.", false},
        {"get_preferences", "Read the typing preferences of " VOK_APP_NAME ".", true},
        {"list_windows", "List the visible windows of " VOK_APP_NAME ".", true},
        {"set_preference", "Change a safe preference of " VOK_APP_NAME ". Allowed keys: " + names + ". Those without a range are true or false. Language: true is Vietnamese. "
                           "InputType: 0 Telex, 1 VNI, 2 Simple Telex. CodeTable: 0 Unicode, 1 TCVN3, 2 VNI Windows, 3 compound Unicode, 4 CP 1258.", false},
    };
    Value list = Value::array();
    for (const auto& one : all) {
        Value tool = Value::object(), schema = Value::object(), properties = Value::object(), hints = Value::object();
        schema.set("type", Value::string("object"));
        if (!strcmp(one.name, "set_preference")) {
            Value key = Value::object(), value = Value::object(), values = Value::array(), required = Value::array(), types = Value::array();
            for (const auto& preference : kPreferences)
                values.push(Value::string(preference.name));
            key.set("type", Value::string("string"));
            key.set("enum", values);
            types.push(Value::string("boolean"));
            types.push(Value::string("integer"));
            value.set("type", types);
            properties.set("key", key);
            properties.set("value", value);
            required.push(Value::string("key"));
            required.push(Value::string("value"));
            schema.set("properties", properties);
            schema.set("required", required);
        } else {
            schema.set("properties", properties);
        }
        hints.set("readOnlyHint", Value::boolean(one.readOnly));
        tool.set("name", Value::string(one.name));
        tool.set("description", Value::string(one.description));
        tool.set("inputSchema", schema);
        tool.set("annotations", hints);
        list.push(tool);
    }
    return list;
}

Value failure(int code, const string& message) {
    Value error = Value::object();
    error.set("code", Value::number(code));
    error.set("message", Value::string(message));
    return error;
}

//One message. False: it was a notification, nothing is answered
bool answer(const Value& message, Value& reply) {
    const string& method = message["method"].asString();
    if (!message.has("id") && message.isObject() && !method.empty())
        return false;
    reply.set("jsonrpc", Value::string("2.0"));
    reply.set("id", message["id"]);
    Value result = Value::object();
    if (!message.isObject() || method.empty()) {
        reply.set("error", failure(-32600, "Invalid request"));
        return true;
    }
    if (method == "initialize") {
        const string& asked = message["params"]["protocolVersion"].asString();
        Value server = Value::object(), able = Value::object();
        server.set("name", Value::string("vopenkey-ai"));
        server.set("version", Value::string(App::version()));
        able.set("tools", Value::object());
        result.set("protocolVersion", Value::string(asked == "2024-11-05" ? asked : "2025-03-26"));
        result.set("capabilities", able);
        result.set("serverInfo", server);
    } else if (method == "tools/list") {
        result.set("tools", tools());
    } else if (method == "tools/call") {
        const string& name = message["params"]["name"].asString();
        bool known = false, failed = false;
        Value all = tools(), content = Value::array(), text = Value::object();
        for (const Value& tool : all.items())
            known = known || tool["name"].asString() == name;
        if (!known) {
            reply.set("error", failure(-32602, "Unknown tool: " + name));
            return true;
        }
        text.set("type", Value::string("text"));
        text.set("text", Value::string(call(name, message["params"]["arguments"], failed)));
        content.push(text);
        result.set("content", content);
        if (failed)
            result.set("isError", Value::boolean(true));
    } else if (method != "ping") {
        reply.set("error", failure(-32601, "Method not found: " + method));
        return true;
    }
    reply.set("result", result);
    return true;
}

} // namespace

namespace Mcp {

int serve() {
    string line;
    while (std::getline(std::cin, line)) {
        if (line.find_first_not_of(" \t\r") == string::npos)
            continue;
        Value message, reply = Value::object();
        if (!vjson::parse(line, message)) {
            reply.set("jsonrpc", Value::string("2.0"));
            reply.set("id", Value());
            reply.set("error", failure(-32700, "Parse error"));
        } else if (!answer(message, reply)) {
            continue;
        }
        std::cout << vjson::write(reply, false) << std::endl;
    }
    return 0;
}

string state() {
    Value state = Value::object(), preferences = Value::object(), windows = Value::array();
    state.set("version", Value::string(App::version()));
    state.set("pid", Value::number(getpid()));
    Typing::Status status = Typing::status();
    state.set("inputMethod", Value::string(status == Typing::Status::Ready ? "in use" : status == Typing::Status::NotChosen ? "not chosen" : "IBus is not running"));
    for (const auto& preference : kPreferences)
        preferences.set(preference.name, preference.last == 1 ? Value::boolean(*preference.variable != 0) : Value::number(*preference.variable));
    state.set("preferences", preferences);
    GList* all = gtk_window_list_toplevels();
    for (GList* one = all; one; one = one->next) {
        const gchar* title = gtk_window_get_title(GTK_WINDOW(one->data));
        if (gtk_widget_get_visible(GTK_WIDGET(one->data)) && !GTK_IS_PLUG(one->data) && title && *title)
            windows.push(Value::string(title));
    }
    g_list_free(all);
    state.set("windows", windows);
    return vjson::write(state, false);
}

string setPreference(const string& name, const string& json) {
    for (const auto& preference : kPreferences) {
        if (name != preference.name)
            continue;
        Value value;
        vjson::parse("[" + json + "]", value); //a value alone is no document
        value = value.items().size() == 1 ? Value(value.items()[0]) : Value();
        double number = value.isBool() ? value.asBool() : value.asNumber(-1);
        if (number < 0 || number > preference.last || number != floor(number) || (value.isBool() && preference.last > 1))
            return preference.last == 1 ? name + " is true or false." : name + " is a whole number from 0 to " + std::to_string(preference.last) + ".";
        int wanted = (int)number;
        if (wanted == *preference.variable)
            return string();
        if (preference.variable == &vLanguage) {
            Typing::switchLanguage();
        } else if (preference.variable == &vInputType) {
            App::setInputType(wanted);
        } else if (preference.variable == &vCodeTable) {
            App::setCodeTable(wanted);
        } else if (preference.variable == &vCheckSpelling) {
            App::setCheckSpelling(wanted != 0);
        } else {
            *preference.variable = wanted;
            Settings::setInt(preference.setting, wanted);
            App::changed();
        }
        return string();
    }
    return "This preference cannot be changed: " + name;
}

} // namespace Mcp
