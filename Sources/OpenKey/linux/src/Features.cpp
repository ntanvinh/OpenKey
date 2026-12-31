//
//  Features.cpp
//  VOpenKey AI, Linux
//
//  "Gợi ý, snippet và công cụ": the settings of the suggestions, the snippets, the tools and the shortcuts, and the file that carries the
//  settings to another computer.
//
#include "Panels.h"
#include "AIAssistant.h"
#include "AISettings.h"
#include "App.h"
#include "CaseBar.h"
#include "Dictionary.h"
#include "Shortcut.h"
#include "Snippets.h"
#include "Suggestion.h"
#include "Typing.h"
#include "Ui.h"
#include "../../engine/AppExclusions.h"
#include "../../engine/ConvertTool.h"
#include "../../engine/Macro.h"
#include "../../engine/MacroPresets.h"
#include "../../engine/MiniJson.h"
#include "../../engine/SmartSwitchKey.h"
#include <set>

namespace {

GtkWidget* g_window = NULL;
GtkWidget* g_status = NULL;
std::vector<GtkWidget*> g_barOptions;           //only matter while the bar is on

void setStatus(const std::string& text) {
    Ui::setStatus(g_status, text);
}

//--- the file of the settings ---------------------------------------------------------------------------------------------------
//The same names as the files of macOS and Windows

struct Number {
    const char* key;
    int* variable;
    const char* setting;
};

const Number kTyping[] = {
    {"InputMethod", &vLanguage, "vLanguage"}, {"InputType", &vInputType, "vInputType"}, {"CodeTable", &vCodeTable, "vCodeTable"},
    {"FreeMark", &vFreeMark, "vFreeMark"}, {"Spelling", &vCheckSpelling, "vCheckSpelling"},
    {"ModernOrthography", &vUseModernOrthography, "vUseModernOrthography"}, {"QuickTelex", &vQuickTelex, "vQuickTelex"},
    {"RestoreIfInvalidWord", &vRestoreIfWrongSpelling, "vRestoreIfWrongSpelling"}, {"FixRecommendBrowser", &vFixRecommendBrowser, "vFixRecommendBrowser"},
    {"UseMacro", &vUseMacro, "vUseMacro"}, {"UseMacroInEnglishMode", &vUseMacroInEnglishMode, "vUseMacroInEnglishMode"},
    {"UseSmartSwitchKey", &vUseSmartSwitchKey, "vUseSmartSwitchKey"}, {"UpperCaseFirstChar", &vUpperCaseFirstChar, "vUpperCaseFirstChar"},
    {"vTempOffSpelling", &vTempOffSpelling, "vTempOffSpelling"}, {"vAllowConsonantZFWJ", &vAllowConsonantZFWJ, "vAllowConsonantZFWJ"},
    {"vQuickStartConsonant", &vQuickStartConsonant, "vQuickStartConsonant"}, {"vQuickEndConsonant", &vQuickEndConsonant, "vQuickEndConsonant"},
    {"vRememberCode", &vRememberCode, "vRememberCode"}, {"vOtherLanguage", &vOtherLanguage, "vOtherLanguage"},
    {"vTempOffOpenKey", &vTempOffOpenKey, "vTempOffOpenKey"}, {"vAutoCapsMacro", &vAutoCapsMacro, "vAutoCapsMacro"},
};
const Number kSuggestions[] = {
    {"SuggestionEnabled", &vSuggestEnabled, "vSuggestEnabled"}, {"SuggestionNextWord", &vSuggestNextWord, "vSuggestNextWord"},
    {"SuggestionLearn", &vSuggestLearn, "vSuggestLearn"}, {"SuggestionCompounds", &vSuggestCompounds, "vSuggestCompounds"},
    {"SuggestionTab", &vSuggestTabAccepts, "vSuggestTabAccepts"}, {"MacroConfirm", &vMacroConfirm, "vMacroConfirm"},
    {"SnippetsEnabled", &vSnippetsEnabled, "vSnippetsEnabled"}, {"CaseBarAuto", &vCaseBarAuto, "vCaseBarAuto"},
};
const struct { const char* key; int* shortcut; } kShortcuts[] = {
    {"SwitchKeyStatus", &vSwitchKeyStatus}, {"ConvertToolHotKey", &convertToolHotKey}, {"SnippetHotKey", &vSnippetHotKey},
    {"RestoreHotKey", &vRestoreHotKey}, {"AIHotKey", &vAIHotKey}, {"CaseBarHotKey", &vCaseBarHotKey}, {"DictionaryHotKey", &vDictionaryHotKey},
};

template <size_t count>
vjson::Value numbersOf(const Number (&numbers)[count]) {
    vjson::Value values = vjson::Value::object();
    for (const Number& number : numbers)
        values.set(number.key, vjson::Value::number(*number.variable));
    return values;
}

template <size_t count>
void applyNumbers(const vjson::Value& values, const Number (&numbers)[count]) {
    for (const Number& number : numbers) {
        if (values[number.key].isNumber()) {
            *number.variable = (int)values[number.key].asNumber(*number.variable);
            Settings::setInt(number.setting, *number.variable);
        }
    }
}

const Shortcut::Entry* entryOf(const int* shortcut) {
    for (const Shortcut::Entry& entry : Shortcut::entries()) {
        if (entry.shortcut == shortcut)
            return &entry;
    }
    return NULL;
}

void exportConfig() {
    const std::string title = "Xuất cấu hình VOpenKey AI (không gồm API key)";
    std::string path = Ui::chooseFile(g_window, title, true, "vopenkey-settings.json", "Tệp cấu hình JSON (*.json)", "*.json");
    if (path.empty())
        return;
    vjson::Value root = vjson::Value::object();
    root.set("schemaVersion", vjson::Value::number(1));
    root.set("platform", vjson::Value::string("linux"));
    root.set("typing", numbersOf(kTyping));
    vjson::Value shortcuts = vjson::Value::object();
    shortcuts.set("platform", vjson::Value::string("linux"));
    for (const auto& one : kShortcuts)
        shortcuts.set(one.key, vjson::Value::number(*one.shortcut));
    root.set("shortcuts", shortcuts);
    vjson::Value suggestions = numbersOf(kSuggestions);
    suggestions.set("SuggestionTransparencyPercent", vjson::Value::number(vSuggestTransparency));
    suggestions.set("SuggestionHoverTransparencyPercent", vjson::Value::number(vSuggestHoverTransparency));
    suggestions.set("SuggestionAppExclusionsEnabled", vjson::Value::boolean(vSuggestExclusionsEnabled != 0));
    vjson::Value excluded = vjson::Value::array();
    for (const std::string& app : Suggestion::excludedApps())
        excluded.push(vjson::Value::string(app));
    suggestions.set("SuggestionExcludedApps", excluded);
    root.set("suggestions", suggestions);
    vjson::Value remembered = vjson::Value::array();
    std::vector<std::pair<std::string, int> > apps;
    getAllAppInputMethodStatus(apps);
    for (const std::pair<std::string, int>& app : apps) {
        vjson::Value item = vjson::Value::object();
        item.set("id", vjson::Value::string(app.first));
        item.set("value", vjson::Value::number(app.second));
        remembered.push(item);
    }
    root.set("rememberedApps", remembered);
    //never the API keys, which are in the keyring
    vjson::Value ai = vjson::Value::object();
    ai.set("enabled", vjson::Value::number(vAIEnabled));
    ai.set("copySelection", vjson::Value::number(vAICopySelection));
    ai.set("provider", vjson::Value::string(AISettings::providerId()));
    vjson::Value providers = vjson::Value::object();
    for (const vai::Provider& provider : vai::providers()) {
        vjson::Value one = vjson::Value::object();
        std::string url = AISettings::baseUrlFor(provider), model = AISettings::modelFor(provider), effort = AISettings::effortFor(provider);
        if (!url.empty()) one.set("baseURL", vjson::Value::string(url));
        if (!model.empty()) one.set("model", vjson::Value::string(model));
        if (!effort.empty()) one.set("effort", vjson::Value::string(effort));
        providers.set(provider.id, one);
    }
    ai.set("providers", providers);
    root.set("ai", ai);
    if (!Storage::writeFile(path, vjson::write(root, true))) {
        Ui::message(g_window, "Xuất cấu hình", "Không ghi được tệp cấu hình. Vui lòng kiểm tra quyền ghi ở thư mục đã chọn.", true);
        return;
    }
    setStatus("Đã xuất cấu hình (không gồm API key).");
}

//The numbers of the shortcuts mean other keys on another system. What had to be left out is added to `warnings`.
void importShortcuts(const vjson::Value& shortcuts, std::string& warnings) {
    std::set<int> seen;
    for (const auto& one : kShortcuts) {
        if (!shortcuts.has(one.key))
            continue;
        const Shortcut::Entry* entry = entryOf(one.shortcut);
        int value = (int)shortcuts[one.key].asNumber(0);
        if (!shortcuts[one.key].isNumber() || value == 0) {
            warnings += std::string("• Bỏ qua phím tắt \"") + entry->title + "\" vì giá trị không hợp lệ.\n";
            continue;
        }
        if (!Shortcut::isNone(value) && !seen.insert(value & 0xFFF).second) {
            warnings += std::string("• Bỏ qua phím tắt \"") + entry->title + "\" vì bị trùng với phím tắt khác.\n";
            continue;
        }
        Shortcut::save(*entry, value);
    }
}

void importConfig() {
    std::string path = Ui::chooseFile(g_window, "Nhập cấu hình VOpenKey AI", false, "", "Tệp cấu hình JSON (*.json)", "*.json");
    if (path.empty())
        return;
    vjson::Value root;
    if (!vjson::parse(Storage::readFile(path), root) || !root.isObject()) {
        Ui::message(g_window, "Nhập cấu hình", "Tệp cấu hình bị hỏng hoặc không đúng định dạng JSON. Cấu hình hiện tại không thay đổi.", true);
        return;
    }
    if (!root["schemaVersion"].isNumber() || (int)root["schemaVersion"].asNumber(0) != 1) {
        Ui::message(g_window, "Nhập cấu hình", "Phiên bản tệp cấu hình không được hỗ trợ (cần schemaVersion = 1). Cấu hình hiện tại không thay đổi.", true);
        return;
    }
    //the names of the programs belong to a system too
    bool sameSystem = root["platform"].asString() == "linux", sameShortcuts = root["shortcuts"]["platform"].asString() == "linux";
    std::string summary;
    if (root["typing"].isObject()) summary += "• Tùy chọn bộ gõ và chính tả\n";
    if (root["shortcuts"].isObject()) summary += sameShortcuts ? "• Phím tắt\n" : "• Phím tắt (từ hệ điều hành khác, sẽ giữ nguyên phím tắt hiện tại)\n";
    if (root["suggestions"].isObject()) summary += "• Thanh gợi ý, độ trong suốt và danh sách tự tắt\n";
    if (root["rememberedApps"].isArray() && sameSystem) summary += "• Danh sách ứng dụng đã ghi nhớ\n";
    if (root["ai"].isObject()) summary += "• Tùy chọn AI (không gồm API key)\n";
    if (summary.empty()) {
        Ui::message(g_window, "Nhập cấu hình", "Tệp cấu hình không chứa mục cài đặt nào hợp lệ.", true);
        return;
    }
    if (!Ui::confirm(g_window, "Áp dụng các nhóm cấu hình sau từ tệp sao lưu?", summary +
                     "\nAPI key trên máy, danh sách gõ tắt và snippet sẽ được giữ nguyên.", "Áp dụng", true))
        return;
    std::string warnings;
    applyNumbers(root["typing"], kTyping);
    if (root["shortcuts"].isObject()) {
        if (sameShortcuts)
            importShortcuts(root["shortcuts"], warnings);
        else
            warnings += "• Phím tắt từ hệ điều hành khác đã được bỏ qua để giữ nguyên phím tắt hiện tại.\n";
    }
    const vjson::Value& suggestions = root["suggestions"];
    applyNumbers(suggestions, kSuggestions);
    if (suggestions["SuggestionTransparencyPercent"].isNumber())
        Suggestion::setTransparency((int)suggestions["SuggestionTransparencyPercent"].asNumber(0));
    if (suggestions["SuggestionHoverTransparencyPercent"].isNumber())
        Suggestion::setHoverTransparency((int)suggestions["SuggestionHoverTransparencyPercent"].asNumber(85));
    if (suggestions["SuggestionAppExclusionsEnabled"].isBool())
        APP_SET_DATA(vSuggestExclusionsEnabled, suggestions["SuggestionAppExclusionsEnabled"].asBool(true) ? 1 : 0);
    if (sameSystem) {
        if (suggestions["SuggestionExcludedApps"].isArray()) {
            std::vector<std::string> apps;
            for (const vjson::Value& app : suggestions["SuggestionExcludedApps"].items()) {
                if (app.isString() && !app.asString().empty())
                    apps.push_back(app.asString());
            }
            Suggestion::setExcludedApps(apps);
        }
        if (root["rememberedApps"].isArray()) {
            for (const vjson::Value& app : root["rememberedApps"].items()) {
                if (app.isObject() && !app["id"].asString().empty() && app["value"].isNumber())
                    setAppInputMethodStatus(app["id"].asString(), (int)app["value"].asNumber(0));
            }
            std::vector<Byte> data;
            getSmartSwitchKeySaveData(data);
            Settings::setBytes("smartSwitchKey", data);
        }
    }
    const vjson::Value& ai = root["ai"];
    if (ai["enabled"].isNumber())
        APP_SET_DATA(vAIEnabled, (int)ai["enabled"].asNumber(1));
    if (ai["copySelection"].isNumber())
        APP_SET_DATA(vAICopySelection, (int)ai["copySelection"].asNumber(1));
    AISettings::setProviderId(ai["provider"].asString());
    for (const vai::Provider& provider : vai::providers()) {
        const vjson::Value& one = ai["providers"][provider.id];
        if (one["baseURL"].isString()) AISettings::setBaseUrl(provider, one["baseURL"].asString());
        if (one["model"].isString()) AISettings::setModel(provider, one["model"].asString());
        if (one["effort"].isString()) AISettings::setEffort(provider, one["effort"].asString());
    }
    vSetCheckSpelling();
    onTableCodeChange();
    Typing::languageChanged();
    Shortcut::grabGlobally();
    Suggestion::applySettings();
    App::changed();
    setStatus("Đã khôi phục cấu hình từ tệp sao lưu.");
    if (!warnings.empty())
        Ui::message(g_window, "Đã khôi phục cấu hình", "Lưu ý:\n" + warnings);
}

//--- the window -----------------------------------------------------------------------------------------------------------------

//Adds the common abbreviations the user does not have yet; the ones the user has are never replaced
void addMacroPresets() {
    size_t added = 0;
    for (const vmacro::Preset& preset : vmacro::parsePresets(Storage::resourceText("vi-macros.txt"))) {
        if (!hasMacro(preset.text) && addMacro(preset.text, preset.content))
            added++;
    }
    if (added > 0) {
        App::macrosChanged();
        setStatus("Đã thêm " + std::to_string(added) + " gõ tắt. Xem và sửa ở \"Cấu hình gõ tắt...\" trong menu của biểu tượng khay.");
    } else {
        setStatus("Bạn đã có đủ các gõ tắt phổ biến rồi.");
    }
}

GtkWidget* option(GtkWidget* box, const char* text, const char* tip, int* variable, const char* setting, bool child, const Ui::Action& changed) {
    GtkWidget* check = Ui::add(box, Ui::check(text, variable, setting, changed));
    if (tip)
        gtk_widget_set_tooltip_text(check, tip);
    if (child) {
        gtk_widget_set_margin_start(check, 22);
        g_barOptions.push_back(check);
    }
    return check;
}

void shortcutRow(GtkWidget* box, const char* text, const int* shortcut) {
    GtkWidget* line = Ui::add(box, Ui::row(12));
    Ui::add(line, Ui::label(text), true);
    Ui::add(line, Shortcut::field(*entryOf(shortcut), setStatus));
}

void build() {
    g_window = Ui::window("Gợi ý, snippet và công cụ - VOpenKey AI", 640, -1, false);
    GtkWidget* all = Ui::column(6, 16);
    Ui::fill(g_window, all);
    Ui::Action applySuggestions = []() {
        Suggestion::applySettings();
        for (GtkWidget* one : g_barOptions)
            gtk_widget_set_sensitive(one, vSuggestEnabled != 0);
    };
    Ui::add(all, Ui::heading("Gợi ý từ khi gõ"));
    option(all, "Hiện thanh gợi ý từ khi gõ", "Gợi ý từ đang gõ dở và từ tiếp theo; Tab chọn gợi ý đầu, Alt+1 đến Alt+5 chọn gợi ý khác.", &vSuggestEnabled, "vSuggestEnabled", false, applySuggestions);
    option(all, "Đoán từ tiếp theo sau dấu cách", NULL, &vSuggestNextWord, "vSuggestNextWord", true, applySuggestions);
    option(all, "Học các từ bạn hay gõ (lưu trên máy này)", NULL, &vSuggestLearn, "vSuggestLearn", true, applySuggestions);
    option(all, "Gợi ý cả từ ghép (gõ \"thietke\" ra \"thiết kế\")", NULL, &vSuggestCompounds, "vSuggestCompounds", true, applySuggestions);
    option(all, "Phím Tab chọn gợi ý đầu tiên", "Tắt đi thì Tab là phím Tab bình thường; vẫn có thể chọn bằng Alt+1 đến Alt+5. Esc tắt thanh gợi ý.", &vSuggestTabAccepts, "vSuggestTabAccepts", true, applySuggestions);
    option(all, "Gõ tắt: chờ bạn chọn trên thanh gợi ý rồi mới thay", "Gõ \"vn\" ở cuối \"example.com.vn\" sẽ không bị đổi thành chữ gõ tắt. Chỉ áp dụng với bảng mã Unicode.", &vMacroConfirm, "vMacroConfirm", false, applySuggestions);
    GtkWidget* line = Ui::add(all, Ui::row(8));
    Ui::add(line, Ui::button("Mở thư mục từ điển", Suggestion::openDictionaryFolder));
    Ui::add(line, Ui::button("Tải lại từ điển", []() {
        Suggestion::reloadDictionaries();
        setStatus("Đã tải lại từ điển.");
    }));
    Ui::add(line, Ui::button("Xoá từ đã học", []() {
        if (!Ui::confirm(g_window, "Xoá từ đã học", "Xoá mọi từ mà thanh gợi ý đã học từ bạn? Không thể hoàn tác việc này.", "Xoá", true))
            return;
        Suggestion::forgetLearnedWords();
        setStatus("Đã xoá các từ đã học.");
    }));
    line = Ui::add(all, Ui::row(8));
    Ui::add(line, Ui::button("Thêm gõ tắt phổ biến (ko, dc, vs...)", addMacroPresets));
    Ui::add(line, Ui::button("Trong suốt và chương trình tự tắt...", []() { Panels::showSuggestionOptions(g_window); }));

    Ui::add(all, Ui::heading("Snippet"));
    option(all, "Bật snippet", "Mở bảng snippet bằng phím tắt, chọn rồi dán vào chỗ đang gõ.", &vSnippetsEnabled, "vSnippetsEnabled", false, Shortcut::grabGlobally);
    shortcutRow(all, "Phím tắt mở snippet", &vSnippetHotKey);
    gtk_widget_set_halign(Ui::add(all, Ui::button("Quản lý snippet...", Snippets::showEditor)), GTK_ALIGN_START);

    Ui::add(all, Ui::heading("Công cụ khi gõ và trợ lý AI"));
    option(all, "Tự hiện danh sách đổi chữ hoa thường khi bôi đen chữ", "Đọc vùng chọn mà không đụng vào clipboard. Tắt đi thì vẫn mở được bằng phím tắt.", &vCaseBarAuto, "vCaseBarAuto", false, []() {
        if (!vCaseBarAuto)
            CaseBar::hide(); //switched off: a list that is up goes away
    });
    shortcutRow(all, "Phím tắt đổi chữ hoa thường cho đoạn đang chọn", &vCaseBarHotKey);
    shortcutRow(all, "Phím tắt khôi phục từ đang gõ", &vRestoreHotKey);
    shortcutRow(all, "Phím tắt tra từ điển", &vDictionaryHotKey);
    shortcutRow(all, "Phím tắt mở trợ lý AI (Cài đặt AI)", &vAIHotKey);
    line = Ui::add(all, Ui::row(8));
    Ui::add(line, Ui::button("Cài đặt AI...", AISettingsDialog::show));
    Ui::add(line, Ui::button("Quản lý bộ từ điển...", []() { Dictionary::showManager(); }));
    Ui::add(line, Ui::button("Ủng hộ VOpenKey AI...", Panels::showDonation));
    line = Ui::add(all, Ui::row(8));
    Ui::add(line, Ui::button("Xuất cấu hình...", exportConfig));
    Ui::add(line, Ui::button("Nhập cấu hình...", importConfig));
    gtk_box_pack_end(GTK_BOX(line), Ui::button("Đóng", []() { gtk_window_close(GTK_WINDOW(g_window)); }), FALSE, FALSE, 0);
    g_status = Ui::add(all, Ui::label("", "hint"));
    applySuggestions();
}

//--- the bar: how transparent, and where it stays away --------------------------------------------------------------------------

GtkWidget* g_options = NULL;
GtkWidget *g_list, *g_name, *g_remove, *g_hint;

void fillExcluded(const std::string& select = std::string()) {
    Ui::clear(g_list);
    for (const std::string& name : Suggestion::excludedApps()) {
        GtkWidget* label = Ui::label(name, NULL, false);
        g_object_set(label, "margin", 5, NULL);
        gtk_container_add(GTK_CONTAINER(g_list), label);
        gtk_widget_show(label);
        if (name == select)
            gtk_list_box_select_row(GTK_LIST_BOX(g_list), GTK_LIST_BOX_ROW(gtk_widget_get_parent(label)));
    }
    gtk_widget_show_all(g_list);
    gtk_widget_set_sensitive(g_remove, gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list)) != NULL);
}

void addExcluded(const std::string& text) {
    std::string name = vsuggest::appexclusions::normalizeName(text);
    if (name.empty()) {
        Ui::setStatus(g_hint, "Đây không phải tên chương trình. Hãy gõ tên file, ví dụ gnome-terminal.", "error");
        return;
    }
    std::vector<std::string> names = Suggestion::excludedApps();
    if (std::find(names.begin(), names.end(), name) != names.end()) {
        Ui::setStatus(g_hint, name + " đã có trong danh sách.");
        return;
    }
    names.push_back(name);
    Suggestion::setExcludedApps(names);
    fillExcluded(name);
    Ui::setText(g_name, "");
    Ui::setStatus(g_hint, "Đã thêm " + name + ". Gợi ý sẽ tắt khi bạn chuyển sang chương trình đó.");
}

GtkWidget* slider(GtkWidget* grid, int line, const char* text, int value, void (*set)(int)) {
    GtkWidget* label = Ui::label(text);
    GtkWidget* scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 90, 5);
    gtk_range_set_value(GTK_RANGE(scale), value);
    gtk_scale_set_value_pos(GTK_SCALE(scale), GTK_POS_RIGHT);
    g_signal_connect(scale, "format-value", G_CALLBACK(+[](GtkScale*, gdouble value, gpointer) { return g_strdup_printf("%d%%", (int)value); }), NULL);
    gtk_widget_set_hexpand(scale, TRUE);
    Ui::linkLabel(label, scale);
    Ui::on(scale, "value-changed", [scale, set]() {
        set((int)gtk_range_get_value(GTK_RANGE(scale)));
        Suggestion::preview();
    });
    gtk_grid_attach(GTK_GRID(grid), label, 0, line, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), scale, 1, line, 1, 1);
    return scale;
}

void buildOptions() {
    g_options = Ui::window("Thanh gợi ý: độ trong suốt và chương trình tự tắt - VOpenKey AI", 560, 560);
    GtkWidget* all = Ui::column(8, 16);
    gtk_container_add(GTK_CONTAINER(g_options), all);
    Ui::add(all, Ui::heading("Độ trong suốt của thanh gợi ý"));
    GtkWidget* grid = Ui::add(all, gtk_grid_new());
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    slider(grid, 0, "Mặc định", vSuggestTransparency, Suggestion::setTransparency);
    slider(grid, 1, "Khi con trỏ nằm trên thanh", vSuggestHoverTransparency, Suggestion::setHoverTransparency);
    Ui::add(all, Ui::heading("Tự tắt gợi ý trong một số chương trình"));
    Ui::add(all, Ui::check("Tự tắt gợi ý khi chuyển sang các chương trình trong danh sách", &vSuggestExclusionsEnabled, "vSuggestExclusionsEnabled", Suggestion::applySettings));
    g_list = gtk_list_box_new();
    Ui::describe(g_list, "Các chương trình tự tắt gợi ý");
    Ui::on(g_list, "row-selected", []() { gtk_widget_set_sensitive(g_remove, gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list)) != NULL); });
    Ui::add(all, Ui::scrolled(g_list, 150), true);
    GtkWidget* line = Ui::add(all, Ui::row(8));
    g_name = Ui::add(line, Ui::entry("Tên chương trình, ví dụ gnome-terminal"), true);
    Ui::on(g_name, "activate", []() { addExcluded(Ui::textOf(g_name)); });
    Ui::add(line, Ui::button("Thêm", []() { addExcluded(Ui::textOf(g_name)); }));
    Ui::add(line, Ui::button("Chọn chương trình...", []() {
        std::string path = Ui::chooseFile(g_options, "Chọn chương trình cần tắt gợi ý", false);
        if (!path.empty())
            addExcluded(path.substr(path.find_last_of('/') + 1));
    }));
    line = Ui::add(all, Ui::row(8));
    g_remove = Ui::add(line, Ui::button("Bỏ khỏi danh sách", []() {
        GtkListBoxRow* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list));
        if (!row)
            return;
        std::vector<std::string> names = Suggestion::excludedApps();
        size_t index = (size_t)gtk_list_box_row_get_index(row);
        std::string name = names[index];
        names.erase(names.begin() + (long)index);
        Suggestion::setExcludedApps(names);
        fillExcluded();
        Ui::setStatus(g_hint, "Đã bỏ " + name + " khỏi danh sách.");
    }));
    Ui::add(line, Ui::button("Khôi phục mặc định", []() {
        if (!Ui::confirm(g_options, "Khôi phục mặc định", "Đưa danh sách về như lúc mới cài? Các chương trình bạn đã thêm sẽ bị bỏ khỏi danh sách.", "Khôi phục", true))
            return;
        Suggestion::setExcludedApps(Suggestion::defaultExcludedApps());
        fillExcluded();
        Ui::setStatus(g_hint, "Đã khôi phục danh sách mặc định.");
    }));
    g_hint = Ui::add(all, Ui::label("", "hint"));
    GtkWidget* bottom = Ui::add(all, Ui::row(8));
    gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Đóng", []() { gtk_window_close(GTK_WINDOW(g_options)); }), FALSE, FALSE, 0);
}

} // namespace

namespace Panels {

void showFeatures() {
    if (!g_window)
        build();
    setStatus("");
    Ui::present(g_window);
}

void showSuggestionOptions(GtkWidget* parent) {
    if (!g_options)
        buildOptions();
    gtk_window_set_transient_for(GTK_WINDOW(g_options), GTK_WINDOW(parent));
    fillExcluded();
    Ui::setStatus(g_hint, "Tên là file của chương trình, ví dụ gnome-terminal. Mặc định có các cửa sổ dòng lệnh phổ biến, nơi phím Tab dành cho chương trình. "
                          "Tắt công tắc thì danh sách vẫn được giữ.");
    Ui::present(g_options);
}

} // namespace Panels
