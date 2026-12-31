//
//  AISettingsDialog.cpp
//  VOpenKey AI, Linux
//
#include "AIAssistant.h"
#include "AIAgentRunner.h"
#include "AIClient.h"
#include "AIKeyStore.h"
#include "AISettings.h"
#include "AIText.h"
#include "App.h"
#include "LocalAI.h"
#include "Shortcut.h"
#include "Ui.h"
#include <map>

namespace {

GtkWidget* g_window = NULL;
GtkWidget *g_provider, *g_note, *g_status, *g_test;
GtkWidget *g_serviceArea, *g_address, *g_model, *g_key, *g_removeKey, *g_keyState, *g_getKey;
GtkWidget *g_programArea, *g_missingArea, *g_programState, *g_loginArea, *g_loginState, *g_loginGuideArea, *g_loginGuide, *g_loginCommand, *g_copyCommand;
GtkWidget *g_modelChoice, *g_effort;

bool g_filling = false;
bool g_programFound = true;
std::vector<size_t> g_providerRows;
std::vector<std::string> g_modelValues, g_effortValues;                  //what each row stands for
std::map<std::string, std::vector<std::string> > g_serviceModels;        //what each service answered, so the box is not empty between two asks
std::map<std::string, gint64> g_modelsAsked, g_loginsAsked;
std::map<std::string, vai::agent::LoginStatus> g_logins;
AIClient::Request g_modelsRequest, g_loginRequest, g_testRequest;
std::string g_testReply;

const gint64 kAskAgain = 30 * G_USEC_PER_SEC;

const vai::Provider& chosenProvider() {
    int row = gtk_combo_box_get_active(GTK_COMBO_BOX(g_provider));
    return row >= 0 && (size_t)row < g_providerRows.size() ? vai::providers()[g_providerRows[(size_t)row]] : AISettings::provider();
}

const vai::agent::Agent* chosenAgent() {
    return vai::agent::find(chosenProvider().id);
}

void setStatus(const std::string& text, const char* style = NULL) {
    Ui::setStatus(g_status, text, style);
}

std::string trimmed(const std::string& text) {
    size_t first = text.find_first_not_of(" \t\r\n"), last = text.find_last_not_of(" \t\r\n");
    return first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
}

void cancelTest() {
    AIClient::cancel(g_testRequest);
    g_testReply.clear();
    gtk_button_set_label(GTK_BUTTON(g_test), "Kiểm tra kết nối");
    gtk_widget_set_sensitive(g_test, TRUE);
}

//The services, then the programs (Codex, Claude Code, Antigravity) that are installed on this computer. The one in use stays listed even
//when its program went away, so that the window says so instead of changing the choice behind the user's back.
void fillProviders() {
    const std::vector<vai::Provider>& all = vai::providers();
    std::string current = AISettings::providerId();
    std::vector<size_t> rows;
    std::vector<std::string> names;
    int select = 0;
    for (size_t i = 0; i < all.size(); i++) {
        const vai::agent::Agent* program = vai::agent::find(all[i].id);
        if (program && all[i].id != current && AIAgentRunner::findProgram(*program, AISettings::programFor(all[i])).empty())
            continue;
        if (all[i].id == current)
            select = (int)rows.size();
        rows.push_back(i);
        names.push_back(AIText::displayName(all[i]));
    }
    if (rows == g_providerRows && gtk_combo_box_get_active(GTK_COMBO_BOX(g_provider)) == select)
        return;
    g_providerRows = rows;
    g_filling = true;
    Ui::fillCombo(g_provider, names, select);
    g_filling = false;
}

// --- a service: address, model, key -------------------------------------------------------------------------------------

void showKeyState() {
    const vai::Provider& provider = chosenProvider();
    bool has = AIKeyStore::hasKeyForProvider(provider.id);
    if (!provider.needsKey)
        Ui::setText(g_keyState, has ? "Đã lưu key (không bắt buộc với dịch vụ này)." : "Không cần key. Chỉ nhập nếu máy chủ của bạn đòi.");
    else
        Ui::setText(g_keyState, has ? "Đã lưu key trong kho khoá (keyring) của máy này." : "Chưa có key.");
    gtk_widget_set_sensitive(g_removeKey, has);
    gtk_widget_set_sensitive(g_getKey, !provider.keyPage.empty());
}

void fillServiceModels() {
    std::string current = Ui::textOf(gtk_bin_get_child(GTK_BIN(g_model)));
    g_filling = true;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(g_model));
    for (const std::string& name : g_serviceModels[chosenProvider().id])
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(g_model), name.c_str());
    Ui::setText(gtk_bin_get_child(GTK_BIN(g_model)), current);
    g_filling = false;
}

//The address is saved when it is allowed; otherwise the reason is said and nothing changes
bool saveAddress() {
    const vai::Provider& provider = chosenProvider();
    std::string address = trimmed(Ui::textOf(g_address));
    if (address.empty() && !provider.baseUrl.empty()) {
        AISettings::setBaseUrl(provider, "");
        Ui::setText(g_address, provider.baseUrl);
        return true;
    }
    vai::AddressProblem problem;
    std::string clean = vai::cleanBaseUrl(address, problem);
    if (clean.empty()) {
        setStatus(AIText::forAddressProblem(problem), "error");
        return false;
    }
    AISettings::setBaseUrl(provider, clean);
    return true;
}

void saveModel() {
    if (!chosenAgent()) //a program has its own box, which saves by itself
        AISettings::setModel(chosenProvider(), trimmed(Ui::textOf(gtk_bin_get_child(GTK_BIN(g_model)))));
}

//The key in the field; false when what is there cannot be a key (the reason is shown)
bool typedKey(std::string& key) {
    std::string raw = Ui::textOf(g_key);
    if (raw.empty())
        return true;
    vai::KeyProblem problem;
    key = vai::cleanKey(raw, problem);
    if (key.empty())
        setStatus(AIText::forKeyProblem(problem), "error");
    return !key.empty();
}

//What a request needs, with the key that is typed but not saved yet when there is one
bool configuration(bool requireModel, vai::Config& config, std::string& reason, bool& unsavedKey) {
    std::string key;
    unsavedKey = false;
    if (!chosenAgent() && !typedKey(key)) {
        reason = gtk_label_get_text(GTK_LABEL(g_status));
        return false;
    }
    const vai::Provider& provider = chosenProvider();
    if (AISettings::configurationFor(provider, requireModel, config, reason)) {
        if (!key.empty()) {
            config.key = key;
            unsavedKey = true;
        }
        return true;
    }
    if (key.empty())
        return false;
    vai::AddressProblem problem;
    config = vai::Config();
    config.provider = provider;
    config.baseUrl = vai::cleanBaseUrl(AISettings::baseUrlFor(provider), problem);
    config.model = AISettings::modelFor(provider);
    config.key = key;
    unsavedKey = true;
    if (config.baseUrl.empty())
        reason = AIText::forAddressProblem(problem);
    else if (requireModel && config.model.empty())
        reason = "Chưa chọn model. Hãy nhập hoặc chọn tên model trước.";
    else
        return true;
    return false;
}

// --- a program: model, level, account -----------------------------------------------------------------------------------

std::string nameOfEffort(const std::string& effort) {
    static const char* const names[][2] = {{"minimal", "Tối thiểu"}, {"low", "Thấp (nhanh nhất)"}, {"medium", "Vừa (chậm hơn nhiều)"}, {"high", "Cao (chậm)"},
                                           {"xhigh", "Rất cao"}, {"max", "Tối đa"}, {"ultra", "Siêu cao"}};
    for (const auto& name : names) {
        if (effort == name[0])
            return name[1];
    }
    return effort;
}

void fillEfforts() {
    const vai::agent::Agent* program = chosenAgent();
    if (!program)
        return;
    const vai::Provider& provider = chosenProvider();
    std::vector<vai::agent::Model> models = AIAgentRunner::knownModels(*program);
    std::string model = vai::agent::modelToPass(*program, AISettings::modelFor(provider), models);
    const vai::agent::Model* known = model.empty() ? NULL : vai::agent::findModel(models, model);
    std::vector<std::string> levels = known && !known->efforts.empty() ? known->efforts : vai::agent::commonEfforts();
    g_effortValues = {"", vai::agent::kEffortProgramDefault};
    std::vector<std::string> names = {"Tự chọn (mức nhanh nhất)", "Mặc định của chương trình"};
    for (const std::string& level : levels) {
        g_effortValues.push_back(level);
        names.push_back(nameOfEffort(level));
    }
    std::string saved = AISettings::effortFor(provider);
    int select = 0;
    for (size_t i = 0; i < g_effortValues.size(); i++) {
        if (g_effortValues[i] == saved)
            select = (int)i;
    }
    g_filling = true;
    Ui::fillCombo(g_effort, names, select);
    g_filling = false;
}

//"automatic" and what the program has. A name saved earlier that the program does not list stays at the end.
void fillModelChoice() {
    const vai::agent::Agent* program = chosenAgent();
    if (!program)
        return;
    std::string saved = AISettings::modelFor(chosenProvider());
    g_modelValues.assign(1, "");
    std::vector<std::string> names(1, "Tự động (khuyên dùng)");
    int select = 0;
    for (const vai::agent::Model& model : AIAgentRunner::knownModels(*program)) {
        g_modelValues.push_back(model.id);
        names.push_back(model.name.empty() ? model.id : model.name);
        if (!saved.empty() && model.id == saved)
            select = (int)names.size() - 1;
    }
    if (!saved.empty() && select == 0) {
        g_modelValues.push_back(saved);
        names.push_back(saved);
        select = (int)names.size() - 1;
    }
    g_filling = true;
    Ui::fillCombo(g_modelChoice, names, select);
    g_filling = false;
}

//Whether the program says it is signed in: nothing is known before it has answered, and Antigravity has no way to say
void showLogin() {
    const vai::agent::Agent* program = chosenAgent();
    if (!program)
        return;
    std::vector<std::string> args;
    bool hasCommand = vai::agent::loginStatusArguments(*program, args);
    bool known = g_logins.count(program->providerId) != 0;
    vai::agent::LoginStatus status = known ? g_logins[program->providerId] : vai::agent::LoginStatus();
    const std::string& name = program->displayName;
    if (!known && hasCommand) {
        Ui::setStatus(g_loginState, "Đang kiểm tra...");
    } else if (status.state == vai::agent::LoginState::SignedIn) {
        std::string how = status.method.find("API key") != std::string::npos ? "API key" : status.method;
        Ui::setStatus(g_loginState, !status.account.empty() ? "✓ Đã đăng nhập: " + status.account : !how.empty() ? "✓ Đã đăng nhập bằng " + how : "✓ Đã đăng nhập",
                      "success");
    } else if (status.state == vai::agent::LoginState::SignedOut) {
        Ui::setStatus(g_loginState, "Chưa đăng nhập", "warning");
    } else {
        Ui::setStatus(g_loginState, hasCommand ? "Chưa xác định được trạng thái đăng nhập."
                                               : name + " không báo trạng thái đăng nhập. Hãy đăng nhập theo hướng dẫn dưới đây, rồi bấm nút \"Kiểm tra kết nối\" bên dưới.");
    }
    Ui::setText(g_loginGuide, "Đăng nhập một lần: mở Terminal, dán lệnh dưới đây (Ctrl+Shift+V) rồi nhấn Enter, làm theo hướng dẫn của " + name +
                              ". Xong, quay lại cửa sổ này, trạng thái tự cập nhật.");
    Ui::setText(g_loginCommand, program->loginHint);
    gtk_widget_set_visible(g_loginGuideArea, known ? status.state != vai::agent::LoginState::SignedIn : !hasCommand);
}

//Asked always while nobody is signed in (the user may be doing it in the terminal now), once in half a minute at most when somebody is
void requestLogin() {
    const vai::agent::Agent* program = chosenAgent();
    std::vector<std::string> args;
    if (!program || !g_programFound || g_loginRequest || !vai::agent::loginStatusArguments(*program, args))
        return;
    std::string id = program->providerId;
    gint64 now = g_get_monotonic_time();
    if (g_logins.count(id) && g_logins[id].state == vai::agent::LoginState::SignedIn && now - g_loginsAsked[id] < kAskAgain)
        return;
    vai::Config config;
    std::string reason;
    if (!AISettings::configurationFor(chosenProvider(), false, config, reason))
        return;
    AIClient::Callbacks callbacks;
    callbacks.login = [id](const vai::agent::LoginStatus& status) {
        g_loginRequest.reset();
        g_logins[id] = status;
        showLogin();
    };
    g_loginsAsked[id] = now;
    g_loginRequest = AIClient::checkLogin(config, callbacks, reason);
}

// --- both ---------------------------------------------------------------------------------------------------------------

//The list of the models is asked by itself. Nothing is said when it could not be had: a name can be typed, and the test of the connection
//tells what is wrong.
void requestModels(bool force) {
    const vai::Provider& provider = chosenProvider();
    std::string id = provider.id;
    gint64 now = g_get_monotonic_time();
    if (!force && g_modelsAsked.count(id) && now - g_modelsAsked[id] < kAskAgain)
        return;
    if (!chosenAgent() && provider.needsKey && !AIKeyStore::hasKeyForProvider(id) && Ui::textOf(g_key).empty())
        return;
    vai::Config config;
    std::string reason;
    bool unsaved;
    if (!configuration(false, config, reason, unsaved))
        return;
    AIClient::cancel(g_modelsRequest);
    AIClient::Callbacks callbacks;
    callbacks.models = [id](const std::vector<std::string>& names, const std::string&) {
        g_modelsRequest.reset();
        if (names.empty())
            return;
        g_serviceModels[id] = names;
        if (id != chosenProvider().id)
            return;
        if (chosenAgent()) {
            fillModelChoice();
            fillEfforts();
        } else {
            fillServiceModels();
        }
    };
    g_modelsAsked[id] = now;
    g_modelsRequest = AIClient::listModels(config, callbacks, reason);
}

void showProgram() {
    const vai::agent::Agent* program = chosenAgent();
    if (!program)
        return;
    g_programFound = !AIAgentRunner::findProgram(*program, AISettings::programFor(chosenProvider())).empty();
    Ui::setText(g_programState, "Chưa tìm thấy " + program->displayName + " trên máy này. Hãy cài " + program->displayName +
                                " rồi mở lại cửa sổ này, hoặc bấm \"Chọn...\" để chỉ tới chương trình.");
    gtk_widget_set_visible(g_missingArea, !g_programFound);
    gtk_widget_set_visible(g_loginArea, g_programFound);
}

//The fields show the service that is chosen
void showProvider() {
    cancelTest();
    AIClient::cancel(g_loginRequest);
    const vai::Provider& provider = chosenProvider();
    bool isProgram = chosenAgent() != NULL;
    g_filling = true;
    std::string note = AIText::noteForProvider(provider.id);
    Ui::setText(g_note, note);
    gtk_widget_set_visible(g_note, !note.empty());
    Ui::setText(g_address, AISettings::baseUrlFor(provider));
    Ui::setText(gtk_bin_get_child(GTK_BIN(g_model)), AISettings::modelFor(provider));
    Ui::setText(g_key, "");
    g_filling = false;
    gtk_widget_set_visible(g_serviceArea, !isProgram);
    gtk_widget_set_visible(g_programArea, isProgram);
    if (isProgram) {
        showProgram();
        fillModelChoice();
        fillEfforts();
        showLogin();
    } else {
        fillServiceModels();
        showKeyState();
    }
    setStatus("");
    requestModels(false);
    requestLogin();
    gtk_window_resize(GTK_WINDOW(g_window), 620, 1); //as high as what it shows
}

void saveKey() {
    std::string key;
    if (Ui::textOf(g_key).empty()) {
        setStatus(AIText::forKeyProblem(vai::KeyProblem::Empty), "error");
        return;
    }
    if (!typedKey(key))
        return;
    if (!AIKeyStore::setKeyForProvider(chosenProvider().id, key)) {
        setStatus("Không lưu được key vào kho khoá (keyring) của máy. Hãy kiểm tra gnome-keyring hoặc KWallet rồi thử lại.", "error");
        return;
    }
    Ui::setText(g_key, ""); //the key is not shown again
    showKeyState();
    setStatus("Đã lưu key.", "success");
    requestModels(true);
}

void removeKey() {
    const vai::Provider& provider = chosenProvider();
    if (!Ui::confirm(g_window, "Xoá key", "Xoá key của " + AIText::displayName(provider) + " khỏi máy này?", "Xoá", true))
        return;
    bool ok = AIKeyStore::setKeyForProvider(provider.id, "");
    showKeyState();
    setStatus(ok ? "Đã xoá key." : "Không xoá được key khỏi kho khoá của máy.", ok ? NULL : "error");
}

void testConnection() {
    cancelTest();
    if (!chosenAgent() && !saveAddress())
        return;
    saveModel();
    vai::Config config;
    std::string reason;
    bool unsaved = false;
    if (!configuration(true, config, reason, unsaved)) {
        setStatus(reason, "error");
        return;
    }
    std::string name = AIText::displayName(chosenProvider());
    AIClient::Callbacks callbacks;
    callbacks.text = [](const std::string& piece) { g_testReply += piece; };
    callbacks.done = [name, unsaved](const vai::Error& error, const std::string& message) {
        std::string reply = Ui::oneLine(trimmed(g_testReply), 40);
        cancelTest();
        if (!error.ok())
            setStatus(message, "error");
        else
            setStatus("Kết nối tốt. " + name + " trả lời: “" + reply + "”." + (unsaved ? " (Chưa lưu key — bấm \"Lưu key\" để lưu lại.)" : ""), "success");
    };
    g_testRequest = AIClient::generate(config, "Trả lời đúng một chữ: OK", callbacks, reason);
    if (!g_testRequest) {
        setStatus(reason, "error");
        return;
    }
    gtk_button_set_label(GTK_BUTTON(g_test), "Đang kiểm tra...");
    gtk_widget_set_sensitive(g_test, FALSE);
    setStatus("Đang hỏi " + name + "...");
}

void browseProgram() {
    std::string path = Ui::chooseFile(g_window, "Chọn chương trình", false);
    if (path.empty())
        return;
    if (!AIAgentRunner::isRunnable(path)) {
        setStatus("Tệp này không chạy được (không có quyền thực thi).", "error");
        return;
    }
    AISettings::setProgram(chosenProvider(), path);
    showProvider();
    requestModels(true);
}

GtkWidget* section(GtkWidget* box, const char* title, GtkWidget* field = NULL) {
    GtkWidget* label = Ui::add(box, Ui::heading(title));
    if (field)
        Ui::linkLabel(label, field);
    return field;
}

void build() {
    g_window = Ui::window("Cài đặt AI - VOpenKey AI", 620, -1, false);
    GtkWidget* all = Ui::column(6, 16);
    Ui::fill(g_window, all);
    g_provider = Ui::combo({}, -1);
    section(all, "Dịch vụ AI", g_provider);
    Ui::add(all, g_provider);
    Ui::on(g_provider, "changed", []() {
        if (g_filling)
            return;
        AISettings::setProviderId(chosenProvider().id);
        showProvider();
    });
    g_note = Ui::add(all, Ui::label("", "hint"));

    g_serviceArea = Ui::add(all, Ui::column(6));
    g_address = Ui::entry();
    section(g_serviceArea, "Địa chỉ máy chủ", g_address);
    Ui::add(g_serviceArea, g_address);
    g_signal_connect(g_address, "focus-out-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer) -> gboolean {
        if (!g_filling && trimmed(Ui::textOf(g_address)) != AISettings::baseUrlFor(chosenProvider()) && saveAddress())
            requestModels(true); //another address, another list
        return FALSE;
    }), NULL);
    g_model = gtk_combo_box_text_new_with_entry();
    section(g_serviceArea, "Model", g_model);
    Ui::describe(gtk_bin_get_child(GTK_BIN(g_model)), "Model");
    Ui::add(g_serviceArea, g_model);
    Ui::on(g_model, "changed", []() {
        if (!g_filling)
            saveModel();
    });
    g_key = Ui::entry();
    gtk_entry_set_visibility(GTK_ENTRY(g_key), FALSE);
    gtk_entry_set_input_purpose(GTK_ENTRY(g_key), GTK_INPUT_PURPOSE_PASSWORD);
    section(g_serviceArea, "API key", g_key);
    GtkWidget* line = Ui::add(g_serviceArea, Ui::row(8));
    Ui::add(line, g_key, true);
    Ui::add(line, Ui::button("Lưu key", saveKey));
    g_removeKey = Ui::add(line, Ui::button("Xoá key", removeKey));
    Ui::on(g_key, "activate", saveKey);
    line = Ui::add(g_serviceArea, Ui::row(8));
    g_keyState = Ui::add(line, Ui::label("", "hint"), true);
    g_getKey = Ui::add(line, Ui::button("Lấy key...", []() { App::openUri(chosenProvider().keyPage); }));

    g_programArea = Ui::add(all, Ui::column(6));
    g_missingArea = Ui::add(g_programArea, Ui::column(6));
    section(g_missingArea, "Chương trình trên máy");
    g_programState = Ui::add(g_missingArea, Ui::label(""));
    gtk_widget_set_halign(Ui::add(g_missingArea, Ui::button("Chọn...", browseProgram)), GTK_ALIGN_START);
    g_loginArea = Ui::add(g_programArea, Ui::column(6));
    section(g_loginArea, "Tài khoản");
    g_loginState = Ui::add(g_loginArea, Ui::label(""));
    g_loginGuideArea = Ui::add(g_loginArea, Ui::column(6));
    g_loginGuide = Ui::add(g_loginGuideArea, Ui::label("", "hint"));
    line = Ui::add(g_loginGuideArea, Ui::row(8));
    g_loginCommand = Ui::add(line, Ui::entry(), true);
    gtk_editable_set_editable(GTK_EDITABLE(g_loginCommand), FALSE);
    Ui::describe(g_loginCommand, "Lệnh đăng nhập");
    g_copyCommand = Ui::add(line, Ui::button("Sao chép lệnh", []() {
        Ui::setClipboardText(Ui::textOf(g_loginCommand));
        gtk_button_set_label(GTK_BUTTON(g_copyCommand), "Đã sao chép ✓");
        Ui::after(2000, []() { gtk_button_set_label(GTK_BUTTON(g_copyCommand), "Sao chép lệnh"); });
    }));
    g_modelChoice = Ui::combo({}, -1);
    section(g_programArea, "Model", g_modelChoice);
    Ui::add(g_programArea, g_modelChoice);
    Ui::on(g_modelChoice, "changed", []() {
        int row = gtk_combo_box_get_active(GTK_COMBO_BOX(g_modelChoice));
        if (g_filling || row < 0)
            return;
        AISettings::setModel(chosenProvider(), g_modelValues[(size_t)row]);
        fillEfforts(); //the levels belong to the model
    });
    g_effort = Ui::combo({}, -1);
    section(g_programArea, "Mức suy nghĩ (càng cao càng chậm, có thể vài chục giây)", g_effort);
    Ui::add(g_programArea, g_effort);
    Ui::on(g_effort, "changed", []() {
        int row = gtk_combo_box_get_active(GTK_COMBO_BOX(g_effort));
        if (!g_filling && row >= 0)
            AISettings::setEffort(chosenProvider(), g_effortValues[(size_t)row]);
    });

    section(all, "AI chạy trên máy");
    LocalAIDialog::addControls(all);

    section(all, "Trợ lý AI");
    line = Ui::add(all, Ui::row(8));
    Ui::add(line, Ui::check("Bật phím tắt mở trợ lý AI", &vAIEnabled, "vAIEnabled", Shortcut::grabGlobally), true);
    for (const Shortcut::Entry& entry : Shortcut::entries()) {
        if (entry.shortcut == &vAIHotKey)
            Ui::add(line, Shortcut::field(entry, [](const std::string& text) { setStatus(text); }));
    }
    Ui::add(all, Ui::check("Tự lấy chữ đang chọn khi mở (không đụng vào clipboard)", &vAICopySelection, "vAICopySelection"));
    line = Ui::add(all, Ui::row(10));
    g_test = Ui::add(line, Ui::button("Kiểm tra kết nối", testConnection));
    gtk_widget_set_valign(g_test, GTK_ALIGN_START);
    g_status = Ui::add(line, Ui::label("", "hint"), true);
    gtk_widget_set_size_request(g_status, -1, 44);

    //coming back to the window: the program may have been installed, or the user signed in, in the meantime
    g_signal_connect(g_window, "focus-in-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer) -> gboolean {
        fillProviders();
        if (chosenAgent()) {
            showProgram();
            requestLogin();
        }
        requestModels(false);
        LocalAIDialog::refreshControls();
        return FALSE;
    }), NULL);
    Ui::on(g_window, "hide", []() {
        cancelTest();
        saveModel();
        Ui::setText(g_key, "");
        App::changed();
    });
    App::onChange([]() {
        if (gtk_widget_get_visible(g_window) && !chosenAgent())
            showKeyState();
    });
    LocalAI::onProgress([]() { //the installation chose the service and the model
        if (LocalAI::progress().succeeded && gtk_widget_get_visible(g_window)) {
            fillProviders();
            showProvider();
        }
    });
}

} // namespace

namespace AISettingsDialog {

void show() {
    if (!g_window)
        build();
    AIKeyStore::refresh();
    fillProviders();
    g_modelsAsked.clear(); //the window was closed: the lists are asked again
    g_loginsAsked.clear();
    Ui::present(g_window);
    showProvider();
    LocalAIDialog::refreshControls();
}

} // namespace AISettingsDialog
