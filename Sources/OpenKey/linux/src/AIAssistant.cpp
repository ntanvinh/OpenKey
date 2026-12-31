//
//  AIAssistant.cpp
//  VOpenKey AI, Linux
//
#include "AIAssistant.h"
#include "AIAgentRunner.h"
#include "AIClient.h"
#include "AIKeyStore.h"
#include "AISettings.h"
#include "AIText.h"
#include "App.h"
#include "CaseBar.h"
#include "PictureFile.h"
#include "Ui.h"
#include <time.h>

namespace {

enum State { Idle, Generating, Done, Failed };
const char kFavoriteGroup[] = "user.favorites";

GtkWidget* g_window = NULL;
GtkWidget *g_provider, *g_model, *g_agentModel, *g_effort, *g_context, *g_input;
GtkWidget *g_presetArea, *g_sizeCombo, *g_image, *g_ask, *g_status, *g_faster;
GtkWidget *g_outputScroll, *g_output, *g_pictureArea, *g_pictureView, *g_savePicture, *g_reveal, *g_previous, *g_continue, *g_insert, *g_copy;
GtkWidget* g_tabs = NULL;                //of the conversions

State g_state = Idle;
bool g_filling = false;                  //the controls are being filled: that is not a choice of the user
bool g_hintShown = false;
AIClient::Request g_request, g_modelsRequest;
bool g_imageRequest = false, g_poemRequest = false;
std::string g_result, g_previousResult, g_slowLevelName;
time_t g_started = 0;
guint g_timer = 0;
std::vector<size_t> g_providerRows;
std::vector<std::string> g_agentModelValues, g_effortValues;

vpreset::Presets g_presets;
struct PresetButton {
    vpreset::Preset preset;
    GtkWidget* button;
};
std::vector<PresetButton> g_presetButtons;
std::string g_activePreset;              //the id of the one that the next "Tạo" applies
std::vector<int> g_sizeRows;             //index of imageSizes, -1 "Tự chọn", -2 the title of a group
int g_chosenSize = -1, g_requestedSize = -1;

GdkPixbuf* g_picture = NULL;
std::string g_picturePath, g_fittedPath;

void ask();
void stop();

const vai::Provider& chosenProvider() {
    int row = gtk_combo_box_get_active(GTK_COMBO_BOX(g_provider));
    return row >= 0 && (size_t)row < g_providerRows.size() ? vai::providers()[g_providerRows[(size_t)row]] : AISettings::provider();
}

void setStatus(const std::string& text) {
    g_hintShown = false;
    Ui::setStatus(g_status, text, g_state == Failed ? "error" : NULL);
}

//the window asks for a text: the line is taken back when the user types one
void setHint(const std::string& text) {
    setStatus(text);
    g_hintShown = true;
}

bool hasText() {
    return Ui::textOf(g_input).find_first_not_of(" \t\r\n") != std::string::npos;
}

bool isFastEffort(const std::string& effort) {
    return effort == "none" || effort == "minimal" || effort == "low";
}

std::string nameOfEffort(const std::string& effort) {
    static const char* const names[][2] = {{"none", "Không suy nghĩ"}, {"minimal", "Tối thiểu"}, {"low", "Thấp"}, {"medium", "Trung bình"},
                                           {"high", "Cao"}, {"xhigh", "Rất cao"}, {"max", "Tối đa"}, {"ultra", "Siêu cao"}};
    for (const auto& name : names) {
        if (effort == name[0])
            return name[1];
    }
    return effort;
}

// --- the services -------------------------------------------------------------------------------------------------------

void fillProviders() {
    const std::vector<vai::Provider>& all = vai::providers();
    std::string current = AISettings::providerId();
    std::vector<std::string> names;
    int select = 0;
    g_providerRows.clear();
    for (size_t i = 0; i < all.size(); i++) {
        bool ready = AISettings::isReady(all[i]);
        if (vai::agent::find(all[i].id) && !ready && all[i].id != current)
            continue; //a program that is not on this computer
        if (all[i].id == current)
            select = (int)names.size();
        g_providerRows.push_back(i);
        names.push_back(AIText::displayName(all[i]) + (ready ? "" : " - chưa cài đặt"));
    }
    g_filling = true;
    Ui::fillCombo(g_provider, names, select);
    g_filling = false;
}

//the model of a service is a line of text; that of a program of the computer is chosen here, with its thinking level
void showModel() {
    const vai::Provider& provider = chosenProvider();
    const vai::agent::Agent* agent = vai::agent::find(provider.id);
    gtk_widget_set_visible(g_model, agent == NULL);
    gtk_widget_set_visible(g_agentModel, agent != NULL);
    gtk_widget_set_visible(g_effort, agent != NULL);
    if (!agent) {
        std::string model = AISettings::modelFor(provider);
        Ui::setText(g_model, model.empty() ? "chưa chọn model" : model);
        return;
    }
    std::vector<vai::agent::Model> models = AIAgentRunner::knownModels(*agent);
    std::string saved = AISettings::modelFor(provider);
    g_agentModelValues.assign(1, "");
    std::vector<std::string> names(1, "Tự chọn (model nhẹ)");
    int select = 0;
    for (const vai::agent::Model& model : models) {
        g_agentModelValues.push_back(model.id);
        names.push_back(model.name.empty() ? model.id : model.name);
        if (model.id == saved)
            select = (int)names.size() - 1;
    }
    if (!saved.empty() && select == 0) {
        g_agentModelValues.push_back(saved);
        names.push_back(saved);
        select = (int)names.size() - 1;
    }
    g_filling = true;
    Ui::fillCombo(g_agentModel, names, select);

    std::string model = vai::agent::modelToPass(*agent, saved, models);
    const vai::agent::Model* known = model.empty() ? NULL : vai::agent::findModel(models, model);
    std::vector<std::string> levels = known && !known->efforts.empty() ? known->efforts : vai::agent::commonEfforts();
    g_effortValues = {"", vai::agent::kEffortProgramDefault};
    names = {"Tự động (nhanh)", "Mặc định CLI"};
    select = 0;
    std::string savedEffort = AISettings::effortFor(provider);
    for (const std::string& level : levels) {
        g_effortValues.push_back(level);
        names.push_back(nameOfEffort(level));
    }
    for (size_t i = 0; i < g_effortValues.size(); i++) {
        if (g_effortValues[i] == savedEffort)
            select = (int)i;
    }
    Ui::fillCombo(g_effort, names, select);
    g_filling = false;

    vai::Config config;
    std::string reason;
    if (models.empty() && !g_modelsRequest && AISettings::configurationFor(provider, false, config, reason)) {
        AIClient::Callbacks callbacks;
        callbacks.models = [](const std::vector<std::string>& names, const std::string&) {
            g_modelsRequest.reset();
            if (!names.empty())
                showModel();
        };
        g_modelsRequest = AIClient::listModels(config, callbacks, reason);
    }
}

// --- the state of the window --------------------------------------------------------------------------------------------

void updatePresetButtons() {
    bool enabled = hasText() && g_state != Generating;
    g_filling = true;
    for (const PresetButton& one : g_presetButtons) {
        gtk_widget_set_sensitive(one.button, enabled);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(one.button), one.preset.id == g_activePreset);
    }
    g_filling = false;
}

void updateButtons() {
    bool generating = g_state == Generating, text = !g_result.empty() && !g_picture;
    gtk_button_set_label(GTK_BUTTON(g_ask), generating ? "Dừng (Esc)" : text ? "Tạo lại (Ctrl+Enter)" : "Tạo (Ctrl+Enter)");
    gtk_text_view_set_editable(GTK_TEXT_VIEW(g_output), g_state == Done && text);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(g_output), g_state == Done && text);
    gtk_widget_set_visible(g_continue, !generating && text);
    gtk_widget_set_visible(g_previous, !generating && !g_picture && !g_previousResult.empty());
    gtk_widget_set_visible(g_outputScroll, !g_picture);
    gtk_widget_set_visible(g_pictureArea, g_picture != NULL);
    gtk_widget_set_visible(g_savePicture, g_picture != NULL);
    gtk_widget_set_visible(g_reveal, g_picture != NULL);
    gtk_widget_set_sensitive(g_insert, (text || g_picture) && !generating);
    gtk_widget_set_sensitive(g_copy, (text || g_picture) && !generating);
    gtk_widget_set_sensitive(g_provider, !generating);
    gtk_widget_set_sensitive(g_agentModel, !generating);
    gtk_widget_set_sensitive(g_effort, !generating);
    //only Codex makes pictures, and the menu of the sizes goes with the button
    bool canImage = !generating && AISettings::canMakeImages(chosenProvider());
    gtk_widget_set_sensitive(g_image, canImage);
    gtk_widget_set_sensitive(g_sizeCombo, canImage);
    updatePresetButtons();
}

void showOutput(const std::string& text) {
    g_filling = true;
    Ui::setText(g_output, text);
    g_filling = false;
}

void forgetPicture() {
    if (g_picture)
        g_object_unref(g_picture);
    g_picture = NULL;
    PictureFile::deleteFitted(g_fittedPath);
    g_fittedPath.clear();
    g_picturePath.clear();
    g_imageRequest = false;
}

void stopRequest() {
    AIClient::cancel(g_request);
    g_slowLevelName.clear();
    gtk_widget_hide(g_faster);
    if (g_timer)
        g_source_remove(g_timer);
    g_timer = 0;
}

void showFailure(const std::string& message) {
    g_state = Failed;
    setStatus(message);
    updateButtons();
}

gboolean tickSeconds(gpointer) {
    int seconds = (int)(time(NULL) - g_started);
    if (g_imageRequest) {
        setStatus(seconds < 2 ? "Đang tạo ảnh..." : "Đang tạo ảnh... " + std::to_string(seconds) + " giây (thường 20 đến 40 giây)");
        return G_SOURCE_CONTINUE;
    }
    std::string text = seconds < 2 ? "Đang tạo..." : "Đang tạo... " + std::to_string(seconds) + " giây";
    if (!g_slowLevelName.empty() && seconds >= 8) {
        text += " · Mức \"" + g_slowLevelName + "\" suy nghĩ kỹ nên chậm hơn mức Thấp.";
        gtk_widget_show(g_faster);
    }
    setStatus(text);
    return G_SOURCE_CONTINUE;
}

void begin(bool image) {
    g_started = time(NULL);
    g_imageRequest = image;
    g_state = Generating;
    g_timer = g_timeout_add(1000, tickSeconds, NULL);
    updateButtons();
}

// --- asking -------------------------------------------------------------------------------------------------------------

const vpreset::Preset* activePreset() {
    for (const PresetButton& one : g_presetButtons) {
        if (one.preset.id == g_activePreset)
            return &one.preset;
    }
    return NULL;
}

void ask() {
    if (g_state == Generating)
        return;
    const vpreset::Preset* preset = activePreset();
    if (!hasText()) {
        setHint(preset ? "Hãy nhập hoặc dán đoạn văn cần chuyển đổi trước." : "Hãy gõ yêu cầu trước, ví dụ \"Viết email xin nghỉ phép\".");
        gtk_widget_grab_focus(g_input);
        return;
    }
    const vai::Provider& provider = chosenProvider();
    AISettings::setProviderId(provider.id);
    vai::Config config;
    std::string reason;
    if (!AISettings::configurationFor(provider, true, config, reason)) {
        showFailure(reason);
        return;
    }
    if (!g_picture && !g_result.empty())
        g_previousResult = g_result;
    g_result.clear();
    showOutput("");
    forgetPicture();
    //a conversion that was chosen goes in front of the text; it is not written in the box, the button that is down says which one it is
    std::string request = Ui::textOf(g_input);
    g_poemRequest = preset && preset->poem;
    if (preset)
        request = vpreset::buildPrompt(g_presets, *preset, request);
    AIClient::Callbacks callbacks;
    callbacks.text = [](const std::string& piece) {
        g_result += piece;
        g_filling = true;
        GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_output));
        GtkTextIter end;
        gtk_text_buffer_get_end_iter(buffer, &end);
        gtk_text_buffer_insert(buffer, &end, piece.c_str(), (gint)piece.size());
        g_filling = false;
        GtkAdjustment* place = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(g_outputScroll));
        gtk_adjustment_set_value(place, gtk_adjustment_get_upper(place));
    };
    callbacks.done = [](const vai::Error& error, const std::string& message) {
        stopRequest();
        if (!error.ok()) {
            showFailure(message); //what came before the error stays readable
            return;
        }
        g_state = Done;
        //the rhymes and the number of syllables of a poem are the AI's word: the window does not count them
        setStatus(g_poemRequest ? "Xong. Số tiếng và vần của thơ chưa được kiểm tra, hãy đọc lại. Ctrl+Shift+Enter để chèn, Ctrl+Shift+C để sao chép và đóng."
                                : "Xong. Ctrl+Shift+Enter để chèn vào chỗ đang gõ, Ctrl+Shift+C để sao chép và đóng.");
        updateButtons();
    };
    g_request = AIClient::generate(config, request, callbacks, reason);
    if (!g_request) {
        showFailure(reason);
        return;
    }
    g_slowLevelName.clear();
    if (const vai::agent::Agent* agent = vai::agent::find(provider.id)) {
        std::vector<vai::agent::Model> models = AIAgentRunner::knownModels(*agent);
        std::string saved = AISettings::effortFor(provider), model, effort;
        vai::agent::resolve(*agent, AISettings::modelFor(provider), saved, models, model, effort);
        if (saved == vai::agent::kEffortProgramDefault) {
            const vai::agent::Model* known = model.empty() ? NULL : vai::agent::findModel(models, model);
            effort = known && !known->defaultEffort.empty() ? known->defaultEffort : "medium";
        }
        if (!effort.empty() && !isFastEffort(effort))
            g_slowLevelName = nameOfEffort(effort);
    }
    begin(false);
    setStatus("Đang tạo...");
}

void showPicture(const std::string& path) {
    //a size was chosen: the picture is cut to exactly that many pixels (the AI draws at sizes of its own), and the cut picture is what is shown,
    //copied and saved. When it cannot be cut the picture of the AI is kept, and the window says so.
    const vpreset::ImageSize* size = g_requestedSize >= 0 ? &g_presets.imageSizes[(size_t)g_requestedSize] : NULL;
    if (size)
        g_fittedPath = PictureFile::fitToSize(path, size->width, size->height);
    g_picturePath = g_fittedPath.empty() ? path : g_fittedPath;
    g_picture = PictureFile::load(g_picturePath);
    if (!g_picture) {
        vai::Config config;
        config.provider = chosenProvider();
        showFailure(AIText::forError(vai::Error(vai::ErrorCode::BadPicture, path.substr(path.find_last_of('/') + 1)), config));
        return;
    }
    g_state = Done;
    setStatus(std::string(!g_fittedPath.empty() ? "Xong · " + vpreset::imageSizeLabel(*size) + ". "
                          : size ? "Xong. Không cắt được ảnh đúng kích thước nên giữ ảnh của AI. " : "Xong. ") +
              "Ctrl+Shift+Enter để sao chép ảnh rồi quay lại chỗ đang gõ, bấm vào ảnh để xem lớn. " +
              (!g_fittedPath.empty() ? "Codex lưu ảnh gốc, chưa cắt, ở " : "Codex lưu ảnh ở ") + path);
    updateButtons();
    gtk_widget_queue_draw(g_pictureView);
}

void askForImage() {
    if (g_state == Generating)
        return;
    if (!hasText()) {
        setHint("Hãy mô tả bức ảnh bạn muốn trước.");
        gtk_widget_grab_focus(g_input);
        return;
    }
    const vai::Provider& provider = chosenProvider();
    if (!AISettings::canMakeImages(provider)) {
        showFailure("Chỉ tạo được ảnh khi dùng Codex CLI. Chọn Codex CLI ở ô dịch vụ phía trên (và cài đặt chương trình trong Cài đặt AI).");
        return;
    }
    g_activePreset.clear(); //a picture is made from the description in the box, not from a conversion
    g_requestedSize = g_chosenSize;
    const vpreset::ImageSize* size = g_requestedSize >= 0 ? &g_presets.imageSizes[(size_t)g_requestedSize] : NULL;
    AISettings::setProviderId(provider.id);
    vai::Config config;
    std::string reason;
    if (!AISettings::configurationFor(provider, false, config, reason)) {
        showFailure(reason);
        return;
    }
    g_result.clear();
    g_previousResult.clear();
    showOutput("");
    forgetPicture();
    std::string request = vai::agent::imagePromptForRequest(vpreset::buildImageRequest(g_presets, size, Ui::textOf(g_input)), AISettings::imagePrompt());
    AIClient::Callbacks callbacks;
    callbacks.picture = [](const std::string& path, const std::string& message) {
        stopRequest();
        g_imageRequest = false;
        if (path.empty())
            showFailure(message);
        else
            showPicture(path);
    };
    g_request = AIClient::generateImage(config, request, callbacks, reason);
    if (!g_request) {
        showFailure(reason);
        return;
    }
    begin(true);
    setStatus(size ? "Đang tạo ảnh " + vpreset::imageSizeLabel(*size) + "..." : "Đang tạo ảnh...");
}

void stop() {
    if (g_state != Generating)
        return;
    g_imageRequest = false;
    stopRequest();
    g_state = g_result.empty() ? Idle : Done;
    setStatus(g_result.empty() ? "Đã dừng." : "Đã dừng. Phần đã viết được giữ lại.");
    updateButtons();
}

void hide() {
    gtk_widget_hide(g_window);
    stopRequest();
    AIClient::cancel(g_modelsRequest);
    g_state = Idle;
    g_activePreset.clear();
    g_result.clear();
    g_previousResult.clear();
    forgetPicture();
    Ui::setText(g_input, ""); //nothing typed or received is kept
    showOutput("");
}

void insertResult() {
    if (g_state == Generating || (g_result.empty() && !g_picture))
        return;
    std::string text = g_result;
    if (g_picture) {
        gtk_clipboard_set_image(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), g_picture);
        text.clear();
    }
    hide();
    Front::insertText(text);
}

void copyAndClose() {
    if (g_state == Generating || (g_result.empty() && !g_picture))
        return;
    if (g_picture)
        gtk_clipboard_set_image(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), g_picture);
    else
        Ui::setClipboardText(g_result);
    hide();
}

void savePicture() {
    std::string saved = PictureFile::saveCopy(g_picturePath);
    setStatus(saved.empty() ? "Không lưu được ảnh vào thư mục Downloads." : "Đã lưu vào " + saved);
}

void continueEditing() {
    if (g_state == Generating || g_picture || g_result.empty())
        return;
    Ui::setText(g_input, g_result);
    gtk_widget_grab_focus(g_input);
    setStatus("Đã đưa kết quả lên ô yêu cầu. Chọn kiểu chuyển đổi hoặc gõ yêu cầu tiếp theo.");
}

void restorePrevious() {
    if (g_state == Generating || g_previousResult.empty())
        return;
    g_result.swap(g_previousResult);
    forgetPicture();
    showOutput(g_result);
    g_state = Done;
    setStatus("Đã khôi phục bản trước.");
    updateButtons();
}

void askAgainFaster() {
    AISettings::setEffort(chosenProvider(), "");
    stopRequest();
    g_state = g_result.empty() ? Idle : Done;
    showModel();
    ask();
}

// --- the conversions ----------------------------------------------------------------------------------------------------

void buildPresets();

void applyPreset(const std::string& id) {
    if (g_state == Generating)
        return;
    g_activePreset = id;
    updatePresetButtons();
    gtk_widget_grab_focus(g_input); //the button is about to be turned off while the answer comes, and Esc must still stop it
    ask();
}

void togglePin(const std::string& id, const std::string& title) {
    vpreset::UserPresets& user = AIPresetManager::presets(g_presets);
    bool wasPinned = user.isPinned(id);
    if (!(wasPinned ? user.unpin(id) : user.pin(id)))
        return;
    bool saved = AIPresetManager::save();
    buildPresets();
    if (g_state != Generating) //the line is for the progress then
        setStatus(!saved ? "Không ghi được file ghim vào thư mục dữ liệu của VOpenKey AI."
                  : wasPinned ? "Đã bỏ ghim \"" + title + "\"." : "Đã ghim \"" + title + "\" vào thẻ Yêu thích.");
}

void showPresetMenu(const vpreset::Preset& preset, GtkWidget* button, const GdkEvent* event) {
    const vpreset::UserPresets& user = AIPresetManager::presets(g_presets);
    bool pinned = user.isPinned(preset.id), possible = pinned || user.canPinMore();
    GtkWidget* menu = gtk_menu_new();
    gtk_menu_attach_to_widget(GTK_MENU(menu), button, NULL);
    GtkWidget* item = gtk_menu_item_new_with_label(pinned ? "Bỏ ghim" : possible ? "Ghim vào Yêu thích" : "Ghim vào Yêu thích (đã đủ 10 kiểu)");
    gtk_widget_set_sensitive(item, possible);
    std::string id = preset.id, title = preset.title;
    Ui::on(item, "activate", [id, title]() { Ui::later([id, title]() { togglePin(id, title); }); }); //the button goes with the menu
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    gtk_widget_show_all(menu);
    if (event)
        gtk_menu_popup_at_pointer(GTK_MENU(menu), event);
    else
        gtk_menu_popup_at_widget(GTK_MENU(menu), button, GDK_GRAVITY_SOUTH_WEST, GDK_GRAVITY_NORTH_WEST, NULL);
}

GtkWidget* presetButton(const vpreset::Preset& preset) {
    GtkWidget* button = gtk_toggle_button_new_with_label(preset.title.c_str());
    gtk_label_set_ellipsize(GTK_LABEL(gtk_bin_get_child(GTK_BIN(button))), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(gtk_bin_get_child(GTK_BIN(button))), 28);
    Ui::setStyle(button, "chip", true);
    gtk_widget_set_tooltip_text(button, preset.summary.empty() ? preset.title.c_str() : preset.summary.c_str());
    std::string id = preset.id;
    Ui::on(button, "toggled", [id]() {
        if (!g_filling)
            applyPreset(id);
    });
    //a button that is off gets no click: its place in the row does
    GtkWidget* place = gtk_event_box_new();
    gtk_event_box_set_above_child(GTK_EVENT_BOX(place), FALSE);
    gtk_container_add(GTK_CONTAINER(place), button);
    vpreset::Preset* copy = new vpreset::Preset(preset);
    for (GtkWidget* widget : {button, place}) {
        g_signal_connect(widget, "button-press-event", G_CALLBACK(+[](GtkWidget* widget, GdkEventButton* event, gpointer data) -> gboolean {
            if (event->button != GDK_BUTTON_SECONDARY)
                return FALSE;
            showPresetMenu(*(vpreset::Preset*)data, widget, (GdkEvent*)event);
            return TRUE;
        }), copy);
    }
    g_signal_connect(button, "popup-menu", G_CALLBACK(+[](GtkWidget* widget, gpointer data) -> gboolean {
        showPresetMenu(*(vpreset::Preset*)data, widget, NULL);
        return TRUE;
    }), copy);
    Ui::on(place, "destroy", [copy]() { delete copy; });
    PresetButton one = {preset, button};
    g_presetButtons.push_back(one);
    return place;
}

//Called again when the user pinned, wrote, changed or deleted something; the tab that was open stays open
void buildPresets() {
    std::string open;
    if (g_tabs && gtk_stack_get_visible_child_name(GTK_STACK(g_tabs)))
        open = gtk_stack_get_visible_child_name(GTK_STACK(g_tabs));
    g_presetButtons.clear();
    Ui::clear(g_presetArea);
    g_tabs = NULL;
    if (g_presets.list.empty())
        return;
    std::vector<vpreset::Group> groups = g_presets.groups;
    std::vector<vpreset::Preset> presets = g_presets.list;
    vpreset::UserPresets& user = AIPresetManager::presets(g_presets);
    for (const std::string& id : user.favorites()) {
        const vpreset::UserPreset* own = user.find(id);
        const vpreset::Preset* ready = vpreset::find(g_presets, id);
        vpreset::Preset preset = ready ? *ready : vpreset::Preset();
        if (own) {
            if (!own->usable())
                continue; //still being written
            preset.id = own->id;
            preset.title = own->title;
            preset.summary = own->summary;
            preset.instruction = own->instruction;
            preset.poem = false;
        }
        preset.group = kFavoriteGroup;
        presets.push_back(preset);
    }
    if (presets.size() > g_presets.list.size()) {
        vpreset::Group favorite;
        favorite.id = kFavoriteGroup;
        favorite.title = "Yêu thích";
        groups.insert(groups.begin(), favorite);
    }
    GtkWidget* top = Ui::add(g_presetArea, Ui::row(8));
    Ui::add(top, Ui::label("Chuyển đổi nhanh:", NULL, false));
    g_tabs = gtk_stack_new();
    gtk_stack_set_vhomogeneous(GTK_STACK(g_tabs), FALSE);
    GtkWidget* switcher = Ui::add(top, gtk_stack_switcher_new());
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(switcher), GTK_STACK(g_tabs));
    gtk_box_pack_end(GTK_BOX(top), Ui::button("Tuỳ chỉnh...", []() { AIPresetManager::show(g_window, g_presets, []() { buildPresets(); }); }), FALSE, FALSE, 0);
    Ui::add(g_presetArea, g_tabs);
    for (const vpreset::Group& group : groups) {
        GtkWidget* flow = gtk_flow_box_new();
        gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(flow), GTK_SELECTION_NONE);
        gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(flow), 12);
        gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(flow), 2);
        for (const vpreset::Preset& preset : presets) {
            if (preset.group != group.id)
                continue;
            GtkWidget* child = gtk_flow_box_child_new();
            gtk_widget_set_can_focus(child, FALSE);
            gtk_widget_set_halign(child, GTK_ALIGN_START);
            gtk_container_add(GTK_CONTAINER(child), presetButton(preset));
            gtk_container_add(GTK_CONTAINER(flow), child);
        }
        gtk_stack_add_titled(GTK_STACK(g_tabs), flow, group.id.c_str(), group.title.c_str());
    }
    gtk_widget_show_all(g_presetArea);
    if (!open.empty() && gtk_stack_get_child_by_name(GTK_STACK(g_tabs), open.c_str()))
        gtk_stack_set_visible_child_name(GTK_STACK(g_tabs), open.c_str());
    if (!activePreset())
        g_activePreset.clear();
    updatePresetButtons();
}

void buildSizeMenu() {
    std::vector<std::string> names(1, "Tự chọn");
    g_sizeRows.assign(1, -1);
    for (const vpreset::Group& group : g_presets.imageGroups) {
        bool titled = false;
        for (size_t i = 0; i < g_presets.imageSizes.size(); i++) {
            if (g_presets.imageSizes[i].group != group.id)
                continue;
            if (!titled) {
                names.push_back("— " + group.title + " —");
                g_sizeRows.push_back(-2);
                titled = true;
            }
            names.push_back(vpreset::imageSizeLabel(g_presets.imageSizes[i]));
            g_sizeRows.push_back((int)i);
        }
    }
    Ui::fillCombo(g_sizeCombo, names, 0);
}

//the title of a group is not a choice: the choice goes back
void chooseSize() {
    int row = gtk_combo_box_get_active(GTK_COMBO_BOX(g_sizeCombo));
    if (row < 0)
        return;
    if (g_sizeRows[(size_t)row] == -2) {
        for (size_t i = 0; i < g_sizeRows.size(); i++) {
            if (g_sizeRows[i] == g_chosenSize)
                gtk_combo_box_set_active(GTK_COMBO_BOX(g_sizeCombo), (int)i);
        }
        return;
    }
    g_chosenSize = g_sizeRows[(size_t)row];
}

// --- the window ---------------------------------------------------------------------------------------------------------

gboolean keyPressed(GtkWidget*, GdkEventKey* event, gpointer) {
    guint modifiers = event->state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_MOD1_MASK);
    bool enter = event->keyval == GDK_KEY_Return || event->keyval == GDK_KEY_KP_Enter || event->keyval == GDK_KEY_ISO_Enter;
    if (event->keyval == GDK_KEY_Escape) { //stops what is going on, otherwise closes
        if (g_state == Generating) stop(); else hide();
    } else if (enter && modifiers == GDK_CONTROL_MASK) {
        ask();
    } else if (enter && modifiers == (GDK_CONTROL_MASK | GDK_MOD1_MASK)) {
        askForImage();
    } else if (enter && modifiers == (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) {
        insertResult();
    } else if (modifiers == (GDK_CONTROL_MASK | GDK_SHIFT_MASK) && (event->keyval == GDK_KEY_C || event->keyval == GDK_KEY_c)) {
        copyAndClose();
    } else {
        return FALSE;
    }
    return TRUE;
}

gboolean drawPicture(GtkWidget* view, cairo_t* cairo, gpointer) {
    if (!g_picture)
        return FALSE;
    int width = gtk_widget_get_allocated_width(view), height = gtk_widget_get_allocated_height(view);
    double scale = std::min(1.0, std::min((double)width / gdk_pixbuf_get_width(g_picture), (double)height / gdk_pixbuf_get_height(g_picture)));
    cairo_translate(cairo, (width - gdk_pixbuf_get_width(g_picture) * scale) / 2, (height - gdk_pixbuf_get_height(g_picture) * scale) / 2);
    cairo_scale(cairo, scale, scale);
    gdk_cairo_set_source_pixbuf(cairo, g_picture, 0, 0);
    cairo_paint(cairo);
    return TRUE;
}

void build() {
    g_window = Ui::window("Trợ lý AI - VOpenKey AI", 720, 720);
    gtk_window_set_keep_above(GTK_WINDOW(g_window), TRUE);
    g_signal_handlers_disconnect_by_func(g_window, (gpointer)gtk_widget_hide_on_delete, NULL);
    g_signal_connect(g_window, "delete-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer) -> gboolean { hide(); return TRUE; }), NULL);
    g_signal_connect(g_window, "key-press-event", G_CALLBACK(keyPressed), NULL);
    GtkWidget* all = Ui::column(8, 14);
    gtk_container_add(GTK_CONTAINER(g_window), all);

    GtkWidget* top = Ui::add(all, Ui::row(8));
    g_provider = Ui::add(top, Ui::combo({}, -1));
    Ui::describe(g_provider, "Dịch vụ AI");
    Ui::on(g_provider, "changed", []() {
        if (g_filling)
            return;
        AISettings::setProviderId(chosenProvider().id);
        AIClient::cancel(g_modelsRequest);
        showModel();
        if (g_state == Failed)
            g_state = Idle;
        setStatus("");
        updateButtons(); //only Codex makes pictures
    });
    g_model = Ui::add(top, Ui::label("", "hint", false), true);
    gtk_label_set_ellipsize(GTK_LABEL(g_model), PANGO_ELLIPSIZE_END);
    g_agentModel = Ui::add(top, Ui::combo({}, -1));
    Ui::describe(g_agentModel, "Model");
    Ui::on(g_agentModel, "changed", []() {
        int row = gtk_combo_box_get_active(GTK_COMBO_BOX(g_agentModel));
        if (g_filling || row < 0)
            return;
        AISettings::setModel(chosenProvider(), g_agentModelValues[(size_t)row]);
        Ui::later(showModel); //the levels belong to the model
    });
    g_effort = Ui::add(top, Ui::combo({}, -1));
    Ui::describe(g_effort, "Mức suy nghĩ");
    Ui::on(g_effort, "changed", []() {
        int row = gtk_combo_box_get_active(GTK_COMBO_BOX(g_effort));
        if (!g_filling && row >= 0)
            AISettings::setEffort(chosenProvider(), g_effortValues[(size_t)row]);
    });
    gtk_box_pack_end(GTK_BOX(top), Ui::button("Cài đặt AI...", AISettingsDialog::show), FALSE, FALSE, 0);

    g_context = Ui::add(all, Ui::label("", "hint"));
    GtkWidget* inputLabel = Ui::add(all, Ui::heading("Yêu cầu của bạn"));
    g_input = Ui::textView(true);
    Ui::linkLabel(inputLabel, g_input);
    Ui::add(all, Ui::scrolled(g_input, 110), true);
    g_signal_connect(gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_input)), "changed", G_CALLBACK(+[](GtkTextBuffer*, gpointer) {
        //the text is no longer the one the conversion was chosen for: what is typed now is a request of its own
        g_activePreset.clear();
        updatePresetButtons();
        if (g_hintShown && g_state == Idle)
            setStatus("");
    }), NULL);

    vpreset::parse(Storage::resourceText("ai-presets.json"), g_presets);
    g_presetArea = Ui::add(all, Ui::column(6));

    GtkWidget* actions = Ui::add(all, Ui::row(8));
    GtkWidget* sizeLabel = Ui::add(actions, Ui::label("Kích thước ảnh:", NULL, false));
    g_sizeCombo = Ui::add(actions, Ui::combo({}, -1));
    Ui::linkLabel(sizeLabel, g_sizeCombo);
    buildSizeMenu();
    Ui::on(g_sizeCombo, "changed", chooseSize);
    g_image = Ui::add(actions, Ui::button("Tạo ảnh (Ctrl+Alt+Enter)", askForImage));
    g_ask = Ui::button("Tạo (Ctrl+Enter)", []() {
        if (g_state == Generating) stop(); else ask();
    }, "suggested-action");
    gtk_box_pack_end(GTK_BOX(actions), g_ask, FALSE, FALSE, 0);

    GtkWidget* statusRow = Ui::add(all, Ui::row(8));
    g_status = Ui::add(statusRow, Ui::label("", "hint"), true);
    g_faster = Ui::add(statusRow, Ui::button("Hỏi lại ở mức Thấp", askAgainFaster));

    GtkWidget* outputRow = Ui::add(all, Ui::row(8));
    GtkWidget* outputLabel = Ui::add(outputRow, Ui::heading("Kết quả"), true);
    g_previous = Ui::add(outputRow, Ui::button("Bản trước", restorePrevious));
    g_continue = Ui::add(outputRow, Ui::button("Chỉnh tiếp", continueEditing));
    g_savePicture = Ui::add(outputRow, Ui::button("Lưu vào Downloads", savePicture));
    g_reveal = Ui::add(outputRow, Ui::button("Hiện file ảnh", []() { PictureFile::showInFolder(g_picturePath); }));
    g_output = Ui::textView(false);
    Ui::linkLabel(outputLabel, g_output);
    g_outputScroll = Ui::add(all, Ui::scrolled(g_output, 150), true);
    g_signal_connect(gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_output)), "changed", G_CALLBACK(+[](GtkTextBuffer*, gpointer) {
        if (!g_filling && g_state == Done && !g_picture) {
            g_result = Ui::textOf(g_output);
            updateButtons();
        }
    }), NULL);
    g_pictureArea = Ui::add(all, gtk_button_new(), true);
    g_pictureView = gtk_drawing_area_new();
    gtk_widget_set_size_request(g_pictureView, -1, 200);
    g_signal_connect(g_pictureView, "draw", G_CALLBACK(drawPicture), NULL);
    gtk_container_add(GTK_CONTAINER(g_pictureArea), g_pictureView);
    gtk_widget_show(g_pictureView);
    gtk_widget_set_no_show_all(g_pictureArea, TRUE); //it is in the place of the text: the window is not made to have room for both
    Ui::describe(g_pictureArea, "Ảnh đã tạo, bấm để xem lớn");
    Ui::on(g_pictureArea, "clicked", []() { App::openUri(g_picturePath); });

    GtkWidget* bottom = Ui::add(all, Ui::row(8));
    g_copy = Ui::button("Sao chép và đóng (Ctrl+Shift+C)", copyAndClose);
    g_insert = Ui::button("Chèn vào ứng dụng (Ctrl+Shift+Enter)", insertResult);
    gtk_box_pack_end(GTK_BOX(bottom), g_insert, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bottom), g_copy, FALSE, FALSE, 0);
    //a key was saved, or a program installed, while the window is open
    App::onChange([]() {
        if (gtk_widget_get_visible(g_window) && g_state != Generating) {
            fillProviders();
            showModel();
            updateButtons();
        }
    });
}

void open(const std::string& selection) {
    if (!g_window)
        build();
    AIKeyStore::refresh();
    stopRequest();
    g_state = Idle;
    g_activePreset.clear();
    g_result.clear();
    g_previousResult.clear();
    forgetPicture();
    showOutput("");
    fillProviders();
    buildPresets();
    if (!selection.empty()) {
        //a line of its own for the instruction, with the cursor in it
        Ui::setText(g_input, "\n" + selection);
        GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_input));
        GtkTextIter start;
        gtk_text_buffer_get_start_iter(buffer, &start);
        gtk_text_buffer_place_cursor(buffer, &start);
        Ui::setText(g_context, "Đang chọn " + std::to_string(g_utf8_strlen(selection.c_str(), -1)) +
                    " ký tự. Gõ yêu cầu ở dòng đầu, ví dụ \"Dịch sang tiếng Anh\", hoặc bấm một kiểu chuyển đổi. Câu trả lời sẽ thay chữ đã chọn.");
    } else {
        Ui::setText(g_input, "");
        Ui::setText(g_context, "Gõ điều bạn muốn viết, hoặc dán một đoạn văn rồi bấm một kiểu chuyển đổi. Câu trả lời sẽ được chèn vào chỗ bạn đang gõ.");
    }
    const vai::Provider& provider = AISettings::provider();
    if (!AISettings::isReady(provider)) {
        g_state = Failed;
        std::string name = AIText::displayName(provider);
        setStatus(provider.needsKey ? "Chưa có API key của " + name + ". Bấm \"Cài đặt AI...\" để nhập."
                                    : "Chưa cài đặt xong " + name + ". Bấm \"Cài đặt AI...\".");
    } else {
        setStatus("");
    }
    Ui::present(g_window);
    gtk_widget_hide(g_faster);
    showModel();
    updateButtons();
    gtk_widget_grab_focus(g_input);
}

} // namespace

namespace AIAssistant {

void toggle() {
    if (g_window && gtk_widget_get_visible(g_window)) {
        if (gtk_window_is_active(GTK_WINDOW(g_window)))
            hide();
        else
            Ui::present(g_window), showModel(), updateButtons(), gtk_widget_hide(g_faster);
        return;
    }
    Front::remember();
    if (vAICopySelection)
        CaseBar::withSelection(open);
    else
        open("");
}

} // namespace AIAssistant
