//
//  Tray.cpp
//  VOpenKey AI, Linux
//
#include "Panels.h"
#include "App.h"
#include "Shortcut.h"
#include "Suggestion.h"
#include "Typing.h"
#include "Ui.h"
#include "../../engine/CapsLockIcon.h"
#include <libayatana-appindicator/app-indicator.h>

namespace {

const char* const kInputTypes[] = {"Telex", "VNI", "Simple Telex"};
const char* const kCodeTables[] = {"Unicode dựng sẵn", "TCVN3 (ABC)", "VNI Windows", "Unicode tổ hợp", "Vietnamese locale CP 1258"};

AppIndicator* g_indicator = NULL;
std::string g_iconFolder;
bool g_filling = false;
bool g_capsLock = false;
std::vector<std::function<void()> > g_refresh;       //one for each item that shows a setting

GtkWidget* append(GtkWidget* menu, GtkWidget* item) {
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    return item;
}

GtkWidget* item(GtkWidget* menu, const char* text, App::Action action) {
    GtkWidget* item = append(menu, gtk_menu_item_new_with_label(text));
    Ui::on(item, "activate", [action]() { App::run(action); });
    return item;
}

void separator(GtkWidget* menu) {
    append(menu, gtk_separator_menu_item_new());
}

GtkWidget* toggle(GtkWidget* menu, const char* text, const int* variable, const std::function<void()>& change) {
    GtkWidget* item = append(menu, gtk_check_menu_item_new_with_label(text));
    g_refresh.push_back([item, variable]() { gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), *variable != 0); });
    Ui::on(item, "toggled", [change]() {
        if (!g_filling)
            change();
    });
    return item;
}

template <size_t count>
void choices(GtkWidget* menu, const char* title, const char* const (&names)[count], const int* variable, void (*choose)(int)) {
    GtkWidget* parent = append(menu, gtk_menu_item_new_with_label(title));
    GtkWidget* list = gtk_menu_new();
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(parent), list);
    GSList* group = NULL;
    for (size_t i = 0; i < count; i++) {
        GtkWidget* item = append(list, gtk_radio_menu_item_new_with_label(group, names[i]));
        group = gtk_radio_menu_item_get_group(GTK_RADIO_MENU_ITEM(item));
        int value = (int)i;
        g_refresh.push_back([item, variable, value]() {
            if (*variable == value)
                gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), TRUE);
        });
        Ui::on(item, "toggled", [item, value, choose]() {
            if (!g_filling && gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(item)))
                choose(value);
        });
    }
}

GtkWidget* buildMenu(GtkWidget*& language) {
    GtkWidget* menu = gtk_menu_new();
    language = toggle(menu, "Bật Tiếng Việt", &vLanguage, []() { Typing::switchLanguage(); });
    separator(menu);
    toggle(menu, "Bật kiểm tra chính tả", &vCheckSpelling, []() { App::setCheckSpelling(!vCheckSpelling); });
    toggle(menu, "Bật loại trừ ứng dụng thông minh", &vUseSmartSwitchKey, []() {
        APP_SET_DATA(vUseSmartSwitchKey, vUseSmartSwitchKey ? 0 : 1);
        App::changed();
    });
    toggle(menu, "Bật gõ tắt", &vUseMacro, []() {
        APP_SET_DATA(vUseMacro, vUseMacro ? 0 : 1);
        Suggestion::applySettings();
        App::changed();
    });
    separator(menu);
    item(menu, "Cấu hình gõ tắt...", App::OpenMacros);
    item(menu, "Công cụ chuyển mã...", App::OpenConvert);
    GtkWidget* quick = item(menu, "Chuyển mã nhanh", App::QuickConvert);
    g_refresh.push_back([quick]() {
        std::string text = "Chuyển mã nhanh";
        if (!Shortcut::isNone(convertToolHotKey))
            text += " - " + Shortcut::describe(convertToolHotKey);
        gtk_menu_item_set_label(GTK_MENU_ITEM(quick), text.c_str());
    });
    separator(menu);
    item(menu, "Mở snippet", App::OpenSnippets);
    item(menu, "Đổi chữ hoa thường cho đoạn đang chọn", App::ToggleCaseBar);
    item(menu, "Tra từ điển...", App::OpenDictionary);
    item(menu, "Mở trợ lý AI", App::OpenAI);
    item(menu, "Cài đặt AI...", App::OpenAISettings);
    item(menu, "Gợi ý, snippet và công cụ...", App::OpenFeatures);
    separator(menu);
    choices(menu, "Kiểu gõ", kInputTypes, &vInputType, App::setInputType);
    choices(menu, "Bảng mã", kCodeTables, &vCodeTable, App::setCodeTable);
    separator(menu);
    item(menu, "Bảng điều khiển...", App::OpenControlPanel);
    GtkWidget* donate = item(menu, "Ủng hộ VOpenKey AI", App::OpenDonation);
    item(menu, "Giới thiệu VOpenKey AI", App::OpenAbout);
    separator(menu);
    item(menu, "Thoát", App::Quit);
    gtk_widget_show_all(menu);
    g_refresh.push_back([donate]() { gtk_widget_set_visible(donate, !vDonationAcknowledged); });
    return menu;
}

//--- the icon -------------------------------------------------------------------------------------------------------------------

GdkPixbuf* builtIn(const std::string& name) {
    return gdk_pixbuf_new_from_resource(("/vn/io/lssoft/vopenkey/" + name + ".png").c_str(), NULL);
}

//The icons of the panel are read by another program, from files
void writeIcons() {
    g_iconFolder = std::string(g_get_user_runtime_dir()) + "/vopenkey-icons";
    g_mkdir_with_parents(g_iconFolder.c_str(), 0700);
    const char* const names[] = {"vopenkey-vi", "vopenkey-en", "vopenkey-vi-white", "vopenkey-en-white"};
    for (const char* name : names) {
        GdkPixbuf* picture = builtIn(name);
        if (!picture)
            continue;
        gdk_pixbuf_save(picture, (g_iconFolder + "/" + name + ".png").c_str(), "png", NULL, NULL);
        g_object_unref(picture);
    }
    //while Caps Lock is on: the flag, or the "E" on a red tile
    for (int language = 0; language < 2; language++) {
        GdkPixbuf* picture = builtIn("vopenkey-en");
        if (!picture)
            continue;
        int width = gdk_pixbuf_get_width(picture), height = gdk_pixbuf_get_height(picture), stride = gdk_pixbuf_get_rowstride(picture);
        guchar* bytes = gdk_pixbuf_get_pixels(picture);
        std::vector<uint32_t> source((size_t)(width * height)), result(source.size());
        for (int i = 0; i < width * height; i++)
            source[(size_t)i] = (uint32_t)bytes[i / width * stride + i % width * 4 + 3] << 24;
        if (language)
            vcaps::vietnamFlagIcon(width, height, result.data());
        else
            vcaps::redTileIcon(source.data(), width, height, result.data());
        for (int i = 0; i < width * height; i++) {
            uint32_t pixel = result[(size_t)i], alpha = pixel >> 24;
            guchar* to = bytes + i / width * stride + i % width * 4;
            for (int part = 0; part < 3; part++) //GdkPixbuf wants the colours before the alpha was applied
                to[part] = alpha ? (guchar)std::min<uint32_t>(255, ((pixel >> (16 - part * 8)) & 0xFF) * 255 / alpha) : 0;
            to[3] = (guchar)alpha;
        }
        gdk_pixbuf_save(picture, (g_iconFolder + (language ? "/vopenkey-vi-caps.png" : "/vopenkey-en-caps.png")).c_str(), "png", NULL, NULL);
        g_object_unref(picture);
    }
}

void refresh() {
    g_filling = true;
    for (const std::function<void()>& one : g_refresh)
        one();
    g_filling = false;
    std::string name = vLanguage ? "vopenkey-vi" : "vopenkey-en";
    std::string icon = g_iconFolder + "/" + name + (g_capsLock ? "-caps" : vUseWhiteIcon ? "-white" : "") + ".png";
    std::string text = std::string(VOK_APP_NAME) + (vLanguage ? " - Tiếng Việt" : " - Tiếng Anh") + (g_capsLock ? ", Caps Lock đang bật" : "");
    app_indicator_set_icon_full(g_indicator, icon.c_str(), text.c_str());
    app_indicator_set_title(g_indicator, text.c_str());
}

void capsLockChanged(GdkKeymap* keymap, gpointer) {
    bool on = gdk_keymap_get_caps_lock_state(keymap) != FALSE;
    if (on == g_capsLock)
        return;
    g_capsLock = on;
    refresh();
    if (vCapsLockToast)
        Ui::toast(on ? "Caps Lock đang bật" : "Caps Lock đã tắt", 1500);
}

} // namespace

namespace Tray {

void start() {
    writeIcons();
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    g_indicator = app_indicator_new("vopenkey", (g_iconFolder + "/vopenkey-vi.png").c_str(), APP_INDICATOR_CATEGORY_APPLICATION_STATUS);
    G_GNUC_END_IGNORE_DEPRECATIONS
    GtkWidget* language = NULL;
    app_indicator_set_menu(g_indicator, GTK_MENU(buildMenu(language)));
    app_indicator_set_secondary_activate_target(g_indicator, language); //a click with the middle button
    app_indicator_set_status(g_indicator, APP_INDICATOR_STATUS_ACTIVE);
    GdkKeymap* keymap = gdk_keymap_get_for_display(gdk_display_get_default());
    g_capsLock = gdk_keymap_get_caps_lock_state(keymap) != FALSE;
    g_signal_connect(keymap, "state-changed", G_CALLBACK(capsLockChanged), NULL);
    refresh();
    App::onChange(refresh);
}

} // namespace Tray
