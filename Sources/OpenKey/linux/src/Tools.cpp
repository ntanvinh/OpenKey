//
//  Tools.cpp
//  VOpenKey AI, Linux
//
//  The table of the abbreviations and the code table converter.
//
#include "Panels.h"
#include "App.h"
#include "Shortcut.h"
#include "Ui.h"
#include "../../engine/ConvertTool.h"
#include "../../engine/Macro.h"
#include <unistd.h>

//--- abbreviations --------------------------------------------------------------------------------------------------------------

namespace {

GtkWidget* g_macros = NULL;
GtkWidget *g_list, *g_name, *g_content, *g_add, *g_macroStatus;
GtkListStore* g_rows = NULL;
bool g_fillingList = false;

size_t fillMacros() {
    vector<vector<Uint32> > keys;
    vector<string> names, contents;
    getAllMacro(keys, names, contents);
    g_fillingList = true;
    gtk_list_store_clear(g_rows);
    for (size_t i = 0; i < names.size(); i++)
        gtk_list_store_insert_with_values(g_rows, NULL, -1, 0, names[i].c_str(), 1, contents[i].c_str(), -1);
    g_fillingList = false;
    return names.size();
}

void addMacroFromFields() {
    std::string name = Ui::textOf(g_name), content = Ui::textOf(g_content);
    if (name.empty() || content.empty()) {
        Ui::setStatus(g_macroStatus, "Bạn hãy nhập từ cần gõ tắt và nội dung đầy đủ.", "error");
        gtk_widget_grab_focus(name.empty() ? g_name : g_content);
        return;
    }
    addMacro(name, content);
    App::macrosChanged();
    fillMacros();
    Ui::setText(g_name, "");
    Ui::setText(g_content, "");
    Ui::setStatus(g_macroStatus, "Đã lưu \"" + name + "\".");
    gtk_widget_grab_focus(g_name);
}

void deleteChosenMacro() {
    std::string name = Ui::textOf(g_name);
    if (name.empty() || !hasMacro(name)) {
        Ui::setStatus(g_macroStatus, "Bạn hãy chọn từ cần xoá.", "error");
        return;
    }
    if (!Ui::confirm(g_macros, "Xoá gõ tắt", "Bạn có chắc muốn xoá từ gõ tắt \"" + name + "\"?", "Xoá", true) || !deleteMacro(name))
        return;
    App::macrosChanged();
    fillMacros();
    Ui::setText(g_name, "");
    Ui::setText(g_content, "");
    Ui::setStatus(g_macroStatus, "Đã xoá \"" + name + "\".");
}

void importMacros() {
    std::string path = Ui::chooseFile(g_macros, "Nạp gõ tắt từ file", false, "", "File chữ (*.txt)", "*.txt");
    if (path.empty())
        return;
    if (access(path.c_str(), R_OK) != 0) {
        Ui::message(g_macros, "Nhập gõ tắt", "Không đọc được tệp gõ tắt đã chọn.", true);
        return;
    }
    vector<vector<Uint32> > keys;
    vector<string> names, contents;
    getAllMacro(keys, names, contents);
    bool keep = names.empty() || !Ui::confirm(g_macros, "Dữ liệu gõ tắt", "Bạn có muốn xoá dữ liệu gõ tắt hiện tại trước khi nạp không? "
                                              "Bấm Huỷ để giữ lại và nạp thêm.", "Xoá rồi nạp", true);
    readFromFile(path, keep);
    App::macrosChanged();
    Ui::setStatus(g_macroStatus, "Đã nhập dữ liệu gõ tắt (" + std::to_string(fillMacros()) + " mục hiện có).", "success");
}

void exportMacros() {
    std::string path = Ui::chooseFile(g_macros, "Xuất gõ tắt ra file", true, "OpenKeyMacro.txt", "File chữ (*.txt)", "*.txt");
    if (path.empty())
        return;
    saveToFile(path);
    if (Storage::exists(path))
        Ui::setStatus(g_macroStatus, "Đã xuất gõ tắt ra " + path, "success");
    else
        Ui::message(g_macros, "Xuất gõ tắt", "Không ghi được tệp. Hãy chọn thư mục khác.", true);
}

void buildMacros() {
    g_macros = Ui::window("Bảng gõ tắt - VOpenKey AI", 640, 520);
    GtkWidget* all = Ui::column(8, 16);
    gtk_container_add(GTK_CONTAINER(g_macros), all);
    GtkWidget* fields = Ui::add(all, gtk_grid_new());
    gtk_grid_set_row_spacing(GTK_GRID(fields), 4);
    gtk_grid_set_column_spacing(GTK_GRID(fields), 8);
    GtkWidget* nameLabel = Ui::label("Từ gõ tắt");
    GtkWidget* contentLabel = Ui::label("Nội dung đầy đủ");
    g_name = Ui::entry();
    gtk_entry_set_width_chars(GTK_ENTRY(g_name), 14);
    g_content = Ui::entry();
    gtk_widget_set_hexpand(g_content, TRUE);
    Ui::linkLabel(nameLabel, g_name);
    Ui::linkLabel(contentLabel, g_content);
    g_add = Ui::button("+ Thêm", addMacroFromFields, "suggested-action");
    gtk_grid_attach(GTK_GRID(fields), nameLabel, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(fields), contentLabel, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(fields), g_name, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(fields), g_content, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(fields), g_add, 2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(fields), Ui::button("- Xóa", deleteChosenMacro), 3, 1, 1, 1);
    Ui::on(g_name, "changed", []() { gtk_button_set_label(GTK_BUTTON(g_add), hasMacro(Ui::textOf(g_name)) ? "Sửa" : "+ Thêm"); });
    Ui::on(g_name, "activate", []() { gtk_widget_grab_focus(g_content); });
    Ui::on(g_content, "activate", addMacroFromFields);

    g_rows = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
    g_list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g_rows));
    Ui::describe(g_list, "Bảng gõ tắt");
    const char* const titles[] = {"Từ viết tắt", "Nội dung thay thế"};
    for (int i = 0; i < 2; i++) {
        GtkCellRenderer* cell = gtk_cell_renderer_text_new();
        g_object_set(cell, "ellipsize", PANGO_ELLIPSIZE_END, "single-paragraph-mode", TRUE, NULL);
        GtkTreeViewColumn* column = gtk_tree_view_column_new_with_attributes(titles[i], cell, "text", i, NULL);
        gtk_tree_view_column_set_min_width(column, 130);
        gtk_tree_view_column_set_expand(column, i == 1);
        gtk_tree_view_append_column(GTK_TREE_VIEW(g_list), column);
    }
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(g_list)), "changed", G_CALLBACK(+[](GtkTreeSelection* selection, gpointer) {
        GtkTreeModel* model;
        GtkTreeIter row;
        if (g_fillingList || !gtk_tree_selection_get_selected(selection, &model, &row))
            return;
        gchar* name = NULL;
        gchar* content = NULL;
        gtk_tree_model_get(model, &row, 0, &name, 1, &content, -1);
        Ui::setText(g_name, name);
        Ui::setText(g_content, content);
        g_free(name);
        g_free(content);
    }), NULL);
    Ui::add(all, Ui::scrolled(g_list, 240), true);
    Ui::add(all, Ui::check("Tự động đổi chữ hoa theo phím tắt", &vAutoCapsMacro, "vAutoCapsMacro"));
    g_macroStatus = Ui::add(all, Ui::label("", "hint"));
    GtkWidget* bottom = Ui::add(all, Ui::row(8));
    Ui::add(bottom, Ui::button("Nạp từ file...", importMacros));
    Ui::add(bottom, Ui::button("Xuất ra file...", exportMacros));
    gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Đóng", []() { gtk_window_close(GTK_WINDOW(g_macros)); }), FALSE, FALSE, 0);
}

//--- converter ------------------------------------------------------------------------------------------------------------------

GtkWidget* g_converter = NULL;
GtkWidget *g_from, *g_to, *g_convertStatus, *g_quickKey;

//one choice of the letters at most, as in the window of Windows
struct CaseChoice {
    const char* text;
    bool* variable;
    const char* setting;
    GtkWidget* check;
} g_cases[] = {
    {"Chuyển sang chữ HOA", &convertToolToAllCaps, "convertToolToAllCaps", NULL},
    {"Chuyển sang chữ thường", &convertToolToAllNonCaps, "convertToolToAllNonCaps", NULL},
    {"Đặt chữ Hoa đầu câu", &convertToolToCapsFirstLetter, "convertToolToCapsFirstLetter", NULL},
    {"Đặt chữ Hoa Sau Mỗi Từ", &convertToolToCapsEachWord, "convertToolToCapsEachWord", NULL},
};

GtkWidget* flag(const char* text, bool on, const std::function<void(bool)>& changed) {
    GtkWidget* check = gtk_check_button_new_with_label(text);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check), on);
    Ui::on(check, "toggled", [check, changed]() { changed(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check)) != FALSE); });
    return check;
}

bool convertClipboard() {
    std::string text = Ui::clipboardText();
    if (text.empty())
        return false;
    Ui::setClipboardText(convertUtil(text));
    return true;
}

void buildConvert() {
    g_converter = Ui::window("Công cụ chuyển mã - VOpenKey AI", 520, -1, false);
    GtkWidget* all = Ui::column(8, 16);
    gtk_container_add(GTK_CONTAINER(g_converter), all);
    Ui::add(all, Ui::heading("Tùy chọn chung"));
    GtkWidget* grid = Ui::add(all, gtk_grid_new());
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    for (int i = 0; i < 4; i++) {
        g_cases[i].check = flag(g_cases[i].text, *g_cases[i].variable, [i](bool on) {
            *g_cases[i].variable = on;
            Settings::setInt(g_cases[i].setting, on);
            for (int other = 0; on && other < 4; other++) {
                if (other != i)
                    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_cases[other].check), FALSE);
            }
        });
        gtk_grid_attach(GTK_GRID(grid), g_cases[i].check, i / 2, i % 2, 1, 1);
    }
    gtk_grid_attach(GTK_GRID(grid), flag("Loại bỏ dấu câu", convertToolRemoveMark, [](bool on) { APP_SET_DATA(convertToolRemoveMark, on); }), 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), flag("Thông báo khi chuyển xong", !convertToolDontAlertWhenCompleted,
                                         [](bool on) { APP_SET_DATA(convertToolDontAlertWhenCompleted, !on); }), 1, 2, 1, 1);

    Ui::add(all, Ui::heading("Chuyển mã trong Clipboard"));
    const std::vector<std::string> tables = {"Unicode dựng sẵn", "TCVN3 (ABC)", "VNI Windows", "Unicode tổ hợp", "Vietnamese locale CP 1258"};
    GtkWidget* codes = Ui::add(all, gtk_grid_new());
    gtk_grid_set_column_spacing(GTK_GRID(codes), 8);
    gtk_grid_set_row_spacing(GTK_GRID(codes), 4);
    GtkWidget* fromLabel = Ui::label("Bảng mã nguồn");
    GtkWidget* toLabel = Ui::label("Bảng mã đích");
    g_from = Ui::combo(tables, convertToolFromCode);
    g_to = Ui::combo(tables, convertToolToCode);
    Ui::linkLabel(fromLabel, g_from);
    Ui::linkLabel(toLabel, g_to);
    gtk_widget_set_hexpand(g_from, TRUE);
    gtk_widget_set_hexpand(g_to, TRUE);
    Ui::on(g_from, "changed", []() { APP_SET_DATA(convertToolFromCode, (Uint8)gtk_combo_box_get_active(GTK_COMBO_BOX(g_from))); });
    Ui::on(g_to, "changed", []() { APP_SET_DATA(convertToolToCode, (Uint8)gtk_combo_box_get_active(GTK_COMBO_BOX(g_to))); });
    gtk_grid_attach(GTK_GRID(codes), fromLabel, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(codes), toLabel, 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(codes), g_from, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(codes), Ui::button("Đảo", []() {
        int from = gtk_combo_box_get_active(GTK_COMBO_BOX(g_from));
        gtk_combo_box_set_active(GTK_COMBO_BOX(g_from), gtk_combo_box_get_active(GTK_COMBO_BOX(g_to)));
        gtk_combo_box_set_active(GTK_COMBO_BOX(g_to), from);
    }), 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(codes), g_to, 2, 1, 1, 1);

    GtkWidget* quick = Ui::add(all, Ui::row(12));
    Ui::add(quick, Ui::label("Phím chuyển mã nhanh"));
    for (const Shortcut::Entry& entry : Shortcut::entries()) {
        if (entry.shortcut == &convertToolHotKey)
            g_quickKey = Ui::add(quick, Shortcut::field(entry, [](const std::string& text) { Ui::setStatus(g_convertStatus, text); }));
    }
    g_convertStatus = Ui::add(all, Ui::label("", "hint"));
    GtkWidget* bottom = Ui::add(all, Ui::row(8));
    gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Đóng", []() { gtk_window_close(GTK_WINDOW(g_converter)); }), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Chuyển mã", []() {
        if (convertClipboard())
            Ui::setStatus(g_convertStatus, "Chuyển mã thành công! Kết quả đã được lưu trong Clipboard.", "success");
        else
            Ui::setStatus(g_convertStatus, "Clipboard chưa có chữ nào. Hãy sao chép đoạn văn trước.", "error");
    }, "suggested-action"), FALSE, FALSE, 0);
}

} // namespace

namespace Panels {

void showMacros() {
    if (!g_macros)
        buildMacros();
    fillMacros();
    Ui::setStatus(g_macroStatus, "");
    Ui::present(g_macros);
    gtk_widget_grab_focus(g_name);
}

void showConvert() {
    if (!g_converter)
        buildConvert();
    Ui::setStatus(g_convertStatus, "");
    Ui::present(g_converter);
}

void quickConvert() {
    if (!convertClipboard())
        Ui::toast("Clipboard chưa có chữ nào để chuyển mã.");
    else if (!convertToolDontAlertWhenCompleted)
        Ui::toast("Chuyển mã thành công! Kết quả đã được lưu trong Clipboard.");
}

} // namespace Panels
