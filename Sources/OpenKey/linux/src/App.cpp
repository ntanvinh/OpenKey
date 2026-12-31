//
//  App.cpp
//  VOpenKey AI, Linux
//
#include "App.h"
#include "AIAssistant.h"
#include "CaseBar.h"
#include "Dictionary.h"
#include "Panels.h"
#include "Shortcut.h"
#include "Snippets.h"
#include "Suggestion.h"
#include "Typing.h"
#include "Ui.h"
#include "../../engine/ConvertTool.h"
#include "../../engine/Macro.h"
#include "../../engine/SmartSwitchKey.h"
#include "../../engine/SuggestAppearance.h"
#include <glib/gstdio.h>

//the typing engine (Engine.h says what each one is for)
int vLanguage = 1;
int vInputType = 0;
int vFreeMark = 0;
int vCodeTable = 0;
int vSwitchKeyStatus = 0x25A;            //Alt + Z
int vCheckSpelling = 1;
int vUseModernOrthography = 0;
int vQuickTelex = 0;
int vRestoreIfWrongSpelling = 1;
int vFixRecommendBrowser = 1;
int vUseMacro = 1;
int vUseMacroInEnglishMode = 0;
int vAutoCapsMacro = 0;
int vUseSmartSwitchKey = 1;
int vUpperCaseFirstChar = 0;
int vTempOffSpelling = 0;
int vAllowConsonantZFWJ = 0;
int vQuickStartConsonant = 0;
int vQuickEndConsonant = 0;
int vRememberCode = 1;
int vOtherLanguage = 1;
int vTempOffOpenKey = 0;

//the program
int vShowOnStartup = 1, vRunAtStartup = 1, vCheckNewVersion = 1, vUseWhiteIcon = 0, vAlwaysPreedit = 0;
int vSuggestEnabled = 0, vSuggestNextWord = 1, vSuggestLearn = 1, vSuggestCompounds = 1, vSuggestTabAccepts = 1, vMacroConfirm = 1;
int vSuggestExclusionsEnabled = 1;
int vSuggestTransparency = vsuggest::appearance::kDefaultTransparency, vSuggestHoverTransparency = vsuggest::appearance::kDefaultHoverTransparency;
int vSnippetsEnabled = 1, vCaseBarAuto = 1, vCapsLockToast = 1, vAIEnabled = 1, vAICopySelection = 1, vDonationAcknowledged = 0;
int vSnippetHotKey = 0x353, vCaseBarHotKey = 0x343, vRestoreHotKey = 0x352, vAIHotKey = 0x341, vDictionaryHotKey = 0x344;

namespace {

std::vector<std::function<void()> > g_listeners;
bool g_changePosted = false;

void act(App::Action action) {
    switch (action) {
        case App::OpenSnippets: Snippets::showPalette(); break;
        case App::ToggleCaseBar: CaseBar::toggle(); break;
        case App::RestoreWord: Typing::restoreWord(); break;
        case App::OpenAI: AIAssistant::toggle(); break;
        case App::OpenDictionary: CaseBar::withSelection([](const std::string& text) { Dictionary::show(text); }); break;
        case App::QuickConvert: Panels::quickConvert(); break;
        case App::OpenControlPanel: Panels::showControlPanel(); break;
        case App::OpenFeatures: Panels::showFeatures(); break;
        case App::OpenMacros: Panels::showMacros(); break;
        case App::OpenConvert: Panels::showConvert(); break;
        case App::OpenAISettings: AISettingsDialog::show(); break;
        case App::OpenDonation: Panels::showDonation(); break;
        case App::OpenAbout: Panels::showAbout(); break;
        case App::SwitchLanguage: Typing::switchLanguage(); break;
        case App::Quit:
            Typing::giveBack([]() { g_application_quit(g_application_get_default()); });
            break;
    }
}

} // namespace

namespace App {

void loadSettings() {
    Settings::load();
    APP_GET_DATA(vLanguage, 1);
    APP_GET_DATA(vInputType, 0);
    APP_GET_DATA(vCodeTable, 0);
    APP_GET_DATA(vSwitchKeyStatus, 0x25A);
    APP_GET_DATA(vCheckSpelling, 1);
    APP_GET_DATA(vUseModernOrthography, 0);
    APP_GET_DATA(vQuickTelex, 0);
    APP_GET_DATA(vRestoreIfWrongSpelling, 1);
    APP_GET_DATA(vFixRecommendBrowser, 1);
    APP_GET_DATA(vUseMacro, 1);
    APP_GET_DATA(vUseMacroInEnglishMode, 0);
    APP_GET_DATA(vAutoCapsMacro, 0);
    APP_GET_DATA(vUseSmartSwitchKey, 1);
    APP_GET_DATA(vUpperCaseFirstChar, 0);
    APP_GET_DATA(vTempOffSpelling, 0);
    APP_GET_DATA(vAllowConsonantZFWJ, 0);
    APP_GET_DATA(vQuickStartConsonant, 0);
    APP_GET_DATA(vQuickEndConsonant, 0);
    APP_GET_DATA(vRememberCode, 1);
    APP_GET_DATA(vOtherLanguage, 1);
    APP_GET_DATA(vTempOffOpenKey, 0);

    APP_GET_DATA(vShowOnStartup, 1);
    APP_GET_DATA(vRunAtStartup, 1);
    APP_GET_DATA(vCheckNewVersion, 1);
    APP_GET_DATA(vUseWhiteIcon, 0);
    APP_GET_DATA(vAlwaysPreedit, 0);
    APP_GET_DATA(vSuggestEnabled, 0);
    APP_GET_DATA(vSuggestNextWord, 1);
    APP_GET_DATA(vSuggestLearn, 1);
    APP_GET_DATA(vSuggestCompounds, 1);
    APP_GET_DATA(vSuggestTabAccepts, 1);
    APP_GET_DATA(vMacroConfirm, 1);
    APP_GET_DATA(vSuggestExclusionsEnabled, 1);
    APP_GET_DATA(vSuggestTransparency, vsuggest::appearance::kDefaultTransparency);
    APP_GET_DATA(vSuggestHoverTransparency, vsuggest::appearance::kDefaultHoverTransparency);
    APP_GET_DATA(vSnippetsEnabled, 1);
    APP_GET_DATA(vCaseBarAuto, 1);
    APP_GET_DATA(vCapsLockToast, 1);
    APP_GET_DATA(vAIEnabled, 1);
    APP_GET_DATA(vAICopySelection, 1);
    APP_GET_DATA(vDonationAcknowledged, 0);
    for (const Shortcut::Entry& entry : Shortcut::entries())
        *entry.shortcut = Settings::getInt(entry.setting, entry.fallback);

    APP_GET_DATA(convertToolDontAlertWhenCompleted, 0);
    APP_GET_DATA(convertToolToAllCaps, 0);
    APP_GET_DATA(convertToolToAllNonCaps, 0);
    APP_GET_DATA(convertToolToCapsFirstLetter, 0);
    APP_GET_DATA(convertToolToCapsEachWord, 0);
    APP_GET_DATA(convertToolRemoveMark, 0);
    APP_GET_DATA(convertToolFromCode, 0);
    APP_GET_DATA(convertToolToCode, 0);

    std::vector<unsigned char> data = Settings::getBytes("macroData");
    initMacroMap(data.data(), (int)data.size());
    data = Settings::getBytes("smartSwitchKey");
    initSmartSwitchKey(data.data(), (int)data.size());
}

//the same settings as the button of Windows puts back
void resetTypingSettings() {
    APP_SET_DATA(vLanguage, 1);
    APP_SET_DATA(vInputType, 0);
    APP_SET_DATA(vCodeTable, 0);
    APP_SET_DATA(vCheckSpelling, 1);
    APP_SET_DATA(vUseModernOrthography, 0);
    APP_SET_DATA(vQuickTelex, 0);
    APP_SET_DATA(vSwitchKeyStatus, 0x25A);
    APP_SET_DATA(vRestoreIfWrongSpelling, 1);
    APP_SET_DATA(vFixRecommendBrowser, 1);
    APP_SET_DATA(vUseMacro, 0);
    APP_SET_DATA(vUseMacroInEnglishMode, 0);
    APP_SET_DATA(vUseSmartSwitchKey, 1);
    APP_SET_DATA(vUpperCaseFirstChar, 0);
    APP_SET_DATA(vAllowConsonantZFWJ, 0);
    APP_SET_DATA(vTempOffSpelling, 0);
    APP_SET_DATA(vUseWhiteIcon, 0);
    APP_SET_DATA(vAlwaysPreedit, 0);
    APP_SET_DATA(vCapsLockToast, 1);
    APP_SET_DATA(vShowOnStartup, 1);
    APP_SET_DATA(vRunAtStartup, 1);
    setRunAtStartup(true);
    APP_SET_DATA(vCheckNewVersion, 1);
    APP_SET_DATA(vRememberCode, 1);
    APP_SET_DATA(vOtherLanguage, 1);
    APP_SET_DATA(vTempOffOpenKey, 0);
    vSetCheckSpelling();
    onTableCodeChange();
    Typing::languageChanged();
    Suggestion::applySettings();
    changed();
}

void run(Action action) {
    //not in the middle of a key: some of these open a window and wait for it
    Ui::later([action]() { act(action); });
}

bool runNamed(const std::string& name) {
    static const struct { const char* name; Action action; } names[] = {
        {"settings", OpenControlPanel}, {"snippets", OpenSnippets}, {"case", ToggleCaseBar}, {"ai", OpenAI}, {"ai-settings", OpenAISettings},
        {"dictionary", OpenDictionary}, {"convert", OpenConvert}, {"quick-convert", QuickConvert}, {"features", OpenFeatures},
        {"macro", OpenMacros}, {"donate", OpenDonation}, {"about", OpenAbout}, {"switch", SwitchLanguage}, {"quit", Quit},
    };
    for (const auto& one : names) {
        if (name == one.name) {
            run(one.action);
            return true;
        }
    }
    return false;
}

void setRunAtStartup(bool on) {
    std::string path = std::string(g_get_user_config_dir()) + "/autostart/" VOK_APP_ID ".desktop";
    if (!on) {
        g_unlink(path.c_str());
        return;
    }
    //TryExec: when the program was removed the desktop leaves this file alone
    Storage::writeFile(path, "[Desktop Entry]\nType=Application\nName=" VOK_APP_NAME "\nComment=Bộ gõ Tiếng Việt\nExec=vopenkey --startup\n"
                             "TryExec=vopenkey\nIcon=vopenkey\nTerminal=false\nX-GNOME-Autostart-enabled=true\n");
}

void openUri(const std::string& uri) {
    std::string address = uri;
    if (!uri.empty() && uri[0] == '/') {
        gchar* made = g_filename_to_uri(uri.c_str(), NULL, NULL);
        address = made ? made : "";
        g_free(made);
    }
    GError* error = NULL;
    if (!gtk_show_uri_on_window(NULL, address.c_str(), GDK_CURRENT_TIME, &error)) {
        Ui::message(NULL, "Không mở được", uri, true);
        g_clear_error(&error);
    }
}

std::string version() {
    return VOK_VERSION;
}

void changed() {
    if (g_changePosted)
        return;
    g_changePosted = true;
    Ui::later([]() {
        g_changePosted = false;
        for (size_t i = 0; i < g_listeners.size(); i++)
            g_listeners[i]();
    });
}

void onChange(const std::function<void()>& listener) {
    g_listeners.push_back(listener);
}

void saveMacros() {
    std::vector<Byte> data;
    getMacroSaveData(data);
    Settings::setBytes("macroData", data);
}

void macrosChanged() {
    saveMacros();
    Suggestion::applySettings();
}

void setInputType(int type) {
    APP_SET_DATA(vInputType, type);
    Typing::resetWord();
    changed();
}

void setCodeTable(int table) {
    if (table < 0 || table > 4)
        return;
    APP_SET_DATA(vCodeTable, table);
    onTableCodeChange();
    if (vRememberCode && !Typing::inOwnWindow() && !Typing::currentApp().empty()) {
        setAppInputMethodStatus(Typing::currentApp(), vLanguage | (vCodeTable << 1));
        std::vector<Byte> data;
        getSmartSwitchKeySaveData(data);
        Settings::setBytes("smartSwitchKey", data);
    }
    Typing::resetWord();
    Suggestion::applySettings();
    changed();
}

void setCheckSpelling(bool on) {
    APP_SET_DATA(vCheckSpelling, on ? 1 : 0);
    vSetCheckSpelling();
    changed();
}

} // namespace App
