//
//  Shortcut.cpp
//  VOpenKey AI, Linux
//
#include "Shortcut.h"
#include "App.h"
#include "Typing.h"
#include <gdk/gdkx.h>

namespace {

bool g_recording = false;
std::vector<std::pair<int, unsigned> > g_grabbed; //X keycode, modifiers

} // namespace

namespace Shortcut {

const std::vector<Entry>& entries() {
    static const std::vector<Entry> all = {
        {&vSnippetHotKey, "vSnippetHotKey", 0x353, &vSnippetsEnabled, App::OpenSnippets, "mở snippet", "Mở snippet"},
        {&vCaseBarHotKey, "vCaseBarHotKey", 0x343, NULL, App::ToggleCaseBar, "đổi chữ hoa thường", "Đổi chữ hoa thường"},
        {&vRestoreHotKey, "vRestoreHotKey", 0x352, NULL, App::RestoreWord, "khôi phục từ đang gõ", "Khôi phục từ đang gõ"},
        {&vAIHotKey, "vAIHotKey", 0x341, &vAIEnabled, App::OpenAI, "mở trợ lý AI", "Mở trợ lý AI"},
        {&vDictionaryHotKey, "vDictionaryHotKey", 0x344, NULL, App::OpenDictionary, "tra từ điển", "Tra từ điển"},
        {&vSwitchKeyStatus, "vSwitchKeyStatus", 0x25A, NULL, App::SwitchLanguage, "chuyển Anh - Việt", "Phím chuyển"},
        {&convertToolHotKey, "convertToolHotKey", kNone, NULL, App::QuickConvert, "chuyển mã nhanh", "Phím chuyển mã nhanh"},
    };
    return all;
}

bool isNone(int shortcut) {
    return shortcut == 0 || (shortcut & ~kBeep) == kNone || ((shortcut & 0xFF) == kModifiersOnly && !(shortcut & 0xF00));
}

int keyOf(guint keyval, guint hardwareKeycode) {
    if (keyval >= GDK_KEY_F1 && keyval <= GDK_KEY_F24)
        return 0x70 + (int)(keyval - GDK_KEY_F1);
    int character = keyCodeToCharacter(hardwareKeycode);
    //the letter is that of the layout of the user, the place of the key only tells which digit or mark is under Shift
    if (keyval < 0x80 && g_ascii_isalpha((gchar)keyval))
        character = (int)keyval;
    return character < 0x80 ? g_ascii_toupper((gchar)character) : 0;
}

int modifiersOf(guint state) {
    return ((state & GDK_CONTROL_MASK) ? kControl : 0) | ((state & GDK_MOD1_MASK) ? kAlt : 0) |
           ((state & (GDK_MOD4_MASK | GDK_SUPER_MASK)) ? kSuper : 0) | ((state & GDK_SHIFT_MASK) ? kShift : 0);
}

bool matches(int shortcut, int key, int modifiers) {
    return !isNone(shortcut) && (shortcut & 0xFF) == key && (shortcut & 0xF00) == modifiers;
}

std::string describe(int shortcut) {
    if (isNone(shortcut))
        return "Chưa đặt";
    std::string text;
    if (shortcut & kControl) text += "Ctrl + ";
    if (shortcut & kAlt) text += "Alt + ";
    if (shortcut & kSuper) text += "Super + ";
    if (shortcut & kShift) text += "Shift + ";
    int key = shortcut & 0xFF;
    if (key == kModifiersOnly)
        return text.substr(0, text.size() - 3);
    if (key == ' ')
        return text + "Space";
    if (key >= 0x70 && key <= 0x87)
        return text + "F" + std::to_string(key - 0x70 + 1);
    return text + (char)key;
}

std::string conflictOf(int shortcut, const int* own) {
    for (const Entry& entry : entries()) {
        if (entry.shortcut != own && (!entry.enabled || *entry.enabled) && !isNone(shortcut) && !isNone(*entry.shortcut) &&
            (shortcut & 0xFFF) == (*entry.shortcut & 0xFFF))
            return entry.name;
    }
    return std::string();
}

void save(const Entry& entry, int value) {
    *entry.shortcut = value;
    Settings::setInt(entry.setting, value);
    grabGlobally();
    App::changed();
}

bool isRecording() {
    return g_recording;
}

namespace {

struct Field {
    Entry entry;
    std::function<void(const std::string&)> message;
    int held = 0;           //the modifiers pressed since the recording began
};

void showShortcut(GtkWidget* button, Field* field) {
    gtk_button_set_label(GTK_BUTTON(button), describe(*field->entry.shortcut).c_str());
}

void stopRecording(GtkWidget* button, Field* field) {
    g_recording = false;
    g_object_set_data(G_OBJECT(button), "recording", NULL);
    showShortcut(button, field);
    Shortcut::grabGlobally();
}

gboolean keyPressed(GtkWidget* button, GdkEventKey* event, gpointer data) {
    Field* field = (Field*)data;
    if (!g_object_get_data(G_OBJECT(button), "recording"))
        return FALSE;
    int modifiers = modifiersOf(event->state);
    if (event->is_modifier) {
        guint k = event->keyval;
        int own = (k == GDK_KEY_Control_L || k == GDK_KEY_Control_R) ? kControl :
                  (k == GDK_KEY_Alt_L || k == GDK_KEY_Alt_R || k == GDK_KEY_Meta_L || k == GDK_KEY_Meta_R) ? kAlt :
                  (k == GDK_KEY_Super_L || k == GDK_KEY_Super_R) ? kSuper : (k == GDK_KEY_Shift_L || k == GDK_KEY_Shift_R) ? kShift : 0;
        field->held = modifiers | own;
        return TRUE;
    }
    if (event->keyval == GDK_KEY_Escape) {
        stopRecording(button, field);
        field->message("");
        return TRUE;
    }
    if (event->keyval == GDK_KEY_BackSpace && modifiers == 0) {
        save(field->entry, kNone);
        stopRecording(button, field);
        field->message("");
        return TRUE;
    }
    int key = keyOf(event->keyval, event->hardware_keycode);
    if (key == 0)
        return TRUE;
    if (!(modifiers & (kControl | kAlt | kSuper))) {
        field->message("Phím tắt cần kèm Ctrl, Alt hoặc Super.");
        return TRUE;
    }
    int shortcut = key | modifiers | (*field->entry.shortcut & kBeep);
    std::string conflict = conflictOf(shortcut, field->entry.shortcut);
    if (!conflict.empty()) {
        field->message("Phím này đang dùng để " + conflict + ". Chọn phím khác.");
        return TRUE;
    }
    save(field->entry, shortcut);
    stopRecording(button, field);
    field->message("");
    return TRUE;
}

//only the language switch may be modifiers alone (Ctrl + Shift): taken when they are let go
gboolean keyReleased(GtkWidget* button, GdkEventKey* event, gpointer data) {
    Field* field = (Field*)data;
    if (!g_object_get_data(G_OBJECT(button), "recording"))
        return FALSE;
    int held = field->held;
    field->held = 0;
    if (event->is_modifier && field->entry.shortcut == &vSwitchKeyStatus && (held & (held - 1))) { //two of them or more
        save(field->entry, held | kModifiersOnly | (vSwitchKeyStatus & kBeep));
        stopRecording(button, field);
        field->message("");
    }
    return TRUE;
}

} // namespace

GtkWidget* field(const Entry& entry, const std::function<void(const std::string&)>& message) {
    GtkWidget* button = gtk_button_new();
    Field* field = new Field{entry, message};
    showShortcut(button, field);
    gtk_widget_set_size_request(button, 170, -1);
    atk_object_set_name(gtk_widget_get_accessible(button), entry.title);
    g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkWidget* button, gpointer data) {
        Field* field = (Field*)data;
        g_recording = true;
        grabGlobally(); //lets go of them: the field must get the key
        field->held = 0;
        g_object_set_data(G_OBJECT(button), "recording", button);
        gtk_button_set_label(GTK_BUTTON(button), "Nhấn phím tắt...");
        field->message("Nhấn tổ hợp phím (có Ctrl, Alt hoặc Super). Backspace xoá phím tắt, Esc giữ như cũ.");
    }), field);
    g_signal_connect(button, "key-press-event", G_CALLBACK(keyPressed), field);
    g_signal_connect(button, "key-release-event", G_CALLBACK(keyReleased), field);
    g_signal_connect(button, "focus-out-event", G_CALLBACK(+[](GtkWidget* button, GdkEvent*, gpointer data) -> gboolean {
        if (g_object_get_data(G_OBJECT(button), "recording")) {
            stopRecording(button, (Field*)data);
            ((Field*)data)->message("");
        }
        return FALSE;
    }), field);
    g_signal_connect(button, "destroy", G_CALLBACK(+[](GtkWidget* button, gpointer data) {
        if (g_object_get_data(G_OBJECT(button), "recording"))
            stopRecording(button, (Field*)data);
        delete (Field*)data;
    }), field);
    return button;
}

//--- X11 -------------------------------------------------------------------------------------------------------------------

namespace {

int g_pressed = 0; //the key of the last grabbed press: its repeats are not another press

GdkFilterReturn rootFilter(GdkXEvent* native, GdkEvent*, gpointer) {
    XEvent* event = (XEvent*)native;
    if (event->type == KeyRelease && (int)event->xkey.keycode == g_pressed)
        g_pressed = 0;
    if (event->type != KeyPress)
        return GDK_FILTER_CONTINUE;
    int modifiers = modifiersOf(event->xkey.state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask));
    guint keyval = 0;
    gdk_keymap_translate_keyboard_state(gdk_keymap_get_for_display(gdk_display_get_default()), event->xkey.keycode, (GdkModifierType)0, 0,
                                        &keyval, NULL, NULL, NULL);
    int key = keyOf(keyval, event->xkey.keycode);
    for (const Entry& entry : entries()) {
        if ((entry.enabled && !*entry.enabled) || !matches(*entry.shortcut, key, modifiers))
            continue;
        if (g_pressed != (int)event->xkey.keycode) {
            g_pressed = (int)event->xkey.keycode;
            App::run((App::Action)entry.action);
        }
        return GDK_FILTER_REMOVE;
    }
    return GDK_FILTER_CONTINUE;
}

} // namespace

void grabGlobally() {
    GdkDisplay* display = gdk_display_get_default();
    if (!GDK_IS_X11_DISPLAY(display))
        return; //Wayland: a program cannot; the shortcuts work wherever text is typed
    Display* x = GDK_DISPLAY_XDISPLAY(display);
    ::Window root = GDK_ROOT_WINDOW();
    static bool filtering = false;
    if (!filtering) {
        filtering = true;
        gdk_window_add_filter(gdk_get_default_root_window(), rootFilter, NULL);
    }
    gdk_x11_display_error_trap_push(display);
    for (const std::pair<int, unsigned>& grab : g_grabbed)
        XUngrabKey(x, grab.first, grab.second, root);
    g_grabbed.clear();
    for (const Entry& entry : entries()) {
        if (g_recording)
            break;
        //the restore and the language belong to a text field, which gets its keys through IBus: a grab would take the keyboard from it
        if (entry.action == App::RestoreWord || entry.action == App::SwitchLanguage || (entry.enabled && !*entry.enabled) || isNone(*entry.shortcut))
            continue;
        int key = *entry.shortcut & 0xFF;
        KeySym symbol = key >= 0x70 && key <= 0x87 ? XK_F1 + (key - 0x70) : (KeySym)g_ascii_tolower((gchar)key);
        KeyCode code = XKeysymToKeycode(x, symbol);
        if (code == 0 || key == kModifiersOnly)
            continue;
        unsigned modifiers = ((*entry.shortcut & kControl) ? ControlMask : 0) | ((*entry.shortcut & kAlt) ? Mod1Mask : 0) |
                             ((*entry.shortcut & kSuper) ? Mod4Mask : 0) | ((*entry.shortcut & kShift) ? ShiftMask : 0);
        const unsigned locks[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask}; //Caps Lock and Num Lock make no difference
        for (unsigned lock : locks) {
            XGrabKey(x, code, modifiers | lock, root, False, GrabModeAsync, GrabModeAsync);
            g_grabbed.push_back(std::make_pair((int)code, modifiers | lock));
        }
    }
    XSync(x, False);
    gdk_x11_display_error_trap_pop_ignored(display); //another program may have one of them: it still works where text is typed
}

} // namespace Shortcut
