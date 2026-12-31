//
//  Suggestion.cpp
//  VOpenKey AI, Linux
//
#include "Suggestion.h"
#include "App.h"
#include "Typing.h"
#include "Ui.h"
#include "../../engine/AppExclusions.h"
#include "../../engine/SensitiveField.h"
#include "../../engine/SuggestAppearance.h"
#include <atspi/atspi.h>
#include <gdk/gdkx.h>
#include <ibus.h>
#include <algorithm>
#include <memory>
#include <unistd.h>

namespace appearance = vsuggest::appearance;

namespace {

//Tab completes shell commands and moves between fields, these programs would lose that. The list the user starts from.
const char* const kDefaultExcludedApps[] = {
    "gnome-terminal-server", "gnome-terminal", "org.gnome.terminal", "org.gnome.console", "org.gnome.ptyxis", "xterm", "uxterm", "urxvt",
    "konsole", "org.kde.konsole", "xfce4-terminal", "mate-terminal", "lxterminal", "qterminal", "tilix", "terminator", "guake", "alacritty",
    "kitty", "foot", "st-256color", "org.wezfurlong.wezterm", "com.mitchellh.ghostty", "hyper"
};
const char kExcludedAppsSetting[] = "vSuggestExcludedApps";

const size_t kMaxLength = 36;            //a word fits the bar, the full text of an abbreviation may be a paragraph
const int kHoverDelayMs = 1200;          //give the user time to read before the bar yields to the pointer

std::vector<std::string> g_excludedApps;
std::unique_ptr<vsuggest::Engine> g_engine;
std::unique_ptr<vsuggest::Session> g_session;
bool g_started = false;
bool g_appExcluded = false;
bool g_featureOn = false;                //the suggestions or the abbreviations that wait are on
bool g_fieldPrivate = false;             //the field says it is private
bool g_fieldSecret = false;              //its name says it holds a secret (a one-time code...): nothing is suggested or learned
bool g_refreshPosted = false;
bool g_listening = false;                //to the focus, for the name of the field

GtkWidget* g_bar = NULL;
GtkWidget* g_words = NULL;
guint g_hoverTimer = 0;
bool g_faded = false;

class BarHost : public vsuggest::Host {
public:
    void showCandidates(const std::vector<vsuggest::Candidate>& candidates, const std::string&) override {
        std::vector<std::string> words;
        for (size_t i = 0; i < candidates.size(); i++)
            words.push_back(Ui::oneLine(candidates[i].text, kMaxLength));
        show(words);
    }
    void hideCandidates() override;
    void show(const std::vector<std::string>& words);
};
BarHost g_host;

void setOpacity(bool faded) {
    g_faded = faded;
    gtk_widget_set_opacity(g_bar, appearance::alphaForTransparency(faded ? vSuggestHoverTransparency : vSuggestTransparency) / 255.0);
}

void stopHover() {
    if (g_hoverTimer)
        g_source_remove(g_hoverTimer);
    g_hoverTimer = 0;
}

void createBar() {
    if (g_bar)
        return;
    g_bar = Ui::popup("VOpenKey AI - Gợi ý");
    gtk_widget_set_name(g_bar, "vopenkey-suggestions");
    g_words = Ui::row(2);
    Ui::setStyle(g_words, "popup", true);
    gtk_container_add(GTK_CONTAINER(g_bar), g_words);
    gtk_widget_add_events(g_bar, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_signal_connect(g_bar, "enter-notify-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer) -> gboolean {
        if (!g_hoverTimer && !g_faded)
            g_hoverTimer = g_timeout_add(kHoverDelayMs, [](gpointer) -> gboolean {
                g_hoverTimer = 0;
                setOpacity(true);
                return G_SOURCE_REMOVE;
            }, NULL);
        return FALSE;
    }), NULL);
    g_signal_connect(g_bar, "leave-notify-event", G_CALLBACK(+[](GtkWidget*, GdkEventCrossing* event, gpointer) -> gboolean {
        if (event->detail == GDK_NOTIFY_INFERIOR)
            return FALSE; //to a word of the bar
        stopHover();
        setOpacity(false);
        return FALSE;
    }), NULL);
}

void placeBar() {
    int x, y, height;
    if (Typing::caretLine(x, y, height))
        Ui::showPopupBelow(g_bar, x, y, height);
    else
        Ui::showPopupAtPointer(g_bar);
}

} // namespace

void BarHost::show(const std::vector<std::string>& words) {
    if (Typing::showInPanel(words))
        return;
    createBar();
    Ui::clear(g_words);
    for (size_t i = 0; i < words.size(); i++) {
        GtkWidget* item = gtk_button_new();
        gtk_widget_set_can_focus(item, FALSE);
        GtkWidget* line = Ui::row(6);
        Ui::add(line, Ui::label(words[i], NULL, false));
        Ui::add(line, Ui::label(i == 0 && vSuggestTabAccepts ? "Tab" : "Alt+" + std::to_string(i + 1), "key", false));
        gtk_container_add(GTK_CONTAINER(item), line);
        Ui::setStyle(item, "item", true);
        Ui::describe(item, words[i]);
        int slot = (int)i;
        Ui::on(item, "clicked", [slot]() { Ui::later([slot]() { Typing::acceptSuggestion(slot); }); });
        Ui::add(g_words, item);
    }
    if (!gtk_widget_get_visible(g_bar))
        setOpacity(false);
    placeBar();
}

void BarHost::hideCandidates() {
    Typing::hideInPanel();
    if (!g_bar)
        return;
    stopHover();
    gtk_widget_hide(g_bar);
}

namespace {

std::string learnedFile() {
    return Storage::dataFolder() + "/learned.txt";
}

void prepareFolders() {
    std::string readme = Storage::subFolder("Dictionaries") + "/README.txt";
    if (!Storage::exists(readme))
        Storage::writeFile(readme, Storage::resourceText("dictionaries-readme.txt"));
}

void loadDictionaries() {
    g_engine->clear(vsuggest::Target::Base);
    g_engine->clear(vsuggest::Target::User);
    //shipped inside the program: a small list with real word counts, then the words of the Vietnamese Wiktionary
    g_engine->loadText(Storage::resourceText("vi-base.txt"), vsuggest::Target::Base);
    g_engine->loadText(Storage::resourceText("vi-wiktionary.txt"), vsuggest::Target::Base);
    //the user's own, in alphabetical order
    std::string folder = Storage::subFolder("Dictionaries");
    std::vector<std::string> names;
    GDir* dir = g_dir_open(folder.c_str(), 0, NULL);
    if (dir) {
        while (const gchar* name = g_dir_read_name(dir)) {
            if (g_str_has_suffix(name, ".txt") && g_ascii_strcasecmp(name, "README.txt") != 0)
                names.push_back(name);
        }
        g_dir_close(dir);
    }
    std::sort(names.begin(), names.end());
    for (const std::string& name : names)
        g_engine->loadText(Storage::readFile(folder + "/" + name), vsuggest::Target::Base);
    g_engine->loadText(Storage::readFile(learnedFile()), vsuggest::Target::User);
}

//The name of the field that got the keyboard, through the accessibility of the program: "Mã OTP", "CVV"... are secrets that are not
//typed into a password field
void focusChanged(AtspiEvent* event, void*) {
    if (event->detail1) {
        bool secret = false;
        if (atspi_accessible_get_process_id(event->source, NULL) != (guint)getpid()) {
            gchar* texts[] = {atspi_accessible_get_name(event->source, NULL), atspi_accessible_get_description(event->source, NULL)};
            for (gchar* text : texts) {
                secret = secret || (text && vsuggest::namesASecret(text));
                g_free(text);
            }
        }
        if (secret != g_fieldSecret) {
            g_fieldSecret = secret;
            Suggestion::applySettings();
        }
    }
    g_boxed_free(ATSPI_TYPE_EVENT, event);
}

void listenToFocus(bool on) {
    static AtspiEventListener* listener = NULL;
    if (on == g_listening)
        return;
    if (on && !listener) {
        if (atspi_init() > 1)
            return;
        atspi_set_timeout(300, 1000); //a busy program does not hold typing back
        listener = atspi_event_listener_new(focusChanged, NULL, NULL);
    }
    if (on)
        on = atspi_event_listener_register(listener, "object:state-changed:focused", NULL);
    else
        atspi_event_listener_deregister(listener, "object:state-changed:focused", NULL);
    g_listening = on;
}

void postRefresh() {
    if (g_refreshPosted)
        return;
    g_refreshPosted = true;
    //the suggestions are worked out after the key has been let through, so typing is never held up by them
    Ui::later([]() {
        g_refreshPosted = false;
        if (g_started)
            g_session->refresh();
    });
}

} // namespace

namespace Suggestion {

void start() {
    if (g_started)
        return;
    g_started = true;
    vSuggestTransparency = appearance::clampTransparency(vSuggestTransparency);
    vSuggestHoverTransparency = appearance::clampHoverTransparency(vSuggestHoverTransparency, vSuggestTransparency);
    g_excludedApps = Settings::has(kExcludedAppsSetting) ? vsuggest::appexclusions::parse(Settings::getText(kExcludedAppsSetting)) : defaultExcludedApps();
    g_engine.reset(new vsuggest::Engine());
    g_session.reset(new vsuggest::Session(*g_engine, g_host));
    prepareFolders();
    loadDictionaries();
    applySettings();
}

void stop() {
    if (!g_started)
        return;
    saveLearning();
    listenToFocus(false);
    g_host.hideCandidates();
    g_started = false;
}

void applySettings() {
    if (!g_started)
        return;
    vsuggest::Settings settings;
    //Words and the Unicode table go together: only then does the typing engine know the word on screen. Where the bar cannot be
    //(terminals) abbreviations are replaced at once, as before.
    bool unicode = vCodeTable == 0;
    bool askAboutMacros = vUseMacro && vMacroConfirm && !g_appExcluded && unicode;
    settings.words = vSuggestEnabled && !g_appExcluded && unicode;
    g_featureOn = settings.words || askAboutMacros;
    settings.enabled = g_featureOn && !g_fieldSecret && !g_fieldPrivate;
    settings.nextWord = vSuggestNextWord != 0;
    settings.learn = vSuggestLearn != 0;
    settings.compounds = vSuggestCompounds != 0;
    g_session->setSettings(settings);
    vMacroNeedsConfirm = askAboutMacros;
    listenToFocus(vSuggestEnabled != 0);
    if (!settings.enabled)
        reset();
}

bool isActive() {
    return g_started && g_featureOn;
}

bool isShowing() {
    return g_started && g_session->isShowing();
}

void reset() {
    if (!g_started)
        return;
    g_session->reset();
    g_host.hideCandidates();
}

void keyProcessed(vsuggest::KeyKind kind, const std::string& word, const std::string& raw, const std::string& macro) {
    if (!g_started || !g_session->settings().enabled)
        return;
    g_session->keyProcessed(kind, word, raw, macro);
    postRefresh();
}

bool accept(int slot, const std::string& currentWord, std::string& text, size_t& eraseCount) {
    vsuggest::Acceptance acceptance;
    if (!g_started || slot < 0 || !g_session->accept((size_t)slot, currentWord, acceptance))
        return false;
    text = acceptance.text;
    eraseCount = acceptance.eraseCount;
    postRefresh();
    return true;
}

bool spaceAdjustmentPending() {
    return g_started && g_session->spaceAdjustmentPending();
}

int spaceAdjustment(unsigned int character) {
    return g_started ? g_session->spaceAdjustment(character) : 0;
}

void caretMoved() {
    if (isShowing() && g_bar && gtk_widget_get_visible(g_bar))
        placeBar();
}

void applicationActivated(const std::string& app) {
    if (!g_started)
        return;
    g_appExcluded = isExcluded(app);
    g_fieldSecret = false;
    reset();
    applySettings();
    saveLearning();
}

void setFieldPrivate(bool isPrivate) {
    if (isPrivate == g_fieldPrivate)
        return;
    g_fieldPrivate = isPrivate;
    applySettings();
}

std::vector<std::string> excludedApps() {
    return g_excludedApps;
}

std::vector<std::string> defaultExcludedApps() {
    return std::vector<std::string>(std::begin(kDefaultExcludedApps), std::end(kDefaultExcludedApps));
}

void setExcludedApps(const std::vector<std::string>& names) {
    g_excludedApps = vsuggest::appexclusions::normalizeList(names);
    Settings::setText(kExcludedAppsSetting, vsuggest::appexclusions::serialize(g_excludedApps));
    applicationActivated(Typing::currentApp());
}

bool isExcluded(const std::string& app) {
    return vSuggestExclusionsEnabled && vsuggest::appexclusions::contains(g_excludedApps, app);
}

void setTransparency(int percent) {
    APP_SET_DATA(vSuggestTransparency, appearance::clampTransparency(percent));
    APP_SET_DATA(vSuggestHoverTransparency, appearance::hoverAfterTransparencyChange(
        appearance::clampHoverTransparency(vSuggestHoverTransparency, 0), vSuggestTransparency));
    if (g_bar)
        setOpacity(false);
}

void setHoverTransparency(int percent) {
    APP_SET_DATA(vSuggestHoverTransparency, appearance::clampHoverTransparency(percent, vSuggestTransparency));
    if (g_bar)
        setOpacity(true);
}

void preview() {
    if (isShowing())
        return;
    g_host.show({"tiếng Việt", "VOpenKey", "gõ nhanh"});
    static guint timer = 0;
    if (timer)
        g_source_remove(timer);
    timer = g_timeout_add(4000, [](gpointer) -> gboolean {
        timer = 0;
        if (!isShowing())
            g_host.hideCandidates();
        return G_SOURCE_REMOVE;
    }, NULL);
}

void saveLearning() {
    if (g_started && g_engine->hasUnsavedLearning())
        Storage::writeFile(learnedFile(), g_engine->serializeUser());
}

void reloadDictionaries() {
    if (!g_started)
        return;
    saveLearning();
    reset();
    prepareFolders();
    loadDictionaries();
}

void forgetLearnedWords() {
    unlink(learnedFile().c_str());
    if (!g_started)
        return;
    g_engine->clear(vsuggest::Target::User);
    reset();
}

void openDictionaryFolder() {
    prepareFolders();
    App::openUri(Storage::subFolder("Dictionaries"));
}

} // namespace Suggestion
