//
//  Ui.cpp
//  VOpenKey AI, Linux
//
#include "Ui.h"
#include "App.h"
#include "Typing.h"
#include <gdk/gdkx.h>
#include <math.h>

namespace {

const char kStyle[] =
    ".vok-heading { font-weight: bold; }"
    ".vok-title { font-weight: bold; font-size: 130%; }"
    ".vok-hint { font-size: 90%; color: alpha(@theme_fg_color, 0.72); }"
    ".vok-error { color: mix(@error_color, @theme_fg_color, 0.25); }"
    ".vok-success { color: mix(@success_color, @theme_fg_color, 0.35); }"
    ".vok-warning { color: mix(@warning_color, @theme_fg_color, 0.45); }"
    ".vok-badge { font-size: 80%; padding: 1px 7px; border-radius: 9px; background-color: alpha(@theme_fg_color, 0.12); }"
    ".vok-key { font-size: 85%; color: alpha(@theme_fg_color, 0.72); }"
    ".vok-headword { font-weight: bold; font-size: 150%; }"
    ".vok-popup { background-color: @theme_bg_color; color: @theme_fg_color; border: 1px solid alpha(@theme_fg_color, 0.25); border-radius: 9px; padding: 6px; }"
    ".vok-popup.vok-square { border-radius: 0; }"
    ".vok-item { padding: 4px 10px; border-radius: 6px; border: none; box-shadow: none; background: none; min-height: 0; }"
    ".vok-item:hover, .vok-item.vok-chosen { background-color: @theme_selected_bg_color; color: @theme_selected_fg_color; }"
    ".vok-item.vok-chosen .vok-key, .vok-item:hover .vok-key, .vok-item.vok-chosen .vok-hint, .vok-item:hover .vok-hint,"
    "row:selected .vok-hint, row:selected .vok-key { color: @theme_selected_fg_color; }"
    ".vok-toast { font-weight: bold; padding: 10px 16px; }"
    ".vok-chip { padding: 3px 11px; border-radius: 14px; min-height: 0; }"
    "textview.vok-field, textview.vok-field text { background-color: @theme_base_color; }";

const int kScreenMargin = 6;
const int kDistanceFromText = 4;

GtkWidget* g_toast = NULL;
GtkWidget* g_toastLabel = NULL;
guint g_toastTimer = 0;
::Window g_front = 0;

void runAction(gpointer data) { //swapped: it is the first argument, whatever else the signal has
    (*(Ui::Action*)data)();
}

void addStyle(GtkWidget* widget, const char* name) {
    if (name && *name)
        gtk_style_context_add_class(gtk_widget_get_style_context(widget), (std::string("vok-") + name).c_str());
}

} // namespace

namespace Ui {

void start() {
    GtkCssProvider* provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, kStyle, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
    gtk_window_set_default_icon_name("vopenkey");
}

void on(GtkWidget* widget, const char* signal, const Action& action) {
    g_signal_connect_data(widget, signal, G_CALLBACK(runAction), new Action(action),
                          [](gpointer data, GClosure*) { delete (Action*)data; }, G_CONNECT_SWAPPED);
}

bool darkTheme() {
    GtkWidget* probe = gtk_window_new(GTK_WINDOW_POPUP);
    GdkRGBA color;
    gtk_style_context_get_color(gtk_widget_get_style_context(probe), GTK_STATE_FLAG_NORMAL, &color);
    gtk_widget_destroy(probe);
    return 0.299 * color.red + 0.587 * color.green + 0.114 * color.blue > 0.5;
}

GtkWidget* window(const std::string& title, int width, int height, bool resizable) {
    GtkWidget* window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), title.c_str());
    gtk_window_set_default_size(GTK_WINDOW(window), width, height);
    gtk_window_set_resizable(GTK_WINDOW(window), resizable);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    g_signal_connect(window, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete), NULL);
    g_signal_connect_after(window, "key-press-event", G_CALLBACK(+[](GtkWidget* window, GdkEventKey* event, gpointer) -> gboolean {
        if (event->keyval != GDK_KEY_Escape)
            return FALSE;
        gtk_window_close(GTK_WINDOW(window));
        return TRUE;
    }), NULL);
    return window;
}

//As high as the page is at this width (GTK itself takes the height at the smallest width, where every text has more lines), but not
//higher than the screen
static void fitHeight(GtkWidget* scroll, GtkWidget* page, int width) {
    GdkDisplay* display = gdk_display_get_default();
    GdkMonitor* monitor = gdk_display_get_primary_monitor(display);
    GdkRectangle area = {0, 0, 0, 0};
    gdk_monitor_get_workarea(monitor ? monitor : gdk_display_get_monitor(display, 0), &area);
    int height = 0;
    gtk_widget_get_preferred_height_for_width(page, width, NULL, &height);
    height = MIN(height, MAX(300, area.height - 48)); //the title bar
    if (height != gtk_scrolled_window_get_max_content_height(GTK_SCROLLED_WINDOW(scroll)))
        gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), height);
}

void fill(GtkWidget* window, GtkWidget* page) {
    GtkWidget* scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
    gtk_container_add(GTK_CONTAINER(scroll), page);
    gtk_container_add(GTK_CONTAINER(window), scroll);
    on(scroll, "show", [window, scroll, page]() { //everything in it is shown by now, the window is not
        int width = 0;
        gtk_window_get_default_size(GTK_WINDOW(window), &width, NULL);
        fitHeight(scroll, page, width);
    });
    on(page, "size-allocate", [scroll, page]() { //what it shows has changed
        later([scroll, page]() { fitHeight(scroll, page, gtk_widget_get_allocated_width(page)); });
    });
}

void present(GtkWidget* window) {
    gtk_widget_show_all(window);
    guint32 time = gtk_get_current_event_time();
    if (time == GDK_CURRENT_TIME && GDK_IS_X11_WINDOW(gtk_widget_get_window(window)))
        time = gdk_x11_get_server_time(gtk_widget_get_window(window)); //a shortcut is not an event of ours: without a time it opens behind
    gtk_window_present_with_time(GTK_WINDOW(window), time);
}

GtkWidget* column(int spacing, int margin) {
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, spacing);
    gtk_container_set_border_width(GTK_CONTAINER(box), (guint)margin);
    return box;
}

GtkWidget* row(int spacing) {
    return gtk_box_new(GTK_ORIENTATION_HORIZONTAL, spacing);
}

GtkWidget* add(GtkWidget* box, GtkWidget* child, bool expand) {
    gtk_box_pack_start(GTK_BOX(box), child, expand, TRUE, 0);
    return child;
}

GtkWidget* label(const std::string& text, const char* style, bool wrap) {
    GtkWidget* label = gtk_label_new(text.c_str());
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_line_wrap(GTK_LABEL(label), wrap);
    gtk_label_set_line_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD_CHAR);
    if (wrap)
        gtk_label_set_max_width_chars(GTK_LABEL(label), 60);
    addStyle(label, style);
    return label;
}

GtkWidget* heading(const std::string& text) {
    return label(text, "heading");
}

GtkWidget* button(const std::string& text, const Action& action, const char* style) {
    GtkWidget* button = gtk_button_new_with_label(text.c_str());
    if (style)
        gtk_style_context_add_class(gtk_widget_get_style_context(button), style);
    if (action) //later: a screen reader that pressed it waits for the answer, and the action may open a dialog
        on(button, "clicked", [action]() { later(action); });
    return button;
}

GtkWidget* check(const std::string& text, int* variable, const char* setting, const Action& changed) {
    GtkWidget* check = gtk_check_button_new_with_label(text.c_str());
    gtk_label_set_line_wrap(GTK_LABEL(gtk_bin_get_child(GTK_BIN(check))), TRUE);
    gtk_label_set_xalign(GTK_LABEL(gtk_bin_get_child(GTK_BIN(check))), 0);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check), *variable != 0);
    std::string name = setting;
    on(check, "toggled", [check, variable, name, changed]() {
        int value = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check));
        if (value == (*variable != 0))
            return;
        *variable = value;
        Settings::setInt(name, value);
        if (changed)
            changed();
        App::changed();
    });
    //the menu can change it while the window is open
    static std::vector<std::pair<GtkWidget*, int*> > all;
    all.push_back(std::make_pair(check, variable));
    if (all.size() == 1) {
        App::onChange([]() {
            for (const std::pair<GtkWidget*, int*>& one : all)
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(one.first), *one.second != 0);
        });
    }
    on(check, "destroy", [check]() {
        for (size_t i = 0; i < all.size(); i++) {
            if (all[i].first == check) {
                all.erase(all.begin() + (long)i);
                break;
            }
        }
    });
    return check;
}

GtkWidget* entry(const std::string& placeholder) {
    GtkWidget* entry = gtk_entry_new();
    if (!placeholder.empty()) {
        gtk_entry_set_placeholder_text(GTK_ENTRY(entry), placeholder.c_str());
        describe(entry, placeholder);
    }
    return entry;
}

void fillCombo(GtkWidget* combo, const std::vector<std::string>& items, int chosen) {
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combo));
    for (const std::string& item : items)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), item.c_str());
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), chosen);
}

GtkWidget* combo(const std::vector<std::string>& items, int chosen) {
    GtkWidget* combo = gtk_combo_box_text_new();
    //a long name is cut, it does not make the window wider
    GList* cells = gtk_cell_layout_get_cells(GTK_CELL_LAYOUT(combo));
    if (cells)
        g_object_set(cells->data, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    g_list_free(cells);
    fillCombo(combo, items, chosen);
    return combo;
}

GtkWidget* scrolled(GtkWidget* child, int minHeight) {
    GtkWidget* scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scrolled), GTK_SHADOW_IN);
    if (minHeight > 0)
        gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scrolled), minHeight);
    gtk_container_add(GTK_CONTAINER(scrolled), child);
    return scrolled;
}

GtkWidget* textView(bool editable) {
    GtkWidget* view = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view), editable);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), editable);
    gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(view), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 8);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 8);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 6);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 6);
    addStyle(view, "field");
    return view;
}

void describe(GtkWidget* widget, const std::string& name) {
    atk_object_set_name(gtk_widget_get_accessible(widget), name.c_str());
}

void linkLabel(GtkWidget* label, GtkWidget* field) {
    gtk_label_set_mnemonic_widget(GTK_LABEL(label), field);
    describe(field, gtk_label_get_text(GTK_LABEL(label)));
}

std::string textOf(GtkWidget* widget) {
    if (GTK_IS_ENTRY(widget))
        return gtk_entry_get_text(GTK_ENTRY(widget));
    GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget));
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(buffer, &start, &end);
    gchar* text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
    std::string result(text);
    g_free(text);
    return result;
}

void setText(GtkWidget* widget, const std::string& text) {
    if (GTK_IS_ENTRY(widget))
        gtk_entry_set_text(GTK_ENTRY(widget), text.c_str());
    else if (GTK_IS_LABEL(widget))
        gtk_label_set_text(GTK_LABEL(widget), text.c_str());
    else
        gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget)), text.c_str(), (gint)text.size());
}

void clear(GtkWidget* container) {
    GList* children = gtk_container_get_children(GTK_CONTAINER(container));
    for (GList* one = children; one; one = one->next)
        gtk_widget_destroy(GTK_WIDGET(one->data));
    g_list_free(children);
}

void setStyle(GtkWidget* widget, const char* style, bool on) {
    GtkStyleContext* context = gtk_widget_get_style_context(widget);
    std::string name = std::string("vok-") + style;
    if (on)
        gtk_style_context_add_class(context, name.c_str());
    else
        gtk_style_context_remove_class(context, name.c_str());
}

void setStatus(GtkWidget* label, const std::string& text, const char* style) {
    const char* const all[] = {"error", "success", "warning"};
    for (const char* one : all)
        setStyle(label, one, style && strcmp(style, one) == 0);
    gtk_label_set_text(GTK_LABEL(label), text.c_str());
}

static int runDialog(GtkWidget* parent, GtkMessageType type, const std::string& title, const std::string& text, const std::string& no,
                     const std::string& yes, bool destructive) {
    GtkWidget* dialog = gtk_message_dialog_new(parent ? GTK_WINDOW(parent) : NULL, GTK_DIALOG_MODAL, type, GTK_BUTTONS_NONE, "%s", title.c_str());
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", text.c_str());
    gtk_window_set_title(GTK_WINDOW(dialog), VOK_APP_NAME);
    gtk_window_set_icon_name(GTK_WINDOW(dialog), "vopenkey");
    if (!parent)
        gtk_window_set_position(GTK_WINDOW(dialog), GTK_WIN_POS_CENTER);
    if (!no.empty())
        gtk_dialog_add_button(GTK_DIALOG(dialog), no.c_str(), GTK_RESPONSE_CANCEL);
    GtkWidget* accept = gtk_dialog_add_button(GTK_DIALOG(dialog), yes.c_str(), GTK_RESPONSE_ACCEPT);
    if (destructive)
        gtk_style_context_add_class(gtk_widget_get_style_context(accept), "destructive-action");
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), destructive ? GTK_RESPONSE_CANCEL : GTK_RESPONSE_ACCEPT);
    int answer = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    return answer;
}

void message(GtkWidget* parent, const std::string& title, const std::string& text, bool isError) {
    runDialog(parent, isError ? GTK_MESSAGE_ERROR : GTK_MESSAGE_INFO, title, text, "", "Đóng", false);
}

bool confirm(GtkWidget* parent, const std::string& title, const std::string& text, const std::string& yes, bool destructive) {
    return runDialog(parent, destructive ? GTK_MESSAGE_WARNING : GTK_MESSAGE_QUESTION, title, text, "Huỷ", yes, destructive) == GTK_RESPONSE_ACCEPT;
}

std::string chooseFile(GtkWidget* parent, const std::string& title, bool save, const std::string& name, const std::string& patternName,
                       const std::string& pattern, bool folder) {
    GtkWidget* dialog = gtk_file_chooser_dialog_new(title.c_str(), parent ? GTK_WINDOW(parent) : NULL,
                                                    folder ? GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER : save ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN,
                                                    "Huỷ", GTK_RESPONSE_CANCEL, save ? "Lưu" : "Mở", GTK_RESPONSE_ACCEPT, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
    if (save) {
        gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dialog), TRUE);
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), name.c_str());
    }
    if (!pattern.empty()) {
        GtkFileFilter* filter = gtk_file_filter_new();
        gtk_file_filter_set_name(filter, patternName.c_str());
        gchar** parts = g_strsplit(pattern.c_str(), ";", -1);
        for (gchar** part = parts; *part; part++)
            gtk_file_filter_add_pattern(filter, *part);
        g_strfreev(parts);
        gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);
        GtkFileFilter* any = gtk_file_filter_new();
        gtk_file_filter_set_name(any, "Tất cả các file");
        gtk_file_filter_add_pattern(any, "*");
        gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), any);
    }
    std::string path;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        gchar* chosen = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        if (chosen)
            path = chosen;
        g_free(chosen);
    }
    gtk_widget_destroy(dialog);
    return path;
}

//--- windows that never take the keyboard ---------------------------------------------------------------------------------------

//without a compositor nothing is seen through a window: what is outside a round corner would be black
void shapeCorners(GtkWidget* popup) {
    setStyle(gtk_bin_get_child(GTK_BIN(popup)), "square", !gdk_screen_is_composited(gdk_screen_get_default()));
}

GtkWidget* popup(const std::string& title) {
    GtkWidget* popup = gtk_window_new(GTK_WINDOW_POPUP);
    gtk_window_set_title(GTK_WINDOW(popup), title.c_str());
    gtk_window_set_accept_focus(GTK_WINDOW(popup), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(popup), FALSE);
    gtk_window_set_type_hint(GTK_WINDOW(popup), GDK_WINDOW_TYPE_HINT_TOOLTIP);
    GdkVisual* visual = gdk_screen_get_rgba_visual(gdk_screen_get_default());
    if (visual)
        gtk_widget_set_visual(popup, visual); //round corners
    gtk_widget_set_app_paintable(popup, TRUE);
    return popup;
}

void showPopupBelow(GtkWidget* popup, int x, int y, int height) {
    shapeCorners(popup);
    gtk_widget_show_all(gtk_bin_get_child(GTK_BIN(popup)));
    GtkRequisition size;
    gtk_widget_get_preferred_size(popup, NULL, &size);
    gtk_window_resize(GTK_WINDOW(popup), size.width, size.height);
    GdkRectangle area;
    gdk_monitor_get_workarea(gdk_display_get_monitor_at_point(gdk_display_get_default(), x, y), &area);
    int top = y + height + kDistanceFromText;
    if (top + size.height > area.y + area.height - kScreenMargin)
        top = y - kDistanceFromText - size.height; //no room below the line: above it
    int left = MIN(x, area.x + area.width - kScreenMargin - size.width);
    gtk_window_move(GTK_WINDOW(popup), MAX(left, area.x + kScreenMargin), MAX(top, area.y + kScreenMargin));
    gtk_widget_show(popup);
}

void showPopupAtPointer(GtkWidget* popup) {
    int x = 0, y = 0;
    gdk_device_get_position(gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default())), NULL, &x, &y);
    showPopupBelow(popup, x, y, 20);
}

void toast(const std::string& text, int milliseconds) {
    if (!GDK_IS_X11_DISPLAY(gdk_display_get_default())) { //Wayland: a program cannot place a window, the desktop says it
        GNotification* notification = g_notification_new(text.c_str());
        g_application_send_notification(g_application_get_default(), "toast", notification);
        g_object_unref(notification);
        if (g_toastTimer)
            g_source_remove(g_toastTimer);
        g_toastTimer = g_timeout_add((guint)milliseconds, [](gpointer) -> gboolean {
            g_toastTimer = 0;
            g_application_withdraw_notification(g_application_get_default(), "toast");
            return G_SOURCE_REMOVE;
        }, NULL);
        return;
    }
    if (!g_toast) {
        g_toast = popup(VOK_APP_NAME);
        GtkWidget* frame = column(0);
        addStyle(frame, "popup");
        g_toastLabel = label("", "toast", false);
        add(frame, g_toastLabel);
        gtk_container_add(GTK_CONTAINER(g_toast), frame);
    }
    gtk_label_set_text(GTK_LABEL(g_toastLabel), text.c_str());
    shapeCorners(g_toast);
    gtk_widget_show_all(gtk_bin_get_child(GTK_BIN(g_toast)));
    GtkRequisition size;
    gtk_widget_get_preferred_size(g_toast, NULL, &size);
    GdkDisplay* display = gdk_display_get_default();
    int x = 0, y = 0;
    gdk_device_get_position(gdk_seat_get_pointer(gdk_display_get_default_seat(display)), NULL, &x, &y);
    GdkRectangle area;
    gdk_monitor_get_workarea(gdk_display_get_monitor_at_point(display, x, y), &area);
    gtk_window_resize(GTK_WINDOW(g_toast), size.width, size.height);
    gtk_window_move(GTK_WINDOW(g_toast), area.x + (area.width - size.width) / 2, area.y + area.height - size.height - 64);
    gtk_widget_show(g_toast);
    if (g_toastTimer)
        g_source_remove(g_toastTimer);
    g_toastTimer = g_timeout_add((guint)milliseconds, [](gpointer) -> gboolean {
        g_toastTimer = 0;
        gtk_widget_hide(g_toast);
        return G_SOURCE_REMOVE;
    }, NULL);
}

std::string clipboardText() {
    gchar* text = gtk_clipboard_wait_for_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD));
    std::string result(text ? text : "");
    g_free(text);
    return result;
}

void setClipboardText(const std::string& text) {
    GtkClipboard* clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_text(clipboard, text.c_str(), (gint)text.size());
    gtk_clipboard_store(clipboard);
}

std::string oneLine(const std::string& text, size_t maxCharacters) {
    std::string line;
    size_t count = 0;
    bool lastSpace = true;
    for (const char* at = text.c_str(); *at; at = g_utf8_next_char(at)) {
        bool space = g_ascii_isspace(*at);
        if (space && lastSpace)
            continue;
        if (count == maxCharacters)
            return line + "…";
        if (space)
            line += ' ';
        else
            line.append(at, (size_t)(g_utf8_next_char(at) - at));
        lastSpace = space;
        count++;
    }
    return line;
}

std::string escaped(const std::string& text) {
    gchar* escaped = g_markup_escape_text(text.c_str(), (gssize)text.size());
    std::string result(escaped);
    g_free(escaped);
    return result;
}

static gboolean runOnce(gpointer data) {
    (*(Action*)data)();
    return G_SOURCE_REMOVE;
}

void after(int milliseconds, const Action& action) {
    g_timeout_add_full(G_PRIORITY_DEFAULT, (guint)milliseconds, runOnce, new Action(action), [](gpointer data) { delete (Action*)data; });
}

void later(const Action& action) {
    g_idle_add_full(G_PRIORITY_DEFAULT, runOnce, new Action(action), [](gpointer data) { delete (Action*)data; });
}

} // namespace Ui

namespace Front {

void remember() {
    if (Typing::inOwnWindow())
        return; //one of ours is in front: the program noted before is still the one
    GdkDisplay* display = gdk_display_get_default();
    if (!GDK_IS_X11_DISPLAY(display))
        return;
    GdkWindow* active = gdk_screen_get_active_window(gdk_screen_get_default());
    g_front = active ? gdk_x11_window_get_xid(active) : 0;
    if (active)
        g_object_unref(active);
}

void insertText(const std::string& text) {
    GdkDisplay* display = gdk_display_get_default();
    if (g_front && GDK_IS_X11_DISPLAY(display)) {
        GdkWindow* window = gdk_x11_window_foreign_new_for_display(display, g_front);
        if (window) {
            gdk_x11_display_error_trap_push(display);
            gdk_window_focus(window, gdk_x11_get_server_time(gdk_get_default_root_window()));
            gdk_x11_display_error_trap_pop_ignored(display);
            g_object_unref(window);
        }
    }
    Typing::whenFieldReady(1200, [text](bool ready) {
        if (!text.empty() && ready && Typing::insertText(text))
            return;
        if (!text.empty()) //a picture is on the clipboard already
            Ui::setClipboardText(text);
        Ui::toast("Đã sao chép. Bấm Ctrl+V để dán.");
    });
}

} // namespace Front
