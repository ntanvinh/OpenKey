//
//  Snippets.cpp
//  VOpenKey AI, Linux
//
//  The snippets of the user: the file, the palette that inserts one, and the window that edits them.
//
#include "Snippets.h"
#include "App.h"
#include "Ui.h"
#include "../../engine/SnippetSearch.h"
#include <glib/gstdio.h>
#include <memory>

namespace {

const guint kSaveDelayMs = 400;
const int kVisibleRows = 6;

std::unique_ptr<vsnippet::Store> g_store;
guint g_saveTimer = 0;

std::string snippetFile() {
    return Storage::subFolder("Snippets") + "/snippets.json";
}

std::string defaultsText() {
    return Storage::resourceText("default-snippets.json");
}

//--- the palette -----------------------------------------------------------------------------------------------------------------

GtkWidget *g_palette = NULL, *g_search, *g_list, *g_preview;
std::vector<size_t> g_results;          //positions in the store, best first

int chosenRow(GtkWidget* list) {
    GtkListBoxRow* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(list));
    return row ? gtk_list_box_row_get_index(row) : -1;
}

void selectRow(GtkWidget* list, int index) {
    GtkListBoxRow* row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(list), index);
    gtk_list_box_select_row(GTK_LIST_BOX(list), row);
    if (!row)
        return;
    //the row stays in sight while the keyboard is in the field above
    Ui::later([list, index]() {
        GtkListBoxRow* row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(list), index);
        GtkAdjustment* adjustment = gtk_list_box_get_adjustment(GTK_LIST_BOX(list));
        if (!row || !adjustment)
            return;
        GtkAllocation place;
        gtk_widget_get_allocation(GTK_WIDGET(row), &place);
        gtk_adjustment_clamp_page(adjustment, place.y, place.y + place.height);
    });
}

void updatePreview() {
    int row = chosenRow(g_list);
    const std::vector<vsnippet::Snippet>& all = Snippets::store().snippets();
    if (row < 0 || (size_t)row >= g_results.size()) {
        Ui::setText(g_preview, all.empty() ? "Chưa có snippet nào. Bấm \"Quản lý snippet...\" để thêm."
                                           : "Không có snippet nào khớp. Thử từ khoá khác, không cần gõ dấu.");
        return;
    }
    std::string text = all[g_results[(size_t)row]].content;
    Ui::setText(g_preview, text);
    //what is replaced when it is inserted stands out
    GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_preview));
    const char* const names[] = {"{clipboard}", "{date}", "{time}"};
    for (const char* name : names) {
        for (size_t at = text.find(name); at != std::string::npos; at = text.find(name, at + 1)) {
            GtkTextIter from, to;
            glong start = g_utf8_pointer_to_offset(text.c_str(), text.c_str() + at);
            gtk_text_buffer_get_iter_at_offset(buffer, &from, (gint)start);
            gtk_text_buffer_get_iter_at_offset(buffer, &to, (gint)(start + (glong)strlen(name)));
            gtk_text_buffer_apply_tag_by_name(buffer, "variable", &from, &to);
        }
    }
}

void search() {
    g_results = Snippets::store().search(Ui::textOf(g_search));
    const std::vector<vsnippet::Snippet>& all = Snippets::store().snippets();
    Ui::clear(g_list);
    for (size_t i = 0; i < g_results.size(); i++) {
        const vsnippet::Snippet& snippet = all[g_results[i]];
        GtkWidget* line = Ui::row(8);
        gtk_container_set_border_width(GTK_CONTAINER(line), 6);
        GtkWidget* texts = Ui::add(line, Ui::column(1), true);
        GtkWidget* title = Ui::add(texts, Ui::label(snippet.title, "heading", false));
        GtkWidget* detail = Ui::add(texts, Ui::label(Ui::oneLine(snippet.content, 90), "hint", false));
        gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
        gtk_label_set_ellipsize(GTK_LABEL(detail), PANGO_ELLIPSIZE_END);
        if (i < 9)
            Ui::add(line, Ui::label("Ctrl+" + std::to_string(i + 1), "key", false));
        gtk_container_add(GTK_CONTAINER(g_list), line);
    }
    gtk_widget_show_all(g_list);
    selectRow(g_list, 0);
    updatePreview();
}

void insertAt(int row) {
    if (row < 0 || (size_t)row >= g_results.size())
        return;
    size_t position = g_results[(size_t)row];
    vsnippet::Values values;
    values.clipboard = Ui::clipboardText();
    GDateTime* now = g_date_time_new_now_local();
    gchar* date = g_date_time_format(now, "%d/%m/%Y");
    gchar* time = g_date_time_format(now, "%H:%M");
    values.date = date;
    values.time = time;
    g_free(date);
    g_free(time);
    double seconds = (double)g_date_time_to_unix(now);
    g_date_time_unref(now);
    std::string text = vsnippet::expand(Snippets::store().snippets()[position].content, values);
    Snippets::store().recordUse(position, seconds);
    Snippets::changed();
    gtk_widget_hide(g_palette);
    Front::insertText(text);
}

gboolean paletteKey(GtkWidget*, GdkEventKey* event, gpointer) {
    int count = (int)g_results.size();
    int row = chosenRow(g_list);
    if ((event->state & GDK_CONTROL_MASK) && event->keyval >= GDK_KEY_1 && event->keyval <= GDK_KEY_9) {
        insertAt((int)(event->keyval - GDK_KEY_1));
        return TRUE;
    }
    int step = 0;
    switch (event->keyval) {
    case GDK_KEY_Down: step = 1; break;
    case GDK_KEY_Up: step = -1; break;
    case GDK_KEY_Page_Down: step = kVisibleRows; break;
    case GDK_KEY_Page_Up: step = -kVisibleRows; break;
    case GDK_KEY_Return: case GDK_KEY_KP_Enter:
        insertAt(row);
        return TRUE;
    case GDK_KEY_Escape:
        if (Ui::textOf(g_search).empty())
            gtk_widget_hide(g_palette);
        else
            Ui::setText(g_search, "");
        return TRUE;
    default:
        return FALSE;
    }
    if (count > 0)
        selectRow(g_list, CLAMP(row + step, 0, count - 1));
    return TRUE;
}

void createPalette() {
    g_palette = Ui::window("Snippet - " VOK_APP_NAME, 520, 500);
    gtk_window_set_type_hint(GTK_WINDOW(g_palette), GDK_WINDOW_TYPE_HINT_DIALOG);
    GtkWidget* page = Ui::column(8, 12);
    gtk_container_add(GTK_CONTAINER(g_palette), page);
    g_search = Ui::add(page, Ui::entry("Tìm snippet..."));
    g_list = gtk_list_box_new();
    gtk_widget_set_can_focus(g_list, FALSE);
    Ui::describe(g_list, "Snippet");
    Ui::add(page, Ui::scrolled(g_list), true);
    g_preview = Ui::textView(false);
    gtk_widget_set_can_focus(g_preview, FALSE);
    Ui::describe(g_preview, "Nội dung snippet");
    gtk_text_buffer_create_tag(gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_preview)), "variable", "weight", PANGO_WEIGHT_BOLD,
                               "underline", PANGO_UNDERLINE_SINGLE, NULL);
    Ui::add(page, Ui::scrolled(g_preview, 96));
    GtkWidget* footer = Ui::add(page, Ui::row());
    Ui::add(footer, Ui::label("↑↓ chọn   Enter / Ctrl+1–9 chèn   Esc xoá / đóng", "hint", false), true);
    Ui::add(footer, Ui::button("Quản lý snippet...", []() {
        gtk_widget_hide(g_palette);
        Snippets::showEditor();
    }));
    Ui::on(g_search, "changed", search);
    g_signal_connect(g_search, "key-press-event", G_CALLBACK(paletteKey), NULL);
    g_signal_connect(g_list, "row-activated", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow* row, gpointer) {
        insertAt(gtk_list_box_row_get_index(row));
    }), NULL);
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(g_list), FALSE);
    g_signal_connect(g_list, "row-selected", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow*, gpointer) { updatePreview(); }), NULL);
    //a click in another window closes the palette, like a menu
    g_signal_connect(g_palette, "focus-out-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer) -> gboolean {
        Ui::after(150, []() {
            if (!gtk_window_is_active(GTK_WINDOW(g_palette)))
                gtk_widget_hide(g_palette);
        });
        return FALSE;
    }), NULL);
}

//--- the editor ------------------------------------------------------------------------------------------------------------------

GtkWidget *g_editor = NULL, *g_filter, *g_editorList, *g_title, *g_keywords, *g_content, *g_delete, *g_hint;
bool g_filling = false;                 //the fields are being filled from the list: that is not an edit by the user
int g_selected = -1;                    //position in the store of the snippet in the fields
std::vector<size_t> g_shown;            //the rows of the list, positions in the store

std::string titleOf(const std::string& title) {
    return title.empty() ? "(chưa đặt tên)" : title;
}

void showSelected() {
    if (g_filling)
        return;
    int row = chosenRow(g_editorList);
    const std::vector<vsnippet::Snippet>& all = Snippets::store().snippets();
    bool valid = row >= 0 && (size_t)row < g_shown.size() && g_shown[(size_t)row] < all.size();
    g_selected = valid ? (int)g_shown[(size_t)row] : -1;
    g_filling = true;
    Ui::setText(g_title, valid ? all[(size_t)g_selected].title : "");
    Ui::setText(g_keywords, valid ? all[(size_t)g_selected].keywords : "");
    Ui::setText(g_content, valid ? all[(size_t)g_selected].content : "");
    g_filling = false;
    for (GtkWidget* widget : {g_title, g_keywords, g_content, g_delete})
        gtk_widget_set_sensitive(widget, valid);
    Ui::setText(g_hint, valid ? "{clipboard}, {date} và {time} trong nội dung được thay khi chèn."
                              : "Chọn một snippet ở bên trái, hoặc bấm \"Thêm\" để tạo snippet mới.");
}

void fillEditorList(int position) {
    const std::vector<vsnippet::Snippet>& all = Snippets::store().snippets();
    std::string query = Ui::textOf(g_filter);
    g_shown.clear();
    if (query.empty()) {
        for (size_t i = 0; i < all.size(); i++)
            g_shown.push_back(i);
    } else {
        g_shown = Snippets::store().search(query);
    }
    g_filling = true;
    Ui::clear(g_editorList);
    int select = g_shown.empty() ? -1 : 0;
    for (size_t i = 0; i < g_shown.size(); i++) {
        GtkWidget* label = Ui::label(titleOf(all[g_shown[i]].title), NULL, false);
        gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
        gtk_widget_set_margin_start(label, 8);
        gtk_widget_set_margin_top(label, 5);
        gtk_widget_set_margin_bottom(label, 5);
        gtk_container_add(GTK_CONTAINER(g_editorList), label);
        if ((int)g_shown[i] == position)
            select = (int)i;
    }
    gtk_widget_show_all(g_editorList);
    if (select >= 0)
        selectRow(g_editorList, select);
    g_filling = false;
    showSelected();
}

void edited() {
    if (g_filling || g_selected < 0)
        return;
    Snippets::store().update((size_t)g_selected, Ui::textOf(g_title), Ui::textOf(g_keywords), Ui::textOf(g_content));
    Snippets::changed();
    GtkListBoxRow* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_editorList));
    if (row)
        Ui::setText(gtk_bin_get_child(GTK_BIN(row)), titleOf(Ui::textOf(g_title)));
}

void addSnippet() {
    gchar* id = g_uuid_string_random();
    size_t position = Snippets::store().add(std::string("user.") + id, "Snippet mới", "", "");
    g_free(id);
    Snippets::changed();
    g_filling = true;
    Ui::setText(g_filter, "");
    g_filling = false;
    fillEditorList((int)position);
    gtk_widget_grab_focus(g_title); //all of it selected: typing replaces it
}

void deleteSnippet() {
    if (g_selected < 0)
        return;
    const vsnippet::Snippet& snippet = Snippets::store().snippets()[(size_t)g_selected];
    std::string note = snippet.isBuiltIn() ? "Đây là snippet có sẵn. Muốn lấy lại, bấm \"Khôi phục mẫu\"." : "Không lấy lại được sau khi xoá.";
    if (!Ui::confirm(g_editor, "Xoá snippet \"" + snippet.title + "\"?", note, "Xoá", true))
        return;
    int row = chosenRow(g_editorList);
    Snippets::store().remove((size_t)g_selected);
    Snippets::changed();
    fillEditorList(-1);
    if (!g_shown.empty())
        selectRow(g_editorList, MIN(row, (int)g_shown.size() - 1));
}

void restoreDefaults() {
    if (!Ui::confirm(g_editor, "Khôi phục mẫu", "Lấy lại các snippet có sẵn: snippet đã xoá sẽ quay lại, snippet đã sửa trở về bản gốc. "
                                                "Snippet của bạn không bị ảnh hưởng.", "Khôi phục", false))
        return;
    Snippets::store().restoreDefaults(defaultsText());
    Snippets::changed();
    fillEditorList(g_selected);
}

void createEditor() {
    g_editor = Ui::window("Quản lý snippet - " VOK_APP_NAME, 760, 520);
    GtkWidget* page = Ui::row(12);
    gtk_container_set_border_width(GTK_CONTAINER(page), 12);
    gtk_container_add(GTK_CONTAINER(g_editor), page);

    GtkWidget* left = Ui::add(page, Ui::column(6));
    gtk_widget_set_size_request(left, 240, -1);
    g_filter = Ui::add(left, Ui::entry("Lọc snippet..."));
    g_editorList = gtk_list_box_new();
    Ui::describe(g_editorList, "Danh sách snippet");
    Ui::add(left, Ui::scrolled(g_editorList), true);
    GtkWidget* buttons = Ui::add(left, Ui::row());
    gtk_box_set_homogeneous(GTK_BOX(buttons), TRUE);
    Ui::add(buttons, Ui::button("Thêm", addSnippet), true);
    g_delete = Ui::add(buttons, Ui::button("Xoá", deleteSnippet), true);

    GtkWidget* right = Ui::add(page, Ui::column(4), true);
    GtkWidget* label = Ui::add(right, Ui::label("Tiêu đề"));
    g_title = Ui::add(right, Ui::entry());
    Ui::linkLabel(label, g_title);
    label = Ui::add(right, Ui::label("Từ khoá (để tìm, không cần dấu)"));
    g_keywords = Ui::add(right, Ui::entry());
    Ui::linkLabel(label, g_keywords);
    label = Ui::add(right, Ui::label("Nội dung"));
    g_content = Ui::textView(true);
    Ui::linkLabel(label, g_content);
    Ui::add(right, Ui::scrolled(g_content), true);
    g_hint = Ui::add(right, Ui::label("", "hint"));
    GtkWidget* footer = Ui::add(right, Ui::row());
    gtk_box_pack_end(GTK_BOX(footer), Ui::button("Khôi phục mẫu", restoreDefaults), FALSE, FALSE, 0);

    Ui::on(g_filter, "changed", []() { if (!g_filling) fillEditorList(g_selected); });
    Ui::on(g_title, "changed", edited);
    Ui::on(g_keywords, "changed", edited);
    g_signal_connect(gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_content)), "changed", G_CALLBACK(+[](GtkTextBuffer*, gpointer) { edited(); }), NULL);
    g_signal_connect(g_editorList, "row-selected", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow*, gpointer) { showSelected(); }), NULL);
    Ui::on(g_editor, "hide", Snippets::flush);
}

} // namespace

namespace Snippets {

vsnippet::Store& store() {
    if (!g_store) {
        g_store.reset(new vsnippet::Store());
        std::string file = snippetFile();
        g_store->load(Storage::readFile(file), Storage::exists(file), defaultsText());
        if (g_store->fileWasUnreadable()) //not something this program wrote: keep it where the user can find it, then start over
            g_rename(file.c_str(), (Storage::subFolder("Snippets") + "/snippets-unreadable-" + std::to_string(g_get_real_time() / 1000000) + ".json").c_str());
        if (g_store->needsSave())
            changed();
    }
    return *g_store;
}

void changed() {
    if (!g_saveTimer)
        g_saveTimer = g_timeout_add(kSaveDelayMs, [](gpointer) -> gboolean {
            g_saveTimer = 0;
            flush();
            return G_SOURCE_REMOVE;
        }, NULL);
}

void flush() {
    if (g_saveTimer)
        g_source_remove(g_saveTimer);
    g_saveTimer = 0;
    if (g_store && g_store->needsSave() && Storage::writeFile(snippetFile(), g_store->serialize()))
        g_store->markSaved();
}

void showPalette() {
    if (!g_palette)
        createPalette();
    if (gtk_widget_get_visible(g_palette) && gtk_window_is_active(GTK_WINDOW(g_palette))) {
        gtk_widget_hide(g_palette); //the shortcut again closes it
        return;
    }
    Front::remember();
    Ui::setText(g_search, "");
    search();
    Ui::present(g_palette);
    gtk_widget_grab_focus(g_search);
}

void showEditor() {
    if (!g_editor)
        createEditor();
    fillEditorList(g_selected);
    Ui::present(g_editor);
}

} // namespace Snippets
