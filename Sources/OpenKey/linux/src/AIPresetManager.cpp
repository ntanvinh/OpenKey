//
//  AIPresetManager.cpp
//  VOpenKey AI, Linux
//
//  "Tuỳ chỉnh...": the conversions the user pinned, in their order, and the ones the user writes.
//
#include "AIAssistant.h"
#include "App.h"
#include "Ui.h"
#include <memory>

namespace {

std::unique_ptr<vpreset::UserPresets> g_presets;
const vpreset::Presets* g_system = NULL;
std::function<void()> g_closed;
GtkWidget* g_window = NULL;
GtkWidget *g_list, *g_title, *g_summary, *g_instruction, *g_add, *g_delete, *g_up, *g_down, *g_pin, *g_hint;
bool g_filling = false;                 //the fields are being filled from the list: that is not an edit by the user
std::vector<std::string> g_shown;       //the id of each row of the list
guint g_saveTimer = 0;

std::string presetFile() {
    return Storage::dataFolder() + "/ai-presets-user.json";
}

int selectedRow() {
    GtkListBoxRow* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list));
    return row ? gtk_list_box_row_get_index(row) : -1;
}

std::string selectedId() {
    int row = selectedRow();
    return row >= 0 && (size_t)row < g_shown.size() ? g_shown[(size_t)row] : std::string();
}

std::string rowText(const std::string& id) {
    const vpreset::UserPreset* own = g_presets->find(id);
    const vpreset::Preset* ready = vpreset::find(*g_system, id);
    std::string title = own ? own->title : ready ? ready->title : "";
    if (title.empty())
        title = "(chưa đặt tên)";
    return g_presets->isPinned(id) ? "★ " + title : title;
}

void updateControls() {
    std::string id = selectedId();
    const vpreset::UserPreset* own = g_presets->find(id);
    bool pinned = g_presets->isPinned(id), canPin = pinned || g_presets->canPinMore();
    int row = selectedRow();
    gtk_widget_set_sensitive(g_add, g_presets->canAddMore());
    gtk_widget_set_sensitive(g_delete, own != NULL);
    gtk_widget_set_sensitive(g_up, pinned && row > 0);
    gtk_widget_set_sensitive(g_down, pinned && row + 1 < (int)g_presets->pinnedIds().size()); //the pinned ones come first
    gtk_widget_set_sensitive(g_pin, !id.empty() && canPin);
    gtk_button_set_label(GTK_BUTTON(g_pin), pinned ? "Bỏ ghim" : canPin ? "Ghim vào Yêu thích" : "Đã ghim đủ 10 kiểu");
    Ui::setText(g_hint, id.empty() ? "Chưa có kiểu nào. Bấm \"Thêm\" để tạo kiểu của riêng bạn."
                        : !own ? "Kiểu có sẵn: ghim, bỏ ghim và sắp xếp được, không sửa được nội dung."
                        : own->usable() ? "Đoạn văn trong ô yêu cầu được tự gắn vào sau câu lệnh này."
                        : "Cần có tiêu đề và câu lệnh thì nút mới hiện ra. Ví dụ câu lệnh: \"Dịch sang tiếng Nhật, giọng lịch sự.\"");
}

void showSelected() {
    std::string id = selectedId();
    const vpreset::UserPreset* own = g_presets->find(id);
    const vpreset::Preset* ready = own ? NULL : vpreset::find(*g_system, id);
    g_filling = true;
    Ui::setText(g_title, own ? own->title : ready ? ready->title : "");
    Ui::setText(g_summary, own ? own->summary : ready ? ready->summary : "");
    Ui::setText(g_instruction, own ? own->instruction : ready ? ready->instruction : "");
    g_filling = false;
    //a ready-made one can be read, not changed
    gtk_editable_set_editable(GTK_EDITABLE(g_title), own != NULL);
    gtk_editable_set_editable(GTK_EDITABLE(g_summary), own != NULL);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(g_instruction), own != NULL);
    for (GtkWidget* field : {g_title, g_summary, g_instruction})
        gtk_widget_set_sensitive(field, !id.empty());
    updateControls();
}

//The list again, with the row of `id` selected; when it is not there any more, the row that took its place
void fillList(const std::string& id) {
    int row = MAX(0, selectedRow());
    g_filling = true;
    Ui::clear(g_list);
    g_shown = g_presets->favorites();
    for (size_t i = 0; i < g_shown.size(); i++) {
        GtkWidget* label = Ui::label(rowText(g_shown[i]), NULL, false);
        gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
        g_object_set(label, "margin", 6, NULL);
        gtk_container_add(GTK_CONTAINER(g_list), label);
        if (g_shown[i] == id)
            row = (int)i;
    }
    gtk_widget_show_all(g_list);
    row = MIN(row, (int)g_shown.size() - 1);
    if (row >= 0)
        gtk_list_box_select_row(GTK_LIST_BOX(g_list), gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_list), row));
    g_filling = false;
    showSelected();
}

void editedByUser() {
    std::string id = selectedId();
    if (g_filling || !g_presets->find(id))
        return;
    vpreset::UserPreset changed;
    changed.id = id;
    changed.title = Ui::textOf(g_title);
    changed.summary = Ui::textOf(g_summary);
    changed.instruction = Ui::textOf(g_instruction);
    g_presets->update(changed);
    if (g_saveTimer)
        g_source_remove(g_saveTimer);
    g_saveTimer = g_timeout_add(400, [](gpointer) -> gboolean { //typing is saved once
        g_saveTimer = 0;
        AIPresetManager::save();
        return G_SOURCE_REMOVE;
    }, NULL);
    //the title in the list follows what is typed
    GtkListBoxRow* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list));
    Ui::setText(gtk_bin_get_child(GTK_BIN(row)), rowText(id));
    updateControls();
}

void addPreset() {
    vpreset::UserPreset preset;
    gchar* uuid = g_uuid_string_random();
    preset.id = std::string("user.") + uuid;
    g_free(uuid);
    preset.title = "Kiểu mới";
    if (!g_presets->add(preset))
        return;
    AIPresetManager::save();
    fillList(preset.id);
    gtk_widget_grab_focus(g_title);
}

void deletePreset() {
    std::string id = selectedId();
    const vpreset::UserPreset* own = g_presets->find(id);
    if (!own || !Ui::confirm(g_window, "Xoá kiểu \"" + own->title + "\"?", "Không thể hoàn tác việc này.", "Xoá", true))
        return;
    g_presets->remove(id);
    AIPresetManager::save();
    fillList("");
}

void movePreset(int delta) {
    std::string id = selectedId();
    if (!g_presets->movePinned(id, delta))
        return;
    AIPresetManager::save();
    fillList(id);
}

void togglePin() {
    std::string id = selectedId();
    if (!(g_presets->isPinned(id) ? g_presets->unpin(id) : g_presets->pin(id)))
        return;
    AIPresetManager::save();
    fillList(id);
}

void build() {
    g_window = Ui::window("Kiểu chuyển đổi của bạn - VOpenKey AI", 680, 500);
    gtk_window_set_modal(GTK_WINDOW(g_window), TRUE);
    gtk_window_set_position(GTK_WINDOW(g_window), GTK_WIN_POS_CENTER_ON_PARENT);
    GtkWidget* all = Ui::column(10, 14);
    gtk_container_add(GTK_CONTAINER(g_window), all);
    Ui::add(all, Ui::label("Thẻ \"Yêu thích\" hiện các kiểu dưới đây, đúng thứ tự này (★ là đã ghim). Muốn ghim một kiểu có sẵn, bấm chuột phải vào nút "
                           "của nó trong cửa sổ Trợ lý AI.", "hint"));
    GtkWidget* both = Ui::add(all, Ui::row(14), true);
    GtkWidget* left = Ui::add(both, Ui::column(6));
    gtk_widget_set_size_request(left, 230, -1);
    g_list = gtk_list_box_new();
    Ui::describe(g_list, "Kiểu chuyển đổi của bạn");
    Ui::on(g_list, "row-selected", []() {
        if (!g_filling)
            showSelected();
    });
    Ui::add(left, Ui::scrolled(g_list, 180), true);
    GtkWidget* grid = Ui::add(left, gtk_grid_new());
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 6);
    gtk_grid_attach(GTK_GRID(grid), g_up = Ui::button("Lên trước", []() { movePreset(-1); }), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), g_down = Ui::button("Xuống sau", []() { movePreset(1); }), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), g_add = Ui::button("Thêm", addPreset), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), g_delete = Ui::button("Xoá", deletePreset), 1, 1, 1, 1);

    GtkWidget* right = Ui::add(both, Ui::column(6), true);
    GtkWidget* label = Ui::add(right, Ui::label("Tiêu đề"));
    Ui::linkLabel(label, g_title = Ui::add(right, Ui::entry()));
    label = Ui::add(right, Ui::label("Mô tả ngắn (hiện khi rê chuột vào nút, không bắt buộc)"));
    Ui::linkLabel(label, g_summary = Ui::add(right, Ui::entry()));
    label = Ui::add(right, Ui::label("Câu lệnh cho AI"));
    g_instruction = Ui::textView(true);
    Ui::linkLabel(label, g_instruction);
    Ui::add(right, Ui::scrolled(g_instruction, 120), true);
    g_hint = Ui::add(right, Ui::label("", "hint"));
    Ui::on(g_title, "changed", editedByUser);
    Ui::on(g_summary, "changed", editedByUser);
    g_signal_connect(gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_instruction)), "changed", G_CALLBACK(+[](GtkTextBuffer*, gpointer) { editedByUser(); }), NULL);

    GtkWidget* bottom = Ui::add(all, Ui::row(8));
    gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Xong", []() { gtk_window_close(GTK_WINDOW(g_window)); }, "suggested-action"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bottom), g_pin = Ui::button("Ghim vào Yêu thích", togglePin), FALSE, FALSE, 0);
    Ui::on(g_window, "hide", []() {
        AIPresetManager::save();
        if (g_closed)
            g_closed();
    });
}

} // namespace

namespace AIPresetManager {

vpreset::UserPresets& presets(const vpreset::Presets& system) {
    if (!g_presets) {
        g_presets.reset(new vpreset::UserPresets());
        std::vector<std::string> ids;
        for (const vpreset::Preset& preset : system.list)
            ids.push_back(preset.id);
        bool exists = Storage::exists(presetFile());
        if (!g_presets->load(exists ? Storage::readFile(presetFile()) : std::string(), ids) && exists) {
            //not something this program wrote and not readable: keep it where the user can find it, then start over
            rename(presetFile().c_str(), (Storage::dataFolder() + "/ai-presets-user-unreadable-" + std::to_string(g_get_real_time() / 1000000) + ".json").c_str());
        }
    }
    return *g_presets;
}

bool save() {
    return g_presets && Storage::writeFile(presetFile(), g_presets->serialize());
}

void show(GtkWidget* owner, const vpreset::Presets& system, const std::function<void()>& closed) {
    presets(system);
    g_system = &system;
    if (!g_window)
        build();
    g_closed = closed;
    gtk_window_set_transient_for(GTK_WINDOW(g_window), GTK_WINDOW(owner));
    fillList("");
    Ui::present(g_window);
    gtk_widget_grab_focus(g_shown.empty() ? g_add : g_list);
}

} // namespace AIPresetManager
