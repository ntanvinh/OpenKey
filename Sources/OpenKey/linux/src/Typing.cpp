//
//  Typing.cpp
//  VOpenKey AI, Linux
//
#include "Typing.h"
#include "App.h"
#include "CaseBar.h"
#include "Shortcut.h"
#include "Suggestion.h"
#include <ibus.h>
#include <gdk/gdkx.h>
#include <X11/Xatom.h>
#undef Status // the macro of Xlib, it hides Typing::Status
#include <algorithm>
#include <string.h>

using std::string;
using std::wstring;

#define VOK_ENGINE_NAME "vopenkey"
#define VOK_COMPONENT_NAME "vn.io.lssoft.VOpenKey"

//--- the engine object of IBus ------------------------------------------------------------------------------------------------

typedef struct { IBusEngine parent; } VokEngine;
typedef struct { IBusEngineClass parent; } VokEngineClass;
G_DEFINE_TYPE(VokEngine, vok_engine, IBUS_TYPE_ENGINE)

namespace {

vKeyHookState* pData = NULL;

IBusBus* g_bus = NULL;
IBusFactory* g_factory = NULL;
IBusEngine* g_engine = NULL;             //the one whose field has the keyboard, NULL when none has
IBusProperty* g_languageProperty = NULL;

string g_app;                            //the program in front
guint g_purpose = IBUS_INPUT_PURPOSE_FREE_FORM;
guint g_hints = 0;
IBusRectangle g_caret = {0, 0, 0, 0};
gint64 g_lastOutput = 0, g_lastKey = 0;  //monotonic, microseconds

int g_flag = 0;                          //the modifiers that are down (Shortcut::kControl...)
int g_peakFlag = 0;                      //the most of them that were down together, 0 once another key was pressed with them
guint g_swallowedKey = 0;                //a key used for a shortcut: its repeats and its release are not for the program either

wstring g_preedit;                       //the underlined word, not yet in the text of the program
std::vector<Uint8> g_syncKey;            //VNI and Unicode compound: how many characters each letter took

bool g_xim = false;                      //an X11 program without IBus of its own (xterm)
bool g_viaDesktop = false;               //Wayland: the desktop stands between IBus and the program (text-input protocol)
wstring g_late;                          //for it: written once it has taken what was written before
guint g_lateTimer = 0;

std::function<void(bool)> g_whenReady;
guint g_whenReadyTimer = 0;

typedef struct { guint keyval; guint code; Uint16 data; bool caps; bool shift; bool lock; bool control; } Key;

//--- writing -------------------------------------------------------------------------------------------------------------------

bool canChangeText() {
    return g_engine && (g_engine->client_capabilities & IBUS_CAP_SURROUNDING_TEXT);
}

//Firefox and its relatives work out where to take text back from a copy of the page that is a moment old: when the page is slower than
//the keys, letters land in another place ("Tiếng iệt đẹp" and a "V" further on)
bool isGecko() {
    static const char* const names[] = {"firefox", "thunderbird", "librewolf", "waterfox", "floorp", "seamonkey", "zen-browser", "tor browser"};
    for (const char* name : names) {
        if (g_app.find(name) != string::npos)
            return true;
    }
    return false;
}

//The word being typed is shown underlined instead of being changed in the text. Also for a program that IBus reaches through the desktop:
//the desktop says the text can be changed, but Chrome does not take anything back ("Tieêngiếng").
bool usesPreedit() {
    if (!g_preedit.empty())
        return true; //not changed in the middle of a word
    return vAlwaysPreedit || !canChangeText() || g_viaDesktop || isGecko() || (vFixRecommendBrowser && g_purpose == IBUS_INPUT_PURPOSE_URL);
}

void showPreedit() {
    IBusText* text = ibus_text_new_from_string(wideStringToUtf8(g_preedit).c_str());
    guint length = ibus_text_get_length(text);
    ibus_text_append_attribute(text, IBUS_ATTR_TYPE_UNDERLINE, IBUS_ATTR_UNDERLINE_SINGLE, 0, (gint)length);
    //a program that takes the keyboard away gets the word, it is not lost
    ibus_engine_update_preedit_text_with_mode(g_engine, text, length, length > 0, IBUS_ENGINE_PREEDIT_COMMIT);
}

//Xlib keeps the texts an X11 program has not taken yet in a stack: of two that wait there the second is read first ("lam,windows  day").
//So such a program gets one at a time. It has taken it when it tells where its cursor is now, or a moment later when it does not tell.
const guint kLateMs = 150;

void writeLate();

void commit(const wstring& text) {
    if (text.empty() || !g_engine)
        return;
    g_lastOutput = g_get_monotonic_time();
    if (g_lateTimer) {
        g_late += text;
        return;
    }
    ibus_engine_commit_text(g_engine, ibus_text_new_from_string(wideStringToUtf8(text).c_str()));
    if (g_xim)
        g_lateTimer = g_timeout_add(kLateMs, [](gpointer) -> gboolean {
            writeLate();
            return G_SOURCE_CONTINUE; //writeLate has removed it
        }, NULL);
}

void writeLate() {
    if (!g_lateTimer)
        return;
    g_source_remove(g_lateTimer);
    g_lateTimer = 0;
    wstring text;
    text.swap(g_late);
    commit(text);
}

void commitPreedit() {
    if (g_preedit.empty())
        return;
    wstring word;
    word.swap(g_preedit);
    ibus_engine_hide_preedit_text(g_engine);
    commit(word);
}

struct Late {
    wstring text;
    IBusEngine* engine;
};

//Takes `count` characters back and writes `text`
void replaceText(size_t count, const wstring& text) {
    if (!g_engine)
        return;
    g_lastOutput = g_get_monotonic_time();
    if (usesPreedit() && count <= g_preedit.size()) {
        g_preedit.erase(g_preedit.size() - count);
        g_preedit += text;
        showPreedit();
        return;
    }
    count -= std::min(count, g_preedit.size());
    if (!g_preedit.empty()) {
        g_preedit.clear();
        ibus_engine_hide_preedit_text(g_engine);
    }
    if (count == 0) {
        commit(text);
        return;
    }
    if (canChangeText()) {
        ibus_engine_delete_surrounding_text(g_engine, -(gint)count, (guint)count);
        commit(text);
        return;
    }
    //a terminal: real backspaces, and the text once they went through
    for (size_t i = 0; i < count; i++) {
        ibus_engine_forward_key_event(g_engine, IBUS_KEY_BackSpace, 14, 0);
        ibus_engine_forward_key_event(g_engine, IBUS_KEY_BackSpace, 14, IBUS_RELEASE_MASK);
    }
    Late* late = new Late{text, (IBusEngine*)g_object_ref(g_engine)};
    g_timeout_add(40, [](gpointer data) -> gboolean {
        Late* late = (Late*)data;
        if (g_engine == late->engine)
            commit(late->text);
        g_object_unref(late->engine);
        delete late;
        return G_SOURCE_REMOVE;
    }, late);
}

//How many characters the last `letters` letters of the word took
size_t charactersOf(size_t letters) {
    if (!IS_DOUBLE_CODE(vCodeTable))
        return letters;
    size_t count = 0;
    for (size_t i = 0; i < letters; i++) {
        if (g_syncKey.empty()) {
            count++;
        } else {
            count += g_syncKey.back();
            g_syncKey.pop_back();
        }
    }
    return count;
}

void appendCode(wstring& out, Uint32 code) {
    size_t before = out.size();
    if (code & PURE_CHARACTER_MASK) {
        out += (wchar_t)(code & 0xFFFF);
    } else if (!(code & CHAR_CODE_MASK)) {
        out += (wchar_t)keyCodeToCharacter(code);
    } else {
        Uint16 character = (Uint16)code;
        if (vCodeTable == 0) {
            out += (wchar_t)character;
        } else if (vCodeTable == 3) { //Unicode compound: the letter, then the mark
            out += (wchar_t)(character & 0x1FFF);
            if (character >> 13)
                out += (wchar_t)_unicodeCompoundMark[(character >> 13) - 1];
        } else { //TCVN3, VNI Windows, CP 1258
            out += (wchar_t)LOBYTE(character);
            if (HIBYTE(character) > 32)
                out += (wchar_t)HIBYTE(character);
        }
    }
    if (IS_DOUBLE_CODE(vCodeTable))
        g_syncKey.push_back((Uint8)(out.size() - before));
}

void setSyncBreak() {
    g_syncKey.clear();
}

string toUtf8(const Uint16* characters, int length) {
    return length > 0 ? wideStringToUtf8(wstring(characters, characters + length)) : string();
}

string typingWord() {
    Uint16 buffer[MAX_BUFF];
    return toUtf8(buffer, vGetTypingWord(buffer, MAX_BUFF));
}

string rawTypingWord() {
    Uint16 buffer[MAX_BUFF];
    return toUtf8(buffer, vGetTypingRawWord(buffer, MAX_BUFF));
}

//The full text of the abbreviation being typed, when the user has to confirm it
string macroOffer() {
    static Uint16 buffer[65536]; //a macro is at most 65535 bytes long
    return vMacroNeedsConfirm && vUseMacro ? toUtf8(buffer, vPeekMacro(buffer, 65536)) : string();
}

//Writes what the engine has worked out for the key. False when the key itself must still go to the program (Tab, Enter...).
bool sendEngineResult(const Key* key) {
    size_t erase = charactersOf(pData->backspaceCount);
    wstring text;
    if (pData->newCharCount <= MAX_BUFF) {
        for (int i = pData->newCharCount - 1; i >= 0; i--)
            appendCode(text, pData->charData[i]);
    }
    bool restore = pData->code == vRestore || pData->code == vRestoreAndStartNewSession;
    bool handled = true;
    if (restore && key) {
        Uint16 character = keyCodeToCharacter(key->data | (key->caps ? CAPS_MASK : 0));
        if (character != 0 && key->data != KEY_EMPTY)
            appendCode(text, character | PURE_CHARACTER_MASK);
        else
            handled = false;
    }
    if (pData->code == vRestoreAndStartNewSession)
        startNewSession();
    replaceText(erase, text);
    //the word is over: nothing underlined is left behind
    if (restore && (!handled || pData->code == vRestoreAndStartNewSession || (key && key->data == KEY_SPACE)))
        commitPreedit();
    return handled;
}

//An abbreviation: its keys are taken back, the text is written, then the key that ended it
bool sendMacro(const Key& key) {
    size_t erase = charactersOf(pData->backspaceCount);
    wstring text;
    for (size_t i = 0; i < pData->macroData.size(); i++)
        appendCode(text, pData->macroData[i]);
    Uint16 character = key.data == KEY_EMPTY ? 0 : keyCodeToCharacter(key.data | (key.shift ? CAPS_MASK : 0));
    if (character != 0)
        appendCode(text, character | PURE_CHARACTER_MASK);
    replaceText(erase, text);
    commitPreedit();
    setSyncBreak();
    return character != 0;
}

//--- the program in front -----------------------------------------------------------------------------------------------------

string lowered(const string& text) {
    gchar* lower = g_utf8_strdown(text.c_str(), -1);
    string result(lower);
    g_free(lower);
    return result;
}

//X11: the class of the active window
string classOfActiveWindow() {
    GdkDisplay* display = gdk_display_get_default();
    if (!GDK_IS_X11_DISPLAY(display))
        return string();
    Display* x = GDK_DISPLAY_XDISPLAY(display);
    string name;
    gdk_x11_display_error_trap_push(display);
    Atom type = 0;
    int format = 0;
    unsigned long count = 0, rest = 0;
    unsigned char* value = NULL;
    if (XGetWindowProperty(x, GDK_ROOT_WINDOW(), gdk_x11_get_xatom_by_name("_NET_ACTIVE_WINDOW"), 0, 1, False, XA_WINDOW, &type, &format,
                           &count, &rest, &value) == Success && value) {
        ::Window window = count > 0 ? (::Window)*(unsigned long*)value : 0;
        XClassHint hint = {NULL, NULL};
        if (window && XGetClassHint(x, window, &hint)) {
            name = hint.res_class && *hint.res_class ? hint.res_class : (hint.res_name ? hint.res_name : "");
            if (hint.res_name) XFree(hint.res_name);
            if (hint.res_class) XFree(hint.res_class);
        }
        XFree(value);
    }
    gdk_x11_display_error_trap_pop_ignored(display);
    return lowered(name);
}

void setApp(const string& name) {
    if (name.empty() || name == g_app)
        return;
    g_app = name;
    CaseBar::hide();
    if (!Typing::inOwnWindow() && vUseSmartSwitchKey) {
        int before = vLanguage | (vCodeTable << 1);
        int saved = getAppInputMethodStatus(g_app, before); //the one of now is stored for a program that is new
        if (saved != -1 && (saved & 1) != vLanguage) {
            vLanguage = saved & 1;
            Settings::setInt("vLanguage", vLanguage);
        }
        if (saved != -1 && vRememberCode && (saved >> 1) != vCodeTable)
            App::setCodeTable(saved >> 1);
        if (saved != -1 && before != (vLanguage | (vCodeTable << 1)))
            App::changed();
        std::vector<Byte> data;
        getSmartSwitchKeySaveData(data);
        Settings::setBytes("smartSwitchKey", data);
    }
    startNewSession();
    Suggestion::applicationActivated(g_app);
}

void fieldReady();

GdkFilterReturn activeWindowFilter(GdkXEvent* native, GdkEvent*, gpointer) {
    XEvent* event = (XEvent*)native;
    if (event->type == PropertyNotify && event->xproperty.atom == gdk_x11_get_xatom_by_name("_NET_ACTIVE_WINDOW")) {
        setApp(classOfActiveWindow());
        if (g_engine)
            fieldReady(); //its field may have told before the window manager did
    }
    return GDK_FILTER_CONTINUE;
}

//--- keys ---------------------------------------------------------------------------------------------------------------------

int modifierOfKey(guint keyval) {
    switch (keyval) {
    case IBUS_KEY_Control_L: case IBUS_KEY_Control_R: return Shortcut::kControl;
    case IBUS_KEY_Alt_L: case IBUS_KEY_Alt_R: case IBUS_KEY_Meta_L: case IBUS_KEY_Meta_R: return Shortcut::kAlt;
    case IBUS_KEY_Super_L: case IBUS_KEY_Super_R: return Shortcut::kSuper;
    case IBUS_KEY_Shift_L: case IBUS_KEY_Shift_R: return Shortcut::kShift;
    }
    return 0;
}

bool isOtherModifier(guint keyval) {
    return (keyval >= IBUS_KEY_Shift_L && keyval <= IBUS_KEY_Hyper_R) || keyval == IBUS_KEY_Num_Lock || keyval == IBUS_KEY_Scroll_Lock ||
           (keyval >= IBUS_KEY_ISO_Lock && keyval <= IBUS_KEY_ISO_Level5_Lock);
}

//The key as the typing engine knows it. A letter is the one the layout of the user gives (Dvorak, AZERTY...), not the place of the key.
Key keyFor(guint keyval, guint code, guint state) {
    Key key;
    key.keyval = keyval;
    key.code = code;
    key.shift = (state & IBUS_SHIFT_MASK) != 0;
    key.lock = (state & IBUS_LOCK_MASK) != 0;
    key.control = (state & (IBUS_CONTROL_MASK | IBUS_MOD1_MASK | IBUS_MOD4_MASK | IBUS_SUPER_MASK)) != 0;
    key.data = KEY_EMPTY;
    switch (keyval) {
    case IBUS_KEY_BackSpace: key.data = KEY_DELETE; break;
    case IBUS_KEY_Tab: case IBUS_KEY_ISO_Left_Tab: key.data = KEY_TAB; break;
    case IBUS_KEY_Return: case IBUS_KEY_KP_Enter: key.data = KEY_RETURN; break;
    case IBUS_KEY_Escape: key.data = KEY_ESC; break;
    case IBUS_KEY_Left: key.data = KEY_LEFT; break;
    case IBUS_KEY_Right: key.data = KEY_RIGHT; break;
    case IBUS_KEY_Up: key.data = KEY_UP; break;
    case IBUS_KEY_Down: key.data = KEY_DOWN; break;
    default: {
        std::map<Uint32, Uint32>::const_iterator found = _characterMap.find(keyval);
        if (found != _characterMap.end()) {
            key.data = (Uint16)(found->second & CHAR_MASK);
            //a mark that this layout has under another key is still the mark: the Shift that counts is the one of the US keyboard
            if (!g_ascii_isalpha((gchar)keyval))
                key.shift = (found->second & CAPS_MASK) != 0;
        }
    }
    }
    bool letter = keyval < 0x80 && g_ascii_isalpha((gchar)keyval);
    key.caps = letter ? g_ascii_isupper((gchar)keyval) : key.shift;
    return key;
}

//Pressed a while ago with the text cursor in another place since: a click is not a key, so the text itself is asked
void forgetMovedWord() {
    gint64 now = g_get_monotonic_time();
    bool idle = now - std::max(g_lastKey, g_lastOutput) > 400000;
    g_lastKey = now;
    if (!idle || usesPreedit() || vCodeTable != 0)
        return;
    string word = typingWord();
    if (word.empty())
        return;
    IBusText* text = NULL;
    guint cursor = 0, anchor = 0;
    ibus_engine_get_surrounding_text(g_engine, &text, &cursor, &anchor);
    if (!text)
        return;
    const gchar* all = ibus_text_get_text(text);
    glong length = g_utf8_strlen(all, -1);
    if (length > 0 && (glong)cursor <= length) {
        string before(all, (size_t)(g_utf8_offset_to_pointer(all, cursor) - all));
        if (before.size() < word.size() || before.compare(before.size() - word.size(), word.size(), word) != 0) {
            startNewSession();
            Suggestion::reset();
        }
    }
    g_object_unref(text);
}

bool runShortcut(int key) {
    for (const Shortcut::Entry& entry : Shortcut::entries()) {
        if ((entry.enabled && !*entry.enabled) || !Shortcut::matches(*entry.shortcut, key, g_flag))
            continue;
        if (entry.action == App::RestoreWord)
            return vLanguage != 0 && Typing::restoreWord(); //nothing to give back: the key goes to the program
        App::run((App::Action)entry.action);
        return true;
    }
    return false;
}

void modifierKey(int modifier, bool release) {
    if (!release) {
        g_flag |= modifier;
        g_peakFlag = g_flag;
        return;
    }
    int peak = g_peakFlag;
    g_flag &= ~modifier;
    g_peakFlag = 0;
    if (peak == 0)
        return; //a key was pressed with them: a shortcut, or a capital letter
    if (Shortcut::matches(vSwitchKeyStatus, Shortcut::kModifiersOnly, peak))
        App::run(App::SwitchLanguage);
    else if (vTempOffSpelling && (peak & Shortcut::kControl))
        vTempOffSpellChecking();
    else if (vTempOffOpenKey && (peak & Shortcut::kAlt))
        vTempOffEngine();
}

//true: the key is not for the program
bool keyPressed(guint keyval, guint code, guint state) {
    Key key = keyFor(keyval, code, state);
    int shortcutKey = Shortcut::keyOf(keyval, code + 8);
    if (Shortcut::isRecording())
        return false;

    if (CaseBar::keyDown(keyval, code, g_flag)) {
        g_swallowedKey = code;
        return true;
    }
    if (shortcutKey != 0 && runShortcut(shortcutKey)) {
        g_swallowedKey = code;
        return true;
    }

    if (vLanguage == 0) {
        commitPreedit();
        if (Suggestion::isShowing())
            Suggestion::reset();
        if (vUseMacro && vUseMacroInEnglishMode) {
            vEnglishMode(vKeyEventState::KeyDown, key.data, key.shift || key.lock, key.control || key.data == KEY_EMPTY);
            if (pData->code == vReplaceMaro)
                return sendMacro(key);
        }
        return false;
    }

    forgetMovedWord();
    bool suggesting = !Typing::inOwnWindow();
    //Tab or Alt+1-5 chooses a suggestion from the bar; Esc puts it away (and goes on to the program)
    if (suggesting && Suggestion::isShowing()) {
        if (keyval == IBUS_KEY_Escape) {
            Suggestion::reset();
        } else {
            int slot = -1;
            if (g_flag == 0 && keyval == IBUS_KEY_Tab && vSuggestTabAccepts)
                slot = 0;
            else if (g_flag == Shortcut::kAlt && shortcutKey >= '1' && shortcutKey <= '5')
                slot = shortcutKey - '1';
            if (slot >= 0 && Typing::acceptSuggestion(slot)) {
                g_swallowedKey = code;
                return true;
            }
        }
    }
    //a suggestion was just chosen and left its space: a closing mark typed now takes the place of that space, and a letter after the
    //mark gets a space before it
    if (suggesting && Suggestion::spaceAdjustmentPending() && !key.control) {
        gunichar typed = ibus_keyval_to_unicode(keyval);
        int adjustment = typed != 0 ? Suggestion::spaceAdjustment(typed) : 0;
        if (adjustment < 0)
            replaceText(1, wstring());
        else if (adjustment > 0)
            replaceText(0, L" ");
    }

    bool wasEmpty = g_preedit.empty(), inWord = key.data == KEY_DELETE && !key.control && !typingWord().empty();
    vKeyHandleEvent(vKeyEvent::Keyboard, vKeyEventState::KeyDown, key.data, key.caps ? (key.lock && !key.shift ? 2 : 1) : (key.shift && !g_ascii_isalpha((gchar)keyval) ? 1 : 0),
                    key.control || key.data == KEY_EMPTY);
    if (suggesting && Suggestion::isActive()) {
        vsuggest::KeyKind kind = vsuggest::KeyKind::Other;
        if (key.data == KEY_SPACE && !key.control && pData->code == vDoNothing)
            kind = vsuggest::KeyKind::Space;
        else if (key.data == KEY_DELETE)
            kind = vsuggest::KeyKind::Delete;
        Suggestion::keyProcessed(kind, typingWord(), rawTypingWord(), macroOffer());
    }

    if (pData->code == vReplaceMaro)
        return sendMacro(key);
    if (pData->code == vWillProcess || pData->code == vRestore || pData->code == vRestoreAndStartNewSession)
        return sendEngineResult(&key);

    //the engine changes nothing: the key is an ordinary one
    if (key.data == KEY_DELETE && !key.control) {
        size_t characters = charactersOf(1);
        if (usesPreedit()) {
            if (wasEmpty) {
                startNewSession(); //the letters before are in the text already: they cannot be changed any more
                return false;
            }
            replaceText(std::min(characters, g_preedit.size()), wstring());
            return true;
        }
        if (inWord || characters > 1) { //a letter and its mark go together
            replaceText(characters, wstring());
            return true;
        }
        return false;
    }
    if (pData->extCode == 1)
        setSyncBreak();
    Uint16 character = key.control || key.data == KEY_EMPTY ? 0 : keyCodeToCharacter(key.data | (key.caps ? CAPS_MASK : 0));
    if (pData->extCode == 3 && character != 0 && IS_DOUBLE_CODE(vCodeTable))
        g_syncKey.push_back(1);
    gunichar typed = key.control ? 0 : ibus_keyval_to_unicode(keyval);
    bool printable = typed >= 0x20 && typed != 0x7F;
    if (!usesPreedit()) {
        //The program inserts a key it gets back later than what is written here: at a high speed, or when the computer is busy, the letters
        //would change places ("tiet" for "viet"). So all the text goes the same way.
        if (printable)
            commit(wstring(1, (wchar_t)typed));
        return printable;
    }
    bool letter = character != 0 && pData->extCode != 1 && key.data != KEY_SPACE &&
                  (g_ascii_isalnum((gchar)character) || !typingWord().empty() || vCodeTable != 0) && !g_ascii_ispunct((gchar)character);
    if (letter) {
        g_preedit += (wchar_t)character;
        showPreedit();
        return true;
    }
    if (printable) //a space or a mark ends the word and is written with it
        g_preedit += (wchar_t)typed;
    commitPreedit();
    return printable; //an arrow, Enter... goes to the program
}

void fieldReady() {
    if (!g_whenReady || Typing::inOwnWindow())
        return;
    //a moment, for the program to be done with getting the keyboard back
    if (g_whenReadyTimer)
        g_source_remove(g_whenReadyTimer);
    g_whenReadyTimer = g_timeout_add(60, [](gpointer) -> gboolean {
        g_whenReadyTimer = 0;
        std::function<void(bool)> done;
        done.swap(g_whenReady);
        if (done)
            done(g_engine != NULL);
        return G_SOURCE_REMOVE;
    }, NULL);
}

void updateProperty() {
    if (!g_languageProperty)
        return;
    ibus_property_set_symbol(g_languageProperty, ibus_text_new_from_static_string(vLanguage ? "V" : "E"));
    ibus_property_set_label(g_languageProperty, ibus_text_new_from_static_string("Bật Tiếng Việt"));
    ibus_property_set_state(g_languageProperty, vLanguage ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED);
    if (g_engine)
        ibus_engine_update_property(g_engine, g_languageProperty);
}

} // namespace

//--- what IBus calls ------------------------------------------------------------------------------------------------------------

static gboolean engineProcessKey(IBusEngine* engine, guint keyval, guint keycode, guint state) {
    if (engine != g_engine)
        g_engine = engine;
    bool release = (state & IBUS_RELEASE_MASK) != 0;
    if (state & IBUS_FORWARD_MASK)
        return FALSE; //a backspace of ours, on its way to the program
    if (keyval == 0 || keyval == IBUS_KEY_VoidSymbol)
        return FALSE; //not a key: X11 programs (xterm) get a text that was written with an event like this
    if (g_swallowedKey != 0 && keycode == g_swallowedKey) {
        if (release)
            g_swallowedKey = 0;
        return TRUE;
    }
    if (Typing::fieldIsSecret())
        return FALSE;
    int modifier = modifierOfKey(keyval);
    if (modifier) {
        modifierKey(modifier, release);
        return FALSE;
    }
    if (release || isOtherModifier(keyval))
        return FALSE;
    g_flag = Shortcut::modifiersOf(state); //a release may have gone to another window
    g_peakFlag = 0;
    bool taken = keyPressed(keyval, keycode, state);
    if (!taken)
        writeLate(); //Enter, an arrow...: it does not overtake the text
    return taken;
}

static void engineFocusIn(IBusEngine* engine, const gchar*, const gchar* client) {
    writeLate();
    g_engine = engine;
    g_xim = client && g_str_has_prefix(client, "xim");
    g_viaDesktop = client && (strcmp(client, "gnome-shell") == 0 || strcmp(client, "cinnamon") == 0 || strstr(client, "wayland"));
    g_preedit.clear();
    g_syncKey.clear();
    g_flag = g_peakFlag = 0;
    g_swallowedKey = 0;
    ibus_engine_get_surrounding_text(engine, NULL, NULL, NULL); //from now on the program tells the text around the cursor
    string name = classOfActiveWindow();
    if (name.empty() && client) { //Wayland: "gtk3-im:org.gnome.gedit"
        const char* colon = strchr(client, ':');
        name = lowered(colon ? colon + 1 : client);
    }
    setApp(name);
    startNewSession();
    Suggestion::reset();
    IBusPropList* list = ibus_prop_list_new();
    ibus_prop_list_append(list, g_languageProperty);
    ibus_prop_list_append(list, ibus_property_new("settings", PROP_TYPE_NORMAL, ibus_text_new_from_static_string("Bảng điều khiển..."), NULL,
                                                  NULL, TRUE, TRUE, PROP_STATE_UNCHECKED, NULL));
    ibus_engine_register_properties(engine, list);
    fieldReady();
}

static void engineFocusOut(IBusEngine* engine, const gchar*) {
    if (engine != g_engine)
        return;
    writeLate();
    g_preedit.clear(); //the program keeps the word (IBUS_ENGINE_PREEDIT_COMMIT)
    startNewSession();
    Suggestion::reset();
    CaseBar::fieldLeft();
    g_engine = NULL;
}

static void engineReset(IBusEngine* engine) {
    //programs also say this after what was just written changed their text
    if (engine != g_engine || g_get_monotonic_time() - g_lastOutput < 300000)
        return;
    CaseBar::fieldReset();
    g_preedit.clear();
    startNewSession();
    Suggestion::reset();
}

static void engineDisable(IBusEngine* engine) {
    engineFocusOut(engine, NULL);
    App::changed();
}

static void engineContentType(IBusEngine*, guint purpose, guint hints) {
    g_purpose = purpose;
    g_hints = hints;
    Suggestion::setFieldPrivate((hints & IBUS_INPUT_HINT_PRIVATE) != 0);
}

static void engineCursorLocation(IBusEngine* engine, gint x, gint y, gint w, gint h) {
    g_caret.x = x; g_caret.y = y; g_caret.width = w; g_caret.height = h;
    if (engine != g_engine)
        return;
    writeLate();
    Suggestion::caretMoved();
}

static void enginePropertyActivate(IBusEngine*, const gchar* name, guint) {
    App::run(strcmp(name, "settings") == 0 ? App::OpenControlPanel : App::SwitchLanguage);
}

static void engineCandidateClicked(IBusEngine*, guint index, guint, guint) {
    if (!CaseBar::clicked((int)index))
        Typing::acceptSuggestion((int)index);
}

static void vok_engine_init(VokEngine*) {}

static void vok_engine_class_init(VokEngineClass* self) {
    IBusEngineClass* engine = IBUS_ENGINE_CLASS(self);
    engine->process_key_event = engineProcessKey;
    engine->focus_in_id = engineFocusIn;
    engine->focus_out_id = engineFocusOut;
    engine->reset = engineReset;
    engine->disable = engineDisable;
    engine->set_content_type = engineContentType;
    engine->set_cursor_location = engineCursorLocation;
    engine->property_activate = enginePropertyActivate;
    engine->candidate_clicked = engineCandidateClicked;
}

//--- the connection -------------------------------------------------------------------------------------------------------------

namespace {

IBusEngine* createEngine(IBusFactory* factory, const gchar* name, gpointer) {
    static guint number = 0;
    if (strcmp(name, VOK_ENGINE_NAME) != 0)
        return NULL;
    gchar* path = g_strdup_printf("/org/freedesktop/IBus/Engine/vopenkey/%u", ++number);
    IBusEngine* engine = IBUS_ENGINE(g_object_new(vok_engine_get_type(), "engine-name", name, "object-path", path, "connection",
                                                  ibus_service_get_connection(IBUS_SERVICE(factory)), "has-focus-id", TRUE, NULL));
    g_free(path);
    return engine;
}

void connected(IBusBus*, gpointer) {
    if (g_factory)
        g_object_unref(g_factory);
    g_factory = ibus_factory_new(ibus_bus_get_connection(g_bus));
    g_object_ref_sink(g_factory);
    g_signal_connect(g_factory, "create-engine", G_CALLBACK(createEngine), NULL);
    //the daemon knows the engine from the file of the component; it is told too, for a program that was not installed yet when it started
    IBusComponent* component = ibus_component_new(VOK_COMPONENT_NAME, VOK_APP_NAME, App::version().c_str(), "GPL", "LSSoft",
                                                  "https://github.com/ntanvinh/OpenKey", "", "vopenkey");
    ibus_component_add_engine(component, ibus_engine_desc_new(VOK_ENGINE_NAME, VOK_APP_NAME, "Bộ gõ Tiếng Việt", "vi", "GPL", "LSSoft",
                                                              "vopenkey", "default"));
    ibus_bus_register_component(g_bus, component);
    ibus_bus_request_name(g_bus, VOK_COMPONENT_NAME, 0);
    ibus_bus_set_watch_ibus_signal(g_bus, TRUE);
    App::changed();
}

} // namespace

namespace Typing {

void start() {
    pData = (vKeyHookState*)vKeyInit();
    ibus_init();
    g_languageProperty = ibus_property_new("InputMode", PROP_TYPE_TOGGLE, ibus_text_new_from_static_string("Bật Tiếng Việt"), NULL, NULL, TRUE, TRUE,
                                           PROP_STATE_CHECKED, NULL);
    g_object_ref_sink(g_languageProperty);
    updateProperty();
    if (GDK_IS_X11_DISPLAY(gdk_display_get_default())) {
        GdkWindow* root = gdk_get_default_root_window();
        gdk_window_set_events(root, (GdkEventMask)(gdk_window_get_events(root) | GDK_PROPERTY_CHANGE_MASK));
        gdk_window_add_filter(root, activeWindowFilter, NULL);
        setApp(classOfActiveWindow());
    }
    g_bus = ibus_bus_new();
    g_object_ref_sink(g_bus);
    g_signal_connect(g_bus, "connected", G_CALLBACK(connected), NULL);
    g_signal_connect(g_bus, "disconnected", G_CALLBACK(+[](IBusBus*, gpointer) {
        g_engine = NULL;
        Suggestion::reset();
        App::changed();
    }), NULL);
    g_signal_connect(g_bus, "global-engine-changed", G_CALLBACK(+[](IBusBus*, const gchar*, gpointer) { App::changed(); }), NULL);
    if (ibus_bus_is_connected(g_bus))
        connected(g_bus, NULL);
}

void stop() {
    commitPreedit();
    g_engine = NULL;
}

Status status() {
    if (!g_bus || !ibus_bus_is_connected(g_bus))
        return Status::NoIBus;
    IBusEngineDesc* engine = ibus_bus_get_global_engine(g_bus);
    bool ours = engine && strcmp(ibus_engine_desc_get_name(engine), VOK_ENGINE_NAME) == 0;
    if (engine)
        g_object_unref(engine);
    return ours ? Status::Ready : Status::NotChosen;
}

namespace {

//Cinnamon and GNOME have their own list of input sources; ours goes first and the others stay
bool addToDesktop(const char* schema) {
    GSettingsSchema* found = g_settings_schema_source_lookup(g_settings_schema_source_get_default(), schema, TRUE);
    if (!found)
        return false;
    bool has = g_settings_schema_has_key(found, "sources") && g_settings_schema_has_key(found, "current");
    g_settings_schema_unref(found);
    if (!has)
        return false;
    GSettings* settings = g_settings_new(schema);
    GVariant* sources = g_settings_get_value(settings, "sources");
    GVariantBuilder builder;
    g_variant_builder_init(&builder, G_VARIANT_TYPE("a(ss)"));
    g_variant_builder_add(&builder, "(ss)", "ibus", VOK_ENGINE_NAME);
    GVariantIter iterator;
    const gchar *kind, *id;
    g_variant_iter_init(&iterator, sources);
    while (g_variant_iter_next(&iterator, "(&s&s)", &kind, &id)) {
        if (strcmp(id, VOK_ENGINE_NAME) != 0)
            g_variant_builder_add(&builder, "(ss)", kind, id);
    }
    bool ok = g_settings_set_value(settings, "sources", g_variant_builder_end(&builder));
    g_settings_set_uint(settings, "current", 0);
    g_variant_unref(sources);
    g_object_unref(settings);
    g_settings_sync();
    return ok;
}

//Not waited for in the call: IBus asks this program for the engine, or to put it away, before it answers
void setGlobalEngine(const string& name, const std::function<void(bool)>& done) {
    ibus_bus_set_global_engine_async(g_bus, name.c_str(), 5000, NULL, [](GObject*, GAsyncResult* result, gpointer data) {
        GError* error = NULL;
        bool ok = ibus_bus_set_global_engine_async_finish(g_bus, result, &error) != FALSE;
        if (!ok)
            g_warning("IBus did not change the engine: %s", error ? error->message : "");
        g_clear_error(&error);
        std::function<void(bool)>* done = (std::function<void(bool)>*)data;
        (*done)(ok);
        delete done;
    }, new std::function<void(bool)>(done));
}

} // namespace

void chooseAsInputMethod(const std::function<void(bool)>& done) {
    const gchar* desktop = g_getenv("XDG_CURRENT_DESKTOP");
    string name = desktop ? desktop : "";
    if (name.find("Cinnamon") != string::npos)
        addToDesktop("org.cinnamon.desktop.input-sources");
    else if (name.find("GNOME") != string::npos)
        addToDesktop("org.gnome.desktop.input-sources");
    if (!g_bus || !ibus_bus_is_connected(g_bus)) {
        done(false);
        return;
    }
    if (IBusEngineDesc* before = ibus_bus_get_global_engine(g_bus)) {
        if (strcmp(ibus_engine_desc_get_name(before), VOK_ENGINE_NAME) != 0)
            Settings::setText("previousEngine", ibus_engine_desc_get_name(before));
        g_object_unref(before);
    }
    const gchar* engines[] = {VOK_ENGINE_NAME, NULL};
    ibus_bus_preload_engines_async(g_bus, engines, -1, NULL, NULL, NULL);
    setGlobalEngine(VOK_ENGINE_NAME, [done](bool ok) {
        App::changed();
        done(ok);
    });
}

void giveBack(const std::function<void()>& done) {
    if (status() == Status::Ready)
        setGlobalEngine(Settings::getText("previousEngine", "xkb:us::eng"), [done](bool) { done(); });
    else
        done();
}

string currentApp() {
    return g_app;
}

bool hasField() {
    return g_engine != NULL;
}

bool inOwnWindow() {
    return g_app == "vopenkey" || g_app == VOK_APP_ID;
}

bool fieldIsSecret() {
    return g_purpose == IBUS_INPUT_PURPOSE_PASSWORD || g_purpose == IBUS_INPUT_PURPOSE_PIN;
}

void languageChanged() {
    updateProperty();
    if (g_engine)
        commitPreedit();
    startNewSession();
    Suggestion::reset();
}

void switchLanguage() {
    vLanguage = vLanguage ? 0 : 1;
    Settings::setInt("vLanguage", vLanguage);
    if (vSwitchKeyStatus & Shortcut::kBeep)
        gdk_display_beep(gdk_display_get_default());
    if (vUseSmartSwitchKey && !inOwnWindow() && !g_app.empty()) {
        setAppInputMethodStatus(g_app, vLanguage | (vCodeTable << 1));
        std::vector<Byte> data;
        getSmartSwitchKeySaveData(data);
        Settings::setBytes("smartSwitchKey", data);
    }
    languageChanged();
    App::changed();
}

void resetWord() {
    if (g_engine)
        commitPreedit();
    startNewSession();
    Suggestion::reset();
}

bool restoreWord() {
    if (!g_engine || !vRestoreWord())
        return false;
    sendEngineResult(NULL);
    Suggestion::reset(); //the word is no longer what the suggestion bar was looking at
    return true;
}

bool acceptSuggestion(int slot) {
    string text;
    size_t erase = 0;
    if (!g_engine || !Suggestion::accept(slot, typingWord(), text, erase))
        return false;
    replaceText(erase, utf8ToWideString(text));
    startNewSession(); //the word on screen is no longer what the typing engine has
    g_syncKey.clear();
    return true;
}

bool caretLine(int& x, int& y, int& height) {
    if (!g_engine || (g_caret.x <= 0 && g_caret.y <= 0 && g_caret.height <= 0) || !GDK_IS_X11_DISPLAY(gdk_display_get_default()))
        return false;
    //the program gives device pixels, windows are placed in the units of GTK
    int scale = std::max(1, gdk_monitor_get_scale_factor(gdk_display_get_monitor_at_point(gdk_display_get_default(), g_caret.x, g_caret.y)));
    x = g_caret.x / scale;
    y = g_caret.y / scale;
    height = std::max(g_caret.height / scale, 16);
    return true;
}

bool showInPanel(const std::vector<string>& words) {
    if (GDK_IS_X11_DISPLAY(gdk_display_get_default()))
        return false;
    if (!g_engine)
        return true;
    IBusLookupTable* table = ibus_lookup_table_new(5, 0, FALSE, FALSE);
    ibus_lookup_table_set_orientation(table, IBUS_ORIENTATION_HORIZONTAL);
    for (size_t i = 0; i < words.size(); i++) {
        ibus_lookup_table_append_candidate(table, ibus_text_new_from_string(words[i].c_str()));
        ibus_lookup_table_append_label(table, ibus_text_new_from_string(i == 0 && vSuggestTabAccepts ? "Tab" : ("Alt+" + std::to_string(i + 1)).c_str()));
    }
    ibus_engine_update_lookup_table(g_engine, table, TRUE);
    return true;
}

bool showListInPanel(const std::vector<string>& rows, int chosen) {
    if (GDK_IS_X11_DISPLAY(gdk_display_get_default()))
        return false;
    if (!g_engine || rows.empty())
        return true;
    IBusLookupTable* table = ibus_lookup_table_new((guint)rows.size(), (guint)std::max(chosen, 0), chosen >= 0, FALSE);
    ibus_lookup_table_set_orientation(table, IBUS_ORIENTATION_VERTICAL);
    for (size_t i = 0; i < rows.size(); i++) {
        ibus_lookup_table_append_candidate(table, ibus_text_new_from_string(rows[i].c_str()));
        ibus_lookup_table_append_label(table, ibus_text_new_from_string(("Alt+" + std::to_string((i + 1) % 10)).c_str()));
    }
    ibus_engine_update_lookup_table(g_engine, table, TRUE);
    return true;
}

void hideInPanel() {
    if (g_engine && !GDK_IS_X11_DISPLAY(gdk_display_get_default()))
        ibus_engine_hide_lookup_table(g_engine);
}

string selectedText() {
    if (!canChangeText())
        return string();
    IBusText* text = NULL;
    guint cursor = 0, anchor = 0;
    ibus_engine_get_surrounding_text(g_engine, &text, &cursor, &anchor);
    if (!text)
        return string();
    const gchar* all = ibus_text_get_text(text);
    glong length = g_utf8_strlen(all, -1);
    glong from = std::min(cursor, anchor), to = std::max(cursor, anchor);
    string selected;
    if (from < to && to <= length)
        selected.assign(g_utf8_offset_to_pointer(all, from), g_utf8_offset_to_pointer(all, to));
    g_object_unref(text);
    return selected;
}

bool insertText(const string& text) {
    //a line break written into a terminal would run what is before it
    if (!g_engine || fieldIsSecret() || (!canChangeText() && text.find('\n') != string::npos))
        return false;
    commitPreedit();
    startNewSession();
    Suggestion::reset();
    commit(utf8ToWideString(text));
    return true;
}

void whenFieldReady(int timeoutMs, const std::function<void(bool)>& done) {
    g_whenReady = done;
    if (g_whenReadyTimer)
        g_source_remove(g_whenReadyTimer);
    g_whenReadyTimer = g_timeout_add((guint)timeoutMs, [](gpointer) -> gboolean {
        g_whenReadyTimer = 0;
        std::function<void(bool)> done;
        done.swap(g_whenReady);
        if (done)
            done(false);
        return G_SOURCE_REMOVE;
    }, NULL);
    if (g_engine)
        fieldReady();
}

} // namespace Typing
