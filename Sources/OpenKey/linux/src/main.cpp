//
//  main.cpp
//  VOpenKey AI, Linux
//
//  One program per session: the input method of IBus, the icon of the panel and the windows. IBus starts it (--ibus), the desktop starts it
//  after the user has logged in (--startup), and the user does; the first one stays, the others hand over what they were asked for and end.
//
#include "AIKeyStore.h"
#include "App.h"
#include "CaseBar.h"
#include "Dictionary.h"
#include "LocalAI.h"
#include "Mcp.h"
#include "Panels.h"
#include "Shortcut.h"
#include "Snippets.h"
#include "Suggestion.h"
#include "Typing.h"
#include "Ui.h"
#include <glib-unix.h>
#include <locale.h>
#include <stdio.h>

namespace {

void startup(GApplication* application, gpointer) {
    App::loadSettings();
    Ui::start();
    Snippets::store();
    Suggestion::start();
    DictionaryService::start();
    Typing::start();
    CaseBar::start();
    Shortcut::grabGlobally();
    Tray::start();
    Updater::start();
    AIKeyStore::refresh();
    if (vRunAtStartup)
        App::setRunAtStartup(true);
    g_application_hold(application);
}

int commandLine(GApplication*, GApplicationCommandLine* line, gpointer) {
    int count = 0;
    gchar** arguments = g_application_command_line_get_arguments(line, &count);
    static bool shown = false;
    bool first = !shown;
    shown = true;
    std::string wanted = count > 1 ? arguments[1] : "", key = count > 2 ? arguments[2] : "", value = count > 3 ? arguments[3] : "";
    g_strfreev(arguments);
    if (wanted == "--ibus")
        return 0;
    if (wanted.empty() || wanted == "--startup") {
        if (wanted.empty() ? !first || vShowOnStartup || Typing::status() != Typing::Status::Ready : vShowOnStartup)
            App::run(App::OpenControlPanel);
        return 0;
    }
    if (wanted == "--state" || wanted == "--set") { //asked by the MCP server (Mcp.h)
        std::string problem = wanted == "--set" ? Mcp::setPreference(key, value) : std::string();
        if (problem.empty())
            g_application_command_line_print(line, "%s\n", Mcp::state().c_str());
        else
            g_application_command_line_printerr(line, "%s\n", problem.c_str());
        return problem.empty() ? 0 : 2;
    }
    if (wanted.compare(0, 2, "--") == 0 && App::runNamed(wanted.substr(2)))
        return 0;
    g_application_command_line_printerr(line, "vopenkey: không có lệnh \"%s\"\n", wanted.c_str());
    return 2;
}

void shutdown(GApplication*, gpointer) {
    Snippets::flush();
    Suggestion::stop();
    DictionaryService::stop();
    Typing::stop();
    LocalAI::stop();
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        printf(VOK_APP_NAME " %s\n", App::version().c_str());
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--mcp") == 0)
        return Mcp::serve();
    //these two ask the program that runs, and do not become it
    bool asks = argc > 1 && (strcmp(argv[1], "--state") == 0 || strcmp(argv[1], "--set") == 0);
    setlocale(LC_ALL, ""); //what is printed is UTF-8
    //the text fields of our own windows are served by the input method in this same process: it must not wait for itself
    g_setenv("GTK_IM_MODULE", "ibus", TRUE);
    g_setenv("IBUS_ENABLE_SYNC_MODE", "0", TRUE);
    g_set_prgname("vopenkey");
    g_set_application_name(VOK_APP_NAME);
    if (!asks && !gtk_init_check(&argc, &argv)) {
        fprintf(stderr, "vopenkey: không mở được màn hình\n");
        return 1;
    }
    setlocale(LC_NUMERIC, "C"); //JSON has a point in its numbers, also where people write a comma
    GApplication* application = g_application_new(VOK_APP_ID, (GApplicationFlags)(G_APPLICATION_HANDLES_COMMAND_LINE | (asks ? G_APPLICATION_IS_LAUNCHER : 0)));
    g_signal_connect(application, "startup", G_CALLBACK(startup), NULL);
    g_signal_connect(application, "command-line", G_CALLBACK(commandLine), NULL);
    g_signal_connect(application, "shutdown", G_CALLBACK(shutdown), NULL);
    GSourceFunc end = [](gpointer application) -> gboolean {
        g_application_quit(G_APPLICATION(application));
        return G_SOURCE_CONTINUE;
    };
    g_unix_signal_add(SIGTERM, end, application);
    g_unix_signal_add(SIGINT, end, application);
    int status = g_application_run(application, argc, argv);
    g_object_unref(application);
    return status;
}
