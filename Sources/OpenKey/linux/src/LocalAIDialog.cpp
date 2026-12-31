//
//  LocalAIDialog.cpp
//  VOpenKey AI, Linux
//
//  "Cài AI chạy trên máy": what this computer can do, which model suits it, and the installation.
//
#include "LocalAI.h"
#include "App.h"
#include "Shortcut.h"
#include <thread>

using std::string;

namespace {

GtkWidget* g_window = NULL;
GtkWidget *g_machine, *g_again, *g_choice, *g_customArea, *g_custom, *g_customState, *g_summary, *g_needs, *g_verdict, *g_problems, *g_notes;
GtkWidget *g_progressArea, *g_result, *g_install, *g_stop, *g_remove;
struct { GtkWidget *icon, *detail, *bar; } g_steps[LocalAI::StepCount];

LocalAI::Hardware g_hardware;
LocalAI::Status g_status;
LocalAI::Model g_customModel;           //no tag: none is named
bool g_known = false, g_filling = false, g_pulsing = false;
int g_lookUp = 0;

GtkWidget *g_controlState, *g_controlStart, *g_controlStop, *g_controlFree;
bool g_controlBusy = false;

string stars(int value) {
    string text;
    for (int i = 1; i <= 5; i++)
        text += i <= value ? "★" : "☆";
    return text;
}

bool isDownloaded(const LocalAI::Model& model) {
    return g_status.models.count(model.tag.find(':') == string::npos ? model.tag + ":latest" : model.tag) != 0;
}

//NULL: nothing that can be installed is chosen
const LocalAI::Model* chosen() {
    int row = gtk_combo_box_get_active(GTK_COMBO_BOX(g_choice));
    if (row >= 0 && (size_t)row < LocalAI::catalog().size())
        return &LocalAI::catalog()[(size_t)row];
    return g_customModel.tag.empty() ? NULL : &g_customModel;
}

bool canInstall(const LocalAI::Model* model) {
    return g_known && model && LocalAI::advise(*model, g_hardware, g_status.installed, isDownloaded(*model)).blockers.empty();
}

void showButtons() {
    const LocalAI::Model* model = chosen();
    bool running = LocalAI::progress().running, downloaded = model && isDownloaded(*model);
    gtk_button_set_label(GTK_BUTTON(g_install), downloaded ? "Dùng model này" : "Cài đặt");
    gtk_widget_set_sensitive(g_install, !running && canInstall(model));
    gtk_widget_set_visible(g_stop, running);
    gtk_widget_set_visible(g_remove, downloaded && !running);
    for (GtkWidget* one : {g_choice, g_custom, g_again})
        gtk_widget_set_sensitive(one, !running);
}

void showChoice() {
    const LocalAI::Model* model = chosen();
    bool custom = gtk_combo_box_get_active(GTK_COMBO_BOX(g_choice)) == (int)LocalAI::catalog().size();
    gtk_widget_set_visible(g_customArea, custom);
    for (GtkWidget* one : {g_needs, g_verdict, g_notes})
        gtk_widget_set_visible(one, model != NULL);
    gtk_widget_set_visible(g_problems, FALSE);
    if (!model) {
        Ui::setText(g_summary, "Nhập tên một model của thư viện Ollama (ollama.com/library). VOpenKey AI tra dung lượng rồi đánh giá máy bạn có chạy nổi không.");
        showButtons();
        return;
    }
    Ui::setText(g_summary, custom ? "Model bạn tự chọn: " + model->tag + ". VOpenKey AI chưa thử model này."
                                  : model->summary + "\nChất lượng " + stars(model->quality) + "   Tốc độ " + stars(model->speed) + "   Tiếng Việt: " + model->vietnamese);
    if (!g_known) {
        Ui::setStatus(g_verdict, "Đang kiểm tra máy...");
        showButtons();
        return;
    }
    LocalAI::Advice advice = LocalAI::advise(*model, g_hardware, g_status.installed, isDownloaded(*model));
    string needs = model->bytes == 0 ? "Chưa biết dung lượng model này."
                 : "Tải " + LocalAI::formatBytes(model->bytes) + "  ·  Cần " + LocalAI::formatBytes(advice.memoryNeeded) + " bộ nhớ khi chạy";
    needs += advice.diskNeeded ? "  ·  Ổ đĩa cần trống " + LocalAI::formatBytes(advice.diskNeeded) : "  ·  Đã có trong máy";
    Ui::setText(g_needs, needs);
    Ui::setStatus(g_verdict, advice.headline,
                  !advice.blockers.empty() ? "error" : advice.fit == LocalAI::Fit::Tight || !advice.warnings.empty() ? "warning" : "success");
    string problems;
    for (const std::vector<string>* list : {&advice.blockers, &advice.warnings}) {
        for (const string& one : *list)
            problems += (problems.empty() ? "• " : "\n• ") + one;
    }
    Ui::setText(g_problems, problems);
    gtk_widget_set_visible(g_problems, !problems.empty());
    Ui::setText(g_notes, g_status.installed ? "Ollama đã có trên máy: chỉ tải model. Model chạy ngay trên máy này, không gửi chữ đi đâu."
                                            : "Sẽ cài Ollama (mã nguồn mở, khoảng 1,8 GB) rồi tải model. Model chạy ngay trên máy này, không gửi chữ đi đâu.");
    showButtons();
}

void fillChoice(const string& tag) {
    std::vector<string> names;
    const LocalAI::Model* best = g_known ? LocalAI::recommended(g_hardware) : NULL;
    int select = -1;
    for (const LocalAI::Model& model : LocalAI::catalog()) {
        string name = model.name + "  ·  " + LocalAI::formatBytes(model.bytes);
        if (g_known)
            name += "  ·  " + LocalAI::advise(model, g_hardware, g_status.installed, isDownloaded(model)).headline;
        if (best && best->tag == model.tag)
            name += "  ★ Khuyên dùng";
        if (isDownloaded(model))
            name += "  ✓ Đã tải";
        if (tag.empty() ? best && best->tag == model.tag : model.tag == tag)
            select = (int)names.size();
        names.push_back(name);
    }
    names.push_back("Model khác (tự nhập tên)...");
    if (select < 0)
        select = !tag.empty() && g_customModel.tag == tag ? (int)names.size() - 1 : 0;
    g_filling = true;
    Ui::fillCombo(g_choice, names, select);
    g_filling = false;
    showChoice();
}

//The computer is looked at in a thread: the graphics card takes a second to answer. `keep`: the model chosen by the user stays
void look(bool keep) {
    std::thread([keep]() {
        LocalAI::Hardware hardware = LocalAI::thisComputer();
        Ui::later([hardware, keep]() {
            LocalAI::status([hardware, keep](const LocalAI::Status& status) {
                bool custom = gtk_combo_box_get_active(GTK_COMBO_BOX(g_choice)) == (int)LocalAI::catalog().size();
                const LocalAI::Model* model = keep && g_known ? chosen() : NULL;
                string tag = model ? model->tag : "";
                g_hardware = hardware;
                g_status = status;
                g_known = true;
                Ui::setText(g_machine, LocalAI::summary(hardware));
                if (custom && keep && !model)
                    showChoice();       //a name is being typed
                else
                    fillChoice(tag);
            });
        });
    }).detach();
}

void nameTyped() {
    string text = Ui::textOf(g_custom), tag = LocalAI::validTag(text);
    if (!tag.empty() && tag == g_customModel.tag)
        return;
    g_customModel = LocalAI::Model();
    int serial = ++g_lookUp;
    if (tag.empty()) {
        Ui::setStatus(g_customState, text.empty() ? "" : "Tên không hợp lệ. Chỉ dùng chữ, số, dấu . _ - và một dấu : trước phần phiên bản (ví dụ qwen3:8b).", "error");
        showChoice();
        return;
    }
    Ui::setStatus(g_customState, "Đang tra dung lượng model trong thư viện Ollama...");
    showChoice();
    LocalAI::lookUp(tag, [serial, tag](unsigned long long bytes, bool missing, const string& problem) {
        if (serial != g_lookUp)
            return;                     //another name was typed meanwhile
        if (!missing) {
            g_customModel.tag = g_customModel.name = tag;
            g_customModel.bytes = bytes;
            g_customModel.custom = true;
        }
        Ui::setStatus(g_customState, missing ? problem : !problem.empty() ? problem + " Vẫn có thể cài, nhưng VOpenKey AI không đánh giá được máy có chạy nổi không."
                                             : "Tìm thấy " + tag + ": " + LocalAI::formatBytes(bytes) + ".", missing ? "error" : NULL);
        showChoice();
    });
}

void pulse() {
    g_pulsing = false;
    for (int i = 0; i < LocalAI::StepCount; i++) {
        if (LocalAI::progress().steps[i].state == LocalAI::State::Running && LocalAI::progress().steps[i].fraction < 0 && gtk_widget_get_visible(g_window)) {
            gtk_progress_bar_pulse(GTK_PROGRESS_BAR(g_steps[i].bar));
            g_pulsing = true;
        }
    }
    if (g_pulsing)
        Ui::after(120, pulse);
}

void showProgress() {
    const LocalAI::Progress& progress = LocalAI::progress();
    bool started = progress.running || progress.succeeded || progress.cancelled, failed = false;
    for (int i = 0; i < LocalAI::StepCount; i++) {
        const auto& step = progress.steps[i];
        bool running = step.state == LocalAI::State::Running;
        failed = failed || step.state == LocalAI::State::Failed;
        Ui::setStatus(g_steps[i].icon, running ? "➤" : step.state == LocalAI::State::Done ? "✓" : step.state == LocalAI::State::Failed ? "✕" : "○",
                      step.state == LocalAI::State::Done ? "success" : step.state == LocalAI::State::Failed ? "error" : NULL);
        Ui::setStatus(g_steps[i].detail, step.detail, step.state == LocalAI::State::Failed && !progress.cancelled ? "error" : NULL);
        gtk_widget_set_visible(g_steps[i].detail, !step.detail.empty());
        gtk_widget_set_visible(g_steps[i].bar, running);
        if (running && step.fraction >= 0)
            gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(g_steps[i].bar), step.fraction);
    }
    gtk_widget_set_visible(g_progressArea, started || failed);
    if (progress.succeeded)
        Ui::setStatus(g_result, "Xong. Trợ lý AI giờ dùng " + progress.model.name + " chạy trên máy bạn: chọn đoạn văn rồi bấm " + Shortcut::describe(vAIHotKey) + ".", "success");
    else if (failed && !progress.cancelled)
        Ui::setStatus(g_result, "Chưa xong. Xem bước bị lỗi ở trên, sửa nguyên nhân rồi bấm Cài đặt để thử lại.", "warning");
    else
        Ui::setStatus(g_result, "");
    gtk_widget_set_visible(g_result, progress.succeeded || (failed && !progress.cancelled));
    showButtons();
    if (!g_pulsing)
        pulse();
}

void removeModel() {
    const LocalAI::Model* model = chosen();
    if (!model || LocalAI::progress().running)
        return;
    string name = model->name, tag = model->tag;
    if (!Ui::confirm(g_window, "Xoá model", "Xoá model " + name + " khỏi máy? Muốn dùng lại thì phải tải lại.", "Xoá", true))
        return;
    gtk_widget_set_sensitive(g_install, FALSE);
    gtk_widget_set_visible(g_remove, FALSE);
    LocalAI::removeModel(tag, [name](const string& problem) {
        Ui::setStatus(g_result, problem.empty() ? "Đã xoá " + name + "." : "Không xoá được: " + problem, problem.empty() ? NULL : "error");
        gtk_widget_set_visible(g_result, TRUE);
        look(true);
    });
}

void build() {
    g_window = Ui::window("Cài AI chạy trên máy - VOpenKey AI", 620, -1, false);
    GtkWidget* all = Ui::column(6, 16);
    Ui::fill(g_window, all);
    Ui::add(all, Ui::label("Không cần API key, không tính tiền theo lượt dùng, và chữ của bạn không rời máy. Đổi lại, máy phải đủ mạnh: chạy model dùng nhiều "
                           "bộ nhớ và bộ xử lý.", "hint"));

    Ui::add(all, Ui::heading("Máy của bạn"));
    GtkWidget* line = Ui::add(all, Ui::row(12));
    g_machine = Ui::add(line, Ui::label("Đang kiểm tra máy..."), true);
    g_again = Ui::add(line, Ui::button("Kiểm tra lại", []() { look(true); }));
    gtk_widget_set_valign(g_again, GTK_ALIGN_START);

    GtkWidget* title = Ui::add(all, Ui::heading("Chọn model"));
    g_choice = Ui::add(all, Ui::combo({}, -1));
    Ui::linkLabel(title, g_choice);
    Ui::on(g_choice, "changed", []() {
        if (!g_filling)
            showChoice();
    });
    g_customArea = Ui::add(all, Ui::column(4));
    line = Ui::add(g_customArea, Ui::row(8));
    g_custom = Ui::add(line, Ui::entry("Ví dụ qwen3:8b hoặc llama3.2:3b"), true);
    Ui::describe(g_custom, "Tên model");
    Ui::on(g_custom, "activate", nameTyped);
    Ui::add(line, Ui::button("Tìm model", nameTyped));
    g_customState = Ui::add(g_customArea, Ui::label("", "hint"));
    g_summary = Ui::add(all, Ui::label(""));
    g_needs = Ui::add(all, Ui::label("", "hint"));
    g_verdict = Ui::add(all, Ui::label("", "heading"));
    g_problems = Ui::add(all, Ui::label(""));
    g_notes = Ui::add(all, Ui::label("", "hint"));

    g_progressArea = Ui::add(all, Ui::column(4));
    Ui::add(g_progressArea, Ui::heading("Tiến trình"));
    static const char* const names[LocalAI::StepCount] = {"Cài Ollama (chương trình chạy model)", "Khởi động Ollama", "Tải model", "Chạy thử model", "Bật cho trợ lý AI"};
    for (int i = 0; i < LocalAI::StepCount; i++) {
        line = Ui::add(g_progressArea, Ui::row(8));
        g_steps[i].icon = Ui::add(line, Ui::label("○"));
        gtk_widget_set_size_request(g_steps[i].icon, 18, -1);
        gtk_widget_set_valign(g_steps[i].icon, GTK_ALIGN_START);
        GtkWidget* texts = Ui::add(line, Ui::column(2), true);
        Ui::add(texts, Ui::label(names[i]));
        g_steps[i].detail = Ui::add(texts, Ui::label("", "hint"));
        g_steps[i].bar = Ui::add(texts, gtk_progress_bar_new());
        Ui::describe(g_steps[i].bar, names[i]);
    }
    g_result = Ui::add(all, Ui::label(""));

    line = Ui::add(all, Ui::row(8));
    g_install = Ui::add(line, Ui::button("Cài đặt", []() {
        if (canInstall(chosen()))
            LocalAI::install(*chosen());
    }, "suggested-action"));
    g_stop = Ui::add(line, Ui::button("Dừng", LocalAI::cancel));
    g_remove = Ui::add(line, Ui::button("Xoá model này khỏi máy...", removeModel));
    gtk_box_pack_end(GTK_BOX(line), Ui::button("Đóng", []() { gtk_window_close(GTK_WINDOW(g_window)); }), FALSE, FALSE, 0);
    LocalAI::onProgress([]() {
        showProgress();
        if (!LocalAI::progress().running)
            look(true);
    });
}

// --- in the settings of the AI ----------------------------------------------------------------------------------------------

void showControls(const LocalAI::Status& status) {
    string text = !status.installed ? "Chưa cài Ollama trên máy này."
                : !status.running ? "Ollama đã cài và đang tắt: không tốn bộ nhớ hay điện. Trợ lý AI tự mở khi cần."
                : string("Ollama đang chạy (") + (status.ours ? "do VOpenKey AI mở" : "do chương trình khác mở, VOpenKey AI không tắt giúp") + "). " +
                  (status.loaded ? "Model đang chiếm " + LocalAI::formatBytes(status.loaded) + " bộ nhớ." : "Chưa nạp model nào.");
    Ui::setText(g_controlState, text);
    gtk_widget_set_visible(g_controlStart, status.installed && !status.running);
    gtk_widget_set_visible(g_controlStop, status.ours);
    gtk_widget_set_visible(g_controlFree, status.loaded > 0);
}

void controlled(const string& problem) {
    g_controlBusy = false;
    LocalAI::status([problem](const LocalAI::Status& status) {
        showControls(status);
        if (!problem.empty())
            Ui::setText(g_controlState, problem);
    });
}

void control(const char* text, const std::function<void(const std::function<void(const string&)>&)>& action) {
    if (g_controlBusy)
        return;
    g_controlBusy = true;
    Ui::setText(g_controlState, text);
    for (GtkWidget* one : {g_controlStart, g_controlStop, g_controlFree})
        gtk_widget_set_visible(one, FALSE);
    action(controlled);
}

} // namespace

namespace LocalAIDialog {

void show() {
    bool first = !g_window;
    if (first)
        build();
    Ui::present(g_window);
    if (first)
        fillChoice("");
    else
        showChoice();
    showProgress();
    look(!first);
}

void addControls(GtkWidget* box) {
    g_controlState = Ui::add(box, Ui::label("", "hint"));
    GtkWidget* line = Ui::add(box, Ui::row(8));
    Ui::add(line, Ui::button("Cài AI chạy trên máy...", show));
    g_controlStart = Ui::add(line, Ui::button("Khởi động", []() { control("Đang khởi động Ollama (lần đầu có thể mất một lúc)...", LocalAI::start); }));
    g_controlStop = Ui::add(line, Ui::button("Dừng Ollama", []() {
        control("Đang dừng Ollama...", [](const std::function<void(const string&)>& done) {
            LocalAI::stop();
            Ui::after(1000, [done]() { done(""); });
        });
    }));
    g_controlFree = Ui::add(line, Ui::button("Giải phóng bộ nhớ", []() { control("Đang giải phóng bộ nhớ...", LocalAI::unload); }));
}

void refreshControls() {
    if (g_controlBusy)
        return;
    LocalAI::status([](const LocalAI::Status& status) {
        if (!g_controlBusy)
            showControls(status);
    });
}

} // namespace LocalAIDialog
