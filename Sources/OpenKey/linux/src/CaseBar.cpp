//
//  CaseBar.cpp
//  VOpenKey AI, Linux
//
#include "CaseBar.h"
#include "App.h"
#include "CaseUnicode.h"
#include "Dictionary.h"
#include "Shortcut.h"
#include "Suggestion.h"
#include "Typing.h"
#include "Ui.h"
#include <gdk/gdkx.h>

namespace {

const size_t kMaxLength = 100000;     //a longer text is not a thing to change the case of from a list
const size_t kPreviewLength = 2000;   //the choice of rows looks at the start of the text only
const size_t kPreviewChars = 44;
const int kWaitMs = 250;              //the program changes its selection while the mouse is dragged: wait until it stopped
const int kLifetimeMs = 20000;        //a list nobody used goes away by itself
const int kEmptyHideMs = 2500;

enum class RowKind { Copy, Translate, Style };

struct CaseRow {
    RowKind kind;
    std::string name;
    std::u16string preview;
    vcase::Style style;
    GtkWidget* widget;
};

GtkWidget* g_window = NULL;
GtkWidget* g_list = NULL;
std::u16string g_text;                //the whole selection
std::vector<CaseRow> g_rows;
int g_chosen = -1;
bool g_explicit = false;              //the user asked (shortcut): the list takes the arrows, Enter and Esc too
bool g_message = false;
bool g_inPanel = false;               //Wayland: the panel of IBus shows the list, a program cannot place a window there
guint g_lookTimer = 0, g_hideTimer = 0, g_watchTimer = 0;
bool g_typedSince = false;             //letters were typed after the selection was made: it is gone in the program, X11 still has it
bool g_ourSelection = false;          //the selection changes because of what was just written

void stopTimer(guint& timer) {
    if (timer)
        g_source_remove(timer);
    timer = 0;
}

void create() {
    if (g_window)
        return;
    g_window = Ui::popup("VOpenKey AI - Đổi chữ hoa thường");
    gtk_widget_set_name(g_window, "vopenkey-case");
    g_list = Ui::column(2);
    Ui::setStyle(g_list, "popup", true);
    gtk_container_add(GTK_CONTAINER(g_window), g_list);
}

bool onWayland() {
    return !GDK_IS_X11_DISPLAY(gdk_display_get_default());
}

//Wayland: after every change of the list or of the lit row
void showRowsInPanel() {
    std::vector<std::string> rows;
    for (const CaseRow& row : g_rows)
        rows.push_back(row.kind == RowKind::Style ? row.name + ": " + Ui::oneLine(vcase::toUtf8(row.preview), kPreviewChars) : row.name);
    g_inPanel = true;
    Typing::showListInPanel(rows, g_chosen);
}

void place() {
    if (onWayland()) {
        showRowsInPanel();
        return;
    }
    int x, y, height;
    if (g_explicit && Typing::caretLine(x, y, height))
        Ui::showPopupBelow(g_window, x, y, height);
    else
        Ui::showPopupAtPointer(g_window);
}

void light(int row) {
    g_chosen = row;
    for (size_t i = 0; i < g_rows.size(); i++)
        Ui::setStyle(g_rows[i].widget, "chosen", (int)i == row);
    if (g_inPanel)
        showRowsInPanel();
}

//The first of the letter cases
int firstStyle() {
    for (size_t i = 0; i < g_rows.size(); i++) {
        if (g_rows[i].kind == RowKind::Style)
            return (int)i;
    }
    return 0;
}

void hideAfter(int milliseconds) {
    stopTimer(g_hideTimer);
    g_hideTimer = g_timeout_add((guint)milliseconds, [](gpointer) -> gboolean {
        g_hideTimer = 0;
        CaseBar::hide();
        return G_SOURCE_REMOVE;
    }, NULL);
}

void showMessage(const std::string& text) {
    if (onWayland()) {
        g_explicit = false;
        Ui::toast(text, kEmptyHideMs);
        return;
    }
    create();
    Ui::clear(g_list);
    g_rows.clear();
    g_message = true;
    GtkWidget* label = Ui::add(g_list, Ui::label(text));
    gtk_widget_set_margin_start(label, 8);
    gtk_widget_set_margin_end(label, 8);
    place();
    hideAfter(kEmptyHideMs);
}

void choose(size_t index) {
    if (g_message || index >= g_rows.size())
        return;
    RowKind kind = g_rows[index].kind;
    vcase::Style style = g_rows[index].style;
    std::u16string text = g_text;
    CaseBar::hide();
    if (kind == RowKind::Copy) {
        Ui::setClipboardText(vcase::toUtf8(text));
        return;
    }
    if (kind == RowKind::Translate) {
        Dictionary::show(vcase::toUtf8(text));
        return;
    }
    //the selection is still selected in the program: writing replaces it
    g_ourSelection = true;
    Ui::after(600, []() { g_ourSelection = false; });
    std::string changed = vcase::toUtf8(vcase::apply(CaseUnicode::unicode(), style, text));
    if (!Typing::insertText(changed)) {
        Ui::setClipboardText(changed);
        Ui::toast("Đã sao chép. Bấm Ctrl+V để dán.");
    }
}

void addRow(RowKind kind, const std::string& name, const char* icon, const std::u16string& preview, vcase::Style style) {
    size_t index = g_rows.size();
    GtkWidget* item = gtk_button_new();
    gtk_widget_set_can_focus(item, FALSE);
    Ui::setStyle(item, "item", true);
    GtkWidget* line = Ui::row(10);
    GtkWidget* image = icon ? gtk_image_new_from_icon_name(icon, GTK_ICON_SIZE_MENU) : gtk_image_new();
    gtk_widget_set_size_request(image, 18, -1); //every name starts at the same place, as in a menu with pictures
    Ui::add(line, image);
    GtkWidget* texts = Ui::add(line, Ui::column(0), true);
    Ui::add(texts, Ui::label(name, "heading", false));
    GtkWidget* detail = Ui::add(texts, Ui::label(Ui::oneLine(vcase::toUtf8(preview), kPreviewChars), "hint", false));
    gtk_label_set_ellipsize(GTK_LABEL(detail), PANGO_ELLIPSIZE_END);
    gtk_widget_set_size_request(texts, 290, -1);
    Ui::add(line, Ui::label("Alt+" + std::to_string((index + 1) % 10), "key", false));
    gtk_container_add(GTK_CONTAINER(item), line);
    Ui::describe(item, name + ": " + Ui::oneLine(vcase::toUtf8(preview), kPreviewChars));
    Ui::on(item, "clicked", [index]() { Ui::later([index]() { choose(index); }); });
    Ui::add(g_list, item);
    g_rows.push_back(CaseRow{kind, name, preview, style, item});
}

bool buildOffers(bool announce) {
    if (g_text.size() > kMaxLength) {
        if (announce)
            showMessage("Đoạn chữ dài quá để đổi từ danh sách này (tối đa 100.000 ký tự).");
        return false;
    }
    //the rows depend on what the styles do to the start of the text: a style that changes nothing there is not offered
    std::u16string start = g_text.substr(0, kPreviewLength);
    if (start.size() == kPreviewLength && start.back() >= 0xD800 && start.back() <= 0xDBFF)
        start.pop_back();
    std::vector<vcase::Offer> offers = vcase::offersForText(CaseUnicode::unicode(), start);
    if (offers.size() > 8)
        offers.resize(8);
    if (offers.empty()) {
        if (announce)
            showMessage("Đoạn chữ này không có gì để đổi hoa thường.");
        return false;
    }
    create();
    Ui::clear(g_list);
    g_rows.clear();
    g_message = false;
    std::u16string head = g_text.substr(0, kPreviewChars * 4);
    if (head.back() >= 0xD800 && head.back() <= 0xDBFF)
        head.pop_back();
    if (!onWayland()) //there the clipboard is only for the program that has the keyboard
        addRow(RowKind::Copy, "Sao chép", "edit-copy-symbolic", head, offers[0].style);
    addRow(RowKind::Translate, "Tra từ điển", "accessories-dictionary-symbolic", head, offers[0].style);
    Ui::add(g_list, gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    for (const vcase::Offer& offer : offers)
        addRow(RowKind::Style, offer.name, NULL, vcase::apply(CaseUnicode::unicode(), offer.style, head), offer.style);
    return true;
}

//X11: the list belongs to a selection of the mouse, a click anywhere else puts it away
void watchClicks() {
    stopTimer(g_watchTimer);
    if (g_inPanel)
        return; //fieldReset
    g_watchTimer = g_timeout_add(80, [](gpointer) -> gboolean {
        if (!CaseBar::isVisible()) {
            g_watchTimer = 0;
            return G_SOURCE_REMOVE;
        }
        GdkWindow* root = gdk_get_default_root_window();
        GdkModifierType state = (GdkModifierType)0;
        int x = 0, y = 0, left = 0, top = 0, width = 0, height = 0;
        gdk_window_get_device_position(root, gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default())), &x, &y, &state);
        gtk_window_get_position(GTK_WINDOW(g_window), &left, &top);
        gtk_window_get_size(GTK_WINDOW(g_window), &width, &height);
        bool inside = x >= left && x < left + width && y >= top && y < top + height;
        if ((state & (GDK_BUTTON1_MASK | GDK_BUTTON2_MASK | GDK_BUTTON3_MASK)) && !inside) {
            g_watchTimer = 0;
            CaseBar::hide();
            return G_SOURCE_REMOVE;
        }
        return G_SOURCE_CONTINUE;
    }, NULL);
}

bool mouseIsDown() {
    GdkModifierType state = (GdkModifierType)0;
    gdk_window_get_device_position(gdk_get_default_root_window(), gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default())),
                                   NULL, NULL, &state);
    return (state & GDK_BUTTON1_MASK) != 0;
}

gboolean look(gpointer) {
    if (mouseIsDown())
        return G_SOURCE_CONTINUE; //still dragging
    g_lookTimer = 0;
    if (!vCaseBarAuto || Typing::inOwnWindow() || Typing::fieldIsSecret() || Suggestion::isExcluded(Typing::currentApp()) || g_explicit)
        return G_SOURCE_REMOVE;
    CaseBar::withSelection([](const std::string& text) {
        std::u16string selected = vcase::toUtf16(text);
        if (selected.empty() || !vCaseBarAuto) {
            CaseBar::hide();
            return;
        }
        g_text = selected;
        g_explicit = false;
        if (!buildOffers(false)) {
            CaseBar::hide();
            return;
        }
        light(-1); //nothing is lit: no key but Alt+digits is for the list
        Suggestion::reset();
        place();
        hideAfter(kLifetimeMs);
        watchClicks();
    });
    return G_SOURCE_REMOVE;
}

void selectionChanged(GtkClipboard*, GdkEventOwnerChange* event, gpointer) {
    g_typedSince = false;
    if (!vCaseBarAuto || g_ourSelection || g_explicit)
        return;
    stopTimer(g_lookTimer);
    if (event->reason != GDK_OWNER_CHANGE_NEW_OWNER) {
        CaseBar::hide();
        return;
    }
    g_lookTimer = g_timeout_add(kWaitMs, look, NULL);
}

} // namespace

namespace CaseBar {

void start() {
    if (GDK_IS_X11_DISPLAY(gdk_display_get_default()))
        g_signal_connect(gtk_clipboard_get(GDK_SELECTION_PRIMARY), "owner-change", G_CALLBACK(selectionChanged), NULL);
}

void withSelection(const std::function<void(const std::string&)>& done) {
    std::string told = Typing::selectedText();
    if (!told.empty() || g_typedSince || !GDK_IS_X11_DISPLAY(gdk_display_get_default())) {
        done(told);
        return;
    }
    gtk_clipboard_request_text(gtk_clipboard_get(GDK_SELECTION_PRIMARY), [](GtkClipboard*, const gchar* text, gpointer data) {
        std::function<void(const std::string&)>* done = (std::function<void(const std::string&)>*)data;
        (*done)(text ? text : "");
        delete done;
    }, new std::function<void(const std::string&)>(done));
}

bool isVisible() {
    return g_inPanel || (g_window && gtk_widget_get_visible(g_window));
}

void hide() {
    stopTimer(g_lookTimer);
    stopTimer(g_hideTimer);
    g_explicit = false;
    g_message = false;
    if (g_inPanel) {
        g_inPanel = false;
        Typing::hideInPanel();
    }
    if (!g_window)
        return;
    gtk_widget_hide(g_window);
    g_text.clear();
}

void fieldLeft() {
    //a shortcut that is grabbed takes the keyboard away for a moment only
    Ui::after(200, []() {
        if (g_explicit && !Typing::hasField())
            hide();
    });
}

void fieldReset() {
    if (g_inPanel)
        hide();
}

bool clicked(int row) {
    if (!g_inPanel)
        return false;
    Ui::later([row]() { choose((size_t)row); });
    return true;
}

void toggle() {
    if (isVisible()) {
        if (g_explicit || g_message) {
            hide();
        } else { //the list came up by itself: the shortcut hands it the keys (arrows, Enter, Esc)
            g_explicit = true;
            light(firstStyle());
            stopTimer(g_hideTimer);
        }
        return;
    }
    CaseBar::withSelection([](const std::string& text) {
        g_explicit = true;
        if (text.empty()) {
            showMessage("Chưa chọn chữ nào. Hãy bôi đen chữ cần đổi rồi nhấn lại phím tắt.");
            return;
        }
        g_text = vcase::toUtf16(text);
        if (!buildOffers(true))
            return;
        light(firstStyle());
        place();
        watchClicks();
    });
}

bool keyDown(guint keyval, guint keycode, int modifiers) {
    if (!(modifiers & (Shortcut::kControl | Shortcut::kAlt | Shortcut::kSuper)) && !(keyval >= GDK_KEY_Shift_L && keyval <= GDK_KEY_Hyper_R))
        g_typedSince = true;
    if (!isVisible())
        return false;
    int key = Shortcut::keyOf(keyval, keycode + 8);
    if (Shortcut::matches(vCaseBarHotKey, key, modifiers))
        return false; //toggles it
    if (g_message) { //a message goes away with any key, and the key goes on to the program
        hide();
        return false;
    }
    if (modifiers == 0 && g_explicit) {
        int count = (int)g_rows.size();
        if (keyval == GDK_KEY_Down || keyval == GDK_KEY_Up) {
            light((g_chosen + (keyval == GDK_KEY_Down ? 1 : count - 1)) % count);
            return true;
        }
        if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
            size_t row = (size_t)g_chosen;
            Ui::later([row]() { choose(row); });
            return true;
        }
        if (keyval == GDK_KEY_Escape) {
            hide();
            return true;
        }
    } else if (modifiers == Shortcut::kAlt && key >= '0' && key <= '9') {
        size_t row = key == '0' ? 9 : (size_t)(key - '1');
        if (row < g_rows.size()) {
            Ui::later([row]() { choose(row); });
            return true;
        }
    }
    hide(); //any other key puts the list away and goes on to the program (a letter typed replaces the selection)
    return false;
}

} // namespace CaseBar
