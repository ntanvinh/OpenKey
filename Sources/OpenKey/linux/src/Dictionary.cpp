//
//  Dictionary.cpp
//  VOpenKey AI, Linux
//
#include "Dictionary.h"
#include "App.h"
#include "Typing.h"
#include "Ui.h"
#include "../../engine/WordSpeech.h"
#include <set>
#include <signal.h>
#include <string.h>

namespace {

GtkWidget *g_window = NULL, *g_pages, *g_managerButton;
GtkWidget *g_search, *g_filters, *g_emptyBar, *g_recentTab, *g_savedTab, *g_clearRecent, *g_results;
GtkWidget *g_header, *g_save, *g_speak, *g_copy, *g_definition, *g_openManager, *g_footer, *g_keys;
GtkWidget *g_catalog, *g_downloadChosen;

std::vector<vdict::SearchItem> g_hits;
std::string g_filter;                   //the id of a dictionary, empty for all of them
std::string g_word;                     //the headword on show
std::string g_plain;                    //what "copy" copies
std::string g_speakText;                //what the speaker reads for the word on show, empty when it is not an English one
std::string g_banner;                   //what is being imported
bool g_showingSaved = false;
bool g_filling = false;
std::set<std::string> g_checked;        //the dictionaries to download
bool g_seeded = false;
guint g_searchTimer = 0, g_historyTimer = 0;
GPid g_voice = 0;

bool managing() {
    return strcmp(gtk_stack_get_visible_child_name(GTK_STACK(g_pages)), "manager") == 0;
}

//--- the voice: speech-dispatcher, the speech service of the desktops, or espeak ----------------------------------------------------

void stopSpeaking() {
    if (g_voice)
        kill(g_voice, SIGTERM);
}

bool speak(const std::string& text) {
    stopSpeaking();
    const char* const spd[] = {"spd-say", "--wait", "-l", "en", "-r", "-20", "--", text.c_str(), NULL};
    const char* const espeak[] = {"espeak-ng", "-v", "en", "-s", "140", "--", text.c_str(), NULL};
    for (const char* const* command : {(const char* const*)spd, (const char* const*)espeak}) {
        GPid process = 0;
        if (!g_spawn_async(NULL, (gchar**)command, NULL, (GSpawnFlags)(G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL),
                           NULL, NULL, &process, NULL))
            continue;
        g_voice = process;
        g_child_watch_add(process, [](GPid process, gint, gpointer) {
            g_spawn_close_pid(process);
            if (g_voice == process)
                g_voice = 0;
        }, NULL);
        return true;
    }
    return false;
}

//--- the definition ---------------------------------------------------------------------------------------------------------------

void append(const std::string& text, std::initializer_list<const char*> tags) {
    GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_definition));
    GtkTextIter end, start;
    gtk_text_buffer_get_end_iter(buffer, &end);
    gint from = gtk_text_iter_get_offset(&end);
    gtk_text_buffer_insert(buffer, &end, text.c_str(), (gint)text.size());
    gtk_text_buffer_get_iter_at_offset(buffer, &start, from);
    for (const char* tag : tags)
        gtk_text_buffer_apply_tag_by_name(buffer, tag, &start, &end);
}

void colourTags() {
    GtkTextTagTable* table = gtk_text_buffer_get_tag_table(gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_definition)));
    bool dark = Ui::darkTheme();
    g_object_set(gtk_text_tag_table_lookup(table, "quiet"), "foreground", dark ? "#b0b0b0" : "#606060", NULL);
    g_object_set(gtk_text_tag_table_lookup(table, "part"), "foreground", dark ? "#5fd0c5" : "#0b6e66", NULL);
}

void showSections(const vdict::SearchItem& item, const std::vector<vdict::DefinitionSection>& sections) {
    using vdict::BlockKind;
    Ui::setText(g_definition, "");
    append(item.headword + "\n", {"title"});
    g_plain = item.headword + "\n";
    if (!item.subtitle.empty()) {
        std::string origin = "Từ gốc cho dạng: " + item.subtitle.substr(item.subtitle.find(' ') + 1);
        append(origin + "\n", {"quiet"});
        g_plain += origin + "\n";
    }
    for (const vdict::DefinitionSection& section : sections) {
        append("\n" + section.badge + "  " + section.dictName + "\n", {"quiet", "small", "bold"});
        g_plain += "\n[" + section.badge + "] " + section.dictName + "\n";
        for (const vdict::FormattedLine& line : section.lines) {
            const std::string mark = line.marker.empty() ? "" : line.marker + " ";
            std::string lead = "  ";
            switch (line.kind) {
            case BlockKind::Headword:
                append(line.text + "\n", {"bold"});
                break;
            case BlockKind::Phonetic:
                append(line.text + "\n", {"quiet"});
                break;
            case BlockKind::PartOfSpeech:
                append(line.text, {"part", "bold", "italic"});
                append((line.secondary.empty() ? "" : "  " + line.secondary) + "\n", {"quiet"});
                break;
            case BlockKind::Sense: //a part of speech with several senses numbers them; a sense alone has no mark
                append("  " + mark, {"quiet", "bold"});
                append(line.text + "\n", {});
                lead += mark;
                break;
            case BlockKind::SubSense:
                append("      " + (mark.empty() ? "◦ " : mark), {"quiet"});
                append(line.text + "\n", {});
                lead += "    " + mark;
                break;
            case BlockKind::Idiom:
                append("▸ ", {"quiet"});
                append(line.text, {"bold"});
                append((line.secondary.empty() ? "" : "  " + line.secondary) + "\n", {});
                lead += "▸ ";
                break;
            case BlockKind::Section: { //the field the senses below belong to
                gchar* upper = g_utf8_strup(line.text.c_str(), -1);
                append(std::string(upper) + "\n", {"quiet", "small", "bold"});
                g_free(upper);
                break;
            }
            case BlockKind::Example:
                append("    “" + line.text + "”", {"italic"});
                append((line.secondary.empty() ? "" : " — " + line.secondary) + "\n", {"quiet"});
                break;
            case BlockKind::Note:
                append(line.text + "\n", {"quiet"});
                break;
            default:
                append(line.text + "\n", {});
            }
            g_plain += lead + line.text;
            if (!line.secondary.empty())
                g_plain += (line.kind == BlockKind::PartOfSpeech ? "  " : " — ") + line.secondary;
            g_plain += "\n";
        }
    }
    GtkTextIter top;
    gtk_text_buffer_get_start_iter(gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_definition)), &top);
    gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(g_definition), &top, 0, TRUE, 0, 0);
}

void updateSaveButton() {
    bool saved = !g_word.empty() && DictionaryService::userState().isFavorite(g_word);
    gtk_widget_set_sensitive(g_save, !g_word.empty());
    gtk_button_set_label(GTK_BUTTON(g_save), saved ? "★ Đã lưu" : "☆ Lưu");
}

void recordWord() {
    if (g_historyTimer)
        g_source_remove(g_historyTimer);
    g_historyTimer = 0;
    if (g_word.empty())
        return;
    DictionaryService::userState().recordLookup(g_word, (double)(g_get_real_time() / 1000000));
    DictionaryService::saveUserState();
}

void updateFooter() {
    if (!g_banner.empty()) {
        Ui::setText(g_footer, g_banner);
        return;
    }
    int active = 0;
    unsigned long long words = 0;
    std::string downloading;
    for (const DictionaryService::Item& item : DictionaryService::all()) {
        if (item.downloading && downloading.empty())
            downloading = item.shortName + ": " + item.status;
        if (item.enabled) {
            active++;
            words += item.words;
        }
    }
    Ui::setText(g_footer, !downloading.empty() ? downloading
                          : active == 0        ? "Chưa bật bộ từ điển nào — hãy tải hoặc nhập file."
                                               : std::to_string(active) + " bộ từ điển đang bật (" + std::to_string(words) + " mục từ)");
}

void display(int row) {
    stopSpeaking();
    g_speakText.clear();
    if (row < 0 || (size_t)row >= g_hits.size()) {
        g_word.clear();
        g_plain.clear();
        bool installed = DictionaryService::hasInstalled(), empty = Ui::textOf(g_search).empty();
        Ui::setText(g_header, "");
        Ui::setText(g_definition,
                    !installed ? "Chưa có bộ từ điển nào.\n\nBấm nút \"Bộ từ điển\" phía trên để tải từ điển Anh–Việt, Việt–Anh miễn phí hoặc nhập file StarDict."
                    : empty && g_showingSaved ? "Chưa có từ đã lưu.\n\nKhi tra từ, bấm nút \"☆ Lưu\" (hoặc Ctrl+D) để đánh dấu từ vựng ôn tập sau."
                    : empty ? "Chưa có lịch sử tra gần đây.\n\nNhập từ cần tra vào ô phía trên; các từ bạn xem sẽ tự động lưu tại đây."
                            : "Không tìm thấy từ khớp.\n\nThử kiểm tra chính tả, gõ không dấu hoặc mở Bộ từ điển để tải thêm ngôn ngữ.");
        gtk_widget_set_visible(g_openManager, !installed);
        gtk_widget_set_sensitive(g_copy, FALSE);
        gtk_widget_hide(g_speak);
        updateSaveButton();
        return;
    }
    const vdict::SearchItem& item = g_hits[(size_t)row];
    std::vector<vdict::DefinitionSection> sections = DictionaryService::definitions(item, g_filter);
    g_word = sections.empty() ? "" : item.headword;
    if (sections.empty())
        Ui::setText(g_definition, "Không đọc được nội dung mục từ này.");
    else
        showSections(item, sections);
    Ui::setText(g_header, sections.empty() ? "" : sections.size() == 1 ? sections[0].dictName : "Khớp ở " + std::to_string(sections.size()) + " bộ từ điển");
    gtk_widget_hide(g_openManager);
    gtk_widget_set_sensitive(g_copy, !sections.empty());
    updateSaveButton();
    //the speaker is for the headword when a dictionary that has it is English (or has no language)
    std::vector<std::string> languages;
    std::vector<DictionaryService::Item> all = DictionaryService::all();
    for (const vdict::DefinitionSection& section : sections) {
        std::string language;
        for (const DictionaryService::Item& one : all) {
            if (one.id == section.dictId)
                language = one.sourceLang;
        }
        languages.push_back(language);
    }
    g_speakText = vspeech::TextToSpeak(item.headword, languages);
    gtk_widget_set_visible(g_speak, !g_speakText.empty());
    //a word that was looked at for a moment is remembered
    if (g_historyTimer)
        g_source_remove(g_historyTimer);
    g_historyTimer = 0;
    if (!Ui::textOf(g_search).empty())
        g_historyTimer = g_timeout_add(1000, [](gpointer) -> gboolean {
            g_historyTimer = 0;
            recordWord();
            return G_SOURCE_REMOVE;
        }, NULL);
}

void selectResult(int row) {
    GtkListBoxRow* chosen = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_results), row);
    if (!chosen)
        return;
    gtk_list_box_select_row(GTK_LIST_BOX(g_results), chosen);
    GtkAllocation place;
    gtk_widget_get_allocation(GTK_WIDGET(chosen), &place);
    gtk_adjustment_clamp_page(gtk_list_box_get_adjustment(GTK_LIST_BOX(g_results)), place.y, place.y + place.height);
}

int chosenResult() {
    GtkListBoxRow* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_results));
    return row ? gtk_list_box_row_get_index(row) : -1;
}

void reload() {
    std::string query = Ui::textOf(g_search);
    bool installed = DictionaryService::hasInstalled();
    if (query.empty()) {
        std::vector<std::string> words;
        vdict::DictUserState& state = DictionaryService::userState();
        for (const vdict::UserWordEntry& entry : g_showingSaved ? state.favorites() : state.recent())
            words.push_back(entry.headword);
        g_hits = DictionaryService::lookup(words, g_filter);
        gtk_widget_set_visible(g_clearRecent, !g_showingSaved && !words.empty());
    } else {
        g_hits = DictionaryService::search(query, g_filter);
    }
    gtk_widget_set_visible(g_emptyBar, installed && query.empty());
    g_filling = true;
    Ui::clear(g_results);
    for (const vdict::SearchItem& hit : g_hits) {
        GtkWidget* line = Ui::row(8);
        gtk_container_set_border_width(GTK_CONTAINER(line), 5);
        GtkWidget* texts = Ui::add(line, Ui::column(0), true);
        GtkWidget* word = Ui::add(texts, Ui::label(hit.headword, hit.isExact ? "heading" : NULL, false));
        gtk_label_set_ellipsize(GTK_LABEL(word), PANGO_ELLIPSIZE_END);
        if (!hit.subtitle.empty())
            gtk_label_set_ellipsize(GTK_LABEL(Ui::add(texts, Ui::label(hit.subtitle, "hint", false))), PANGO_ELLIPSIZE_END);
        if (!hit.refs.empty()) {
            std::string badge = hit.refs[0].badge + (hit.refs.size() > 1 ? "+" + std::to_string(hit.refs.size() - 1) : "");
            GtkWidget* label = Ui::label(badge, "badge", false);
            gtk_widget_set_valign(label, GTK_ALIGN_CENTER);
            Ui::add(line, label);
        }
        gtk_container_add(GTK_CONTAINER(g_results), line);
    }
    gtk_widget_show_all(g_results);
    g_filling = false;
    if (g_hits.empty())
        display(-1);
    else
        gtk_list_box_select_row(GTK_LIST_BOX(g_results), gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_results), 0));
}

void rebuildFilters() {
    Ui::clear(g_filters);
    std::vector<std::pair<std::string, std::string> > choices(1, std::make_pair(std::string("Tất cả"), std::string()));
    for (const DictionaryService::Item& item : DictionaryService::all()) {
        if (item.enabled)
            choices.push_back(std::make_pair(item.shortName, item.id));
    }
    bool found = false;
    for (const std::pair<std::string, std::string>& choice : choices)
        found = found || choice.second == g_filter;
    if (!found)
        g_filter.clear();
    for (const std::pair<std::string, std::string>& choice : choices) {
        std::string id = choice.second;
        GtkWidget* chip = Ui::button(choice.first, [id]() {
            g_filter = id;
            Ui::later([]() { rebuildFilters(); reload(); });
        }, id == g_filter ? "suggested-action" : NULL);
        Ui::setStyle(chip, "chip", true);
        gtk_container_add(GTK_CONTAINER(g_filters), chip);
    }
    gtk_widget_show_all(g_filters);
    gtk_widget_set_visible(g_filters, choices.size() > 1);
}

void updateTabs() {
    GtkWidget* tabs[] = {g_recentTab, g_savedTab};
    for (int i = 0; i < 2; i++) {
        GtkStyleContext* context = gtk_widget_get_style_context(tabs[i]);
        if ((i == 1) == g_showingSaved)
            gtk_style_context_add_class(context, "suggested-action");
        else
            gtk_style_context_remove_class(context, "suggested-action");
    }
}

//--- the list of dictionaries ------------------------------------------------------------------------------------------------------

void refreshCatalog();

void updateDownloadButton() {
    size_t count = 0;
    for (const DictionaryService::Item& item : DictionaryService::all())
        count += !item.installed && !item.downloading && g_checked.count(item.id) ? 1 : 0;
    gtk_widget_set_sensitive(g_downloadChosen, count > 0);
    gtk_button_set_label(GTK_BUTTON(g_downloadChosen), count > 0 ? ("Tải " + std::to_string(count) + " bộ đã chọn").c_str() : "Chọn bộ để tải");
}

void removeItem(const DictionaryService::Item& item) {
    if (Ui::confirm(g_window, "Xóa bộ từ điển \"" + item.name + "\"?",
                    item.custom ? "Bộ từ điển tự nhập từ máy sẽ bị xóa khỏi VOpenKey AI. Bạn sẽ cần nhập lại tệp StarDict nếu muốn dùng sau này."
                                : "Dữ liệu ngoại tuyến của bộ từ điển này sẽ bị xóa khỏi máy. Bạn có thể tải lại bất cứ lúc nào từ danh mục.", "Xóa", true))
        DictionaryService::remove(item.id);
}

void refreshCatalog() {
    std::vector<DictionaryService::Item> items = DictionaryService::all();
    if (!g_seeded) {
        g_seeded = true;
        for (const DictionaryService::Item& item : items) {
            if (!item.installed && item.recommended)
                g_checked.insert(item.id);
        }
    }
    GtkAdjustment* scroll = gtk_list_box_get_adjustment(GTK_LIST_BOX(g_catalog));
    double position = scroll ? gtk_adjustment_get_value(scroll) : 0;
    Ui::clear(g_catalog);
    for (const DictionaryService::Item& item : items) {
        GtkWidget* line = Ui::row(10);
        gtk_container_set_border_width(GTK_CONTAINER(line), 8);
        std::string id = item.id;
        GtkWidget* mark;
        if (item.installed) {
            mark = gtk_switch_new();
            gtk_switch_set_active(GTK_SWITCH(mark), item.enabled);
            Ui::on(mark, "notify::active", [mark, id]() {
                bool on = gtk_switch_get_active(GTK_SWITCH(mark));
                Ui::later([id, on]() { DictionaryService::setEnabled(id, on); });
            });
            Ui::describe(mark, "Bật " + item.name);
        } else {
            mark = gtk_check_button_new();
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(mark), g_checked.count(id) > 0);
            gtk_widget_set_sensitive(mark, !item.downloading);
            Ui::on(mark, "toggled", [mark, id]() {
                if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(mark)))
                    g_checked.insert(id);
                else
                    g_checked.erase(id);
                updateDownloadButton();
            });
            Ui::describe(mark, "Chọn " + item.name);
        }
        gtk_widget_set_valign(mark, GTK_ALIGN_CENTER);
        gtk_widget_set_size_request(mark, 44, -1);
        Ui::add(line, mark);
        GtkWidget* texts = Ui::add(line, Ui::column(3), true);
        GtkWidget* title = Ui::add(texts, Ui::row(8));
        Ui::add(title, Ui::label(item.badge, "badge", false));
        GtkWidget* name = Ui::add(title, Ui::label(item.name + (item.recommended ? "  ★" : ""), "heading", false), true);
        gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
        Ui::add(title, Ui::label(item.status, "hint", false));
        if (item.downloading) {
            GtkWidget* bar = Ui::add(texts, gtk_progress_bar_new());
            gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(bar), item.progress);
        }
        GtkWidget* detail = Ui::add(texts, Ui::label(!item.error.empty() ? item.error : item.sizeText + " · " + item.license + " · " + item.description,
                                                     item.error.empty() ? "hint" : "error"));
        gtk_label_set_max_width_chars(GTK_LABEL(detail), 70);
        GtkWidget* action = item.downloading ? Ui::button("Hủy tải", [id]() { DictionaryService::cancel(id); })
                            : item.installed ? Ui::button("Xóa", [item]() { Ui::later([item]() { removeItem(item); }); })
                                             : Ui::button(item.error.empty() ? "Tải bộ này" : "Thử lại", [id]() { Ui::later([id]() { DictionaryService::download(id); }); });
        gtk_widget_set_valign(action, GTK_ALIGN_CENTER);
        Ui::add(line, action);
        gtk_container_add(GTK_CONTAINER(g_catalog), line);
        gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(gtk_widget_get_parent(line)), FALSE);
    }
    gtk_widget_show_all(g_catalog);
    updateDownloadButton();
    Ui::later([position]() {
        GtkAdjustment* scroll = gtk_list_box_get_adjustment(GTK_LIST_BOX(g_catalog));
        if (scroll)
            gtk_adjustment_set_value(scroll, position);
    });
}

void setManager(bool manager) {
    gtk_stack_set_visible_child_name(GTK_STACK(g_pages), manager ? "manager" : "lookup");
    gtk_button_set_label(GTK_BUTTON(g_managerButton), manager ? "Tra cứu" : "Bộ từ điển");
    gtk_widget_set_sensitive(g_search, !manager);
    Ui::setText(g_keys, manager ? "Hỗ trợ StarDict .zip/.ifo và FVDP .txt · Esc Đóng"
                                : "↑↓ Chọn · Ctrl+D Lưu · Ctrl+P Phát âm · Enter Chép · Esc Đóng");
    if (manager) {
        refreshCatalog();
    } else {
        rebuildFilters();
        reload();
        gtk_widget_grab_focus(g_search);
    }
    updateFooter();
}

void importFile() {
    std::string path = Ui::chooseFile(g_window, "Chọn tệp từ điển StarDict (.zip, .ifo) hoặc FVDP (.txt)", false, "", "Bộ từ điển (zip, ifo, txt)", "*.zip;*.ifo;*.txt");
    if (path.empty())
        return;
    g_banner = "Đang nhập & lập chỉ mục từ điển từ máy...";
    updateFooter();
    DictionaryService::import(path, [](bool, const std::string& message) {
        g_banner = message;
        updateFooter();
        Ui::after(5000, []() { g_banner.clear(); updateFooter(); });
    });
}

void serviceUpdated() {
    updateFooter();
    if (managing()) {
        refreshCatalog();
    } else {
        rebuildFilters();
        reload();
    }
}

void copyDefinition() {
    if (g_plain.empty())
        return;
    recordWord();
    Ui::setClipboardText(g_plain);
    gtk_button_set_label(GTK_BUTTON(g_copy), "Đã chép");
    Ui::after(1400, []() { gtk_button_set_label(GTK_BUTTON(g_copy), "Sao chép nghĩa"); });
}

void toggleSaved() {
    if (g_word.empty())
        return;
    recordWord();
    DictionaryService::userState().toggleFavorite(g_word, (double)(g_get_real_time() / 1000000));
    DictionaryService::saveUserState();
    updateSaveButton();
    if (g_showingSaved && Ui::textOf(g_search).empty())
        reload();
}

void speakWord() {
    if (!g_speakText.empty() && !speak(g_speakText))
        Ui::setText(g_footer, "Chưa có giọng đọc tiếng Anh. Cài gói speech-dispatcher hoặc espeak-ng.");
}

gboolean keyPressed(GtkWidget*, GdkEventKey* event, gpointer) {
    if (managing())
        return FALSE;
    bool control = (event->state & GDK_CONTROL_MASK) && !(event->state & (GDK_SHIFT_MASK | GDK_MOD1_MASK));
    if (control && (event->keyval == GDK_KEY_d || event->keyval == GDK_KEY_D)) {
        toggleSaved();
        return TRUE;
    }
    if (control && (event->keyval == GDK_KEY_p || event->keyval == GDK_KEY_P)) {
        speakWord();
        return TRUE;
    }
    if (!gtk_widget_has_focus(g_search))
        return FALSE;
    if (event->keyval == GDK_KEY_Down || event->keyval == GDK_KEY_Up) {
        int count = (int)g_hits.size();
        if (count > 0)
            selectResult(CLAMP(chosenResult() + (event->keyval == GDK_KEY_Down ? 1 : -1), 0, count - 1));
        return TRUE;
    }
    if (event->keyval == GDK_KEY_Return || event->keyval == GDK_KEY_KP_Enter) {
        copyDefinition();
        return TRUE;
    }
    return FALSE;
}

void create() {
    g_window = Ui::window("Từ điển VOpenKey AI", 780, 560);
    GtkWidget* page = Ui::column(8, 12);
    gtk_container_add(GTK_CONTAINER(g_window), page);

    GtkWidget* top = Ui::add(page, Ui::row());
    g_search = Ui::add(top, gtk_search_entry_new(), true);
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_search), "Nhập từ cần tra, không cần gõ dấu");
    Ui::describe(g_search, "Từ cần tra");
    g_managerButton = Ui::add(top, Ui::button("Bộ từ điển", []() { setManager(!managing()); }));

    g_pages = Ui::add(page, gtk_stack_new(), true);
    gtk_stack_set_homogeneous(GTK_STACK(g_pages), FALSE);

    //looking up
    GtkWidget* lookup = Ui::column(8);
    gtk_stack_add_named(GTK_STACK(g_pages), lookup, "lookup");
    g_filters = Ui::add(lookup, gtk_flow_box_new());
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(g_filters), GTK_SELECTION_NONE);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(g_filters), 12);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(g_filters), 4);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(g_filters), 4);
    GtkWidget* body = Ui::add(lookup, Ui::row(12), true);
    GtkWidget* left = Ui::add(body, Ui::column(6));
    gtk_widget_set_size_request(left, 260, -1);
    g_emptyBar = Ui::add(left, Ui::row(4));
    g_recentTab = Ui::add(g_emptyBar, Ui::button("Gần đây", []() { g_showingSaved = false; updateTabs(); reload(); }));
    g_savedTab = Ui::add(g_emptyBar, Ui::button("Đã lưu", []() { g_showingSaved = true; updateTabs(); reload(); }));
    g_clearRecent = Ui::button("Xóa lịch sử", []() {
        DictionaryService::userState().clearRecent();
        DictionaryService::saveUserState();
        reload();
    });
    gtk_box_pack_end(GTK_BOX(g_emptyBar), g_clearRecent, FALSE, FALSE, 0);
    g_results = gtk_list_box_new();
    Ui::describe(g_results, "Từ tìm thấy");
    Ui::add(left, Ui::scrolled(g_results), true);

    GtkWidget* right = Ui::add(body, Ui::column(6), true);
    GtkWidget* actions = Ui::add(right, Ui::row(6));
    g_header = Ui::add(actions, Ui::label("", "hint", false), true);
    gtk_label_set_ellipsize(GTK_LABEL(g_header), PANGO_ELLIPSIZE_END);
    g_save = Ui::add(actions, Ui::button("☆ Lưu", toggleSaved));
    g_speak = Ui::add(actions, Ui::button("Phát âm", speakWord));
    g_copy = Ui::add(actions, Ui::button("Sao chép nghĩa", copyDefinition));
    g_definition = Ui::textView(false);
    Ui::describe(g_definition, "Nghĩa của từ");
    GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(g_definition));
    gtk_text_buffer_create_tag(buffer, "title", "weight", PANGO_WEIGHT_BOLD, "scale", 1.5, NULL);
    gtk_text_buffer_create_tag(buffer, "bold", "weight", PANGO_WEIGHT_BOLD, NULL);
    gtk_text_buffer_create_tag(buffer, "italic", "style", PANGO_STYLE_ITALIC, NULL);
    gtk_text_buffer_create_tag(buffer, "small", "scale", 0.9, NULL);
    gtk_text_buffer_create_tag(buffer, "quiet", NULL);
    gtk_text_buffer_create_tag(buffer, "part", NULL);
    Ui::add(right, Ui::scrolled(g_definition), true);
    g_openManager = Ui::add(right, Ui::button("Mở Bộ từ điển", []() { setManager(true); }, "suggested-action"));
    gtk_widget_set_halign(g_openManager, GTK_ALIGN_CENTER);

    //the dictionaries
    GtkWidget* manager = Ui::column(8);
    gtk_stack_add_named(GTK_STACK(g_pages), manager, "manager");
    GtkWidget* bar = Ui::add(manager, Ui::row());
    Ui::add(bar, Ui::label("Chọn từ điển mở (ưu tiên Anh-Việt, Việt-Anh) hoặc nhập file StarDict:"), true);
    Ui::add(bar, Ui::button("Thêm từ máy...", importFile));
    g_downloadChosen = Ui::add(bar, Ui::button("Tải đã chọn", []() {
        std::set<std::string> chosen;
        chosen.swap(g_checked);
        for (const std::string& id : chosen)
            DictionaryService::download(id);
    }, "suggested-action"));
    g_catalog = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(g_catalog), GTK_SELECTION_NONE);
    Ui::describe(g_catalog, "Các bộ từ điển");
    Ui::add(manager, Ui::scrolled(g_catalog), true);

    GtkWidget* bottom = Ui::add(page, Ui::row());
    g_footer = Ui::add(bottom, Ui::label("", "hint", false), true);
    gtk_label_set_ellipsize(GTK_LABEL(g_footer), PANGO_ELLIPSIZE_END);
    g_keys = Ui::add(bottom, Ui::label("", "hint", false));

    Ui::on(g_search, "changed", []() {
        if (g_searchTimer)
            g_source_remove(g_searchTimer);
        g_searchTimer = g_timeout_add(90, [](gpointer) -> gboolean {
            g_searchTimer = 0;
            reload();
            return G_SOURCE_REMOVE;
        }, NULL);
    });
    Ui::on(g_search, "stop-search", []() { gtk_window_close(GTK_WINDOW(g_window)); });
    g_signal_connect(g_window, "key-press-event", G_CALLBACK(keyPressed), NULL);
    g_signal_connect(g_results, "row-selected", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow* row, gpointer) {
        if (!g_filling && row)
            display(gtk_list_box_row_get_index(row));
    }), NULL);
    Ui::on(g_window, "hide", stopSpeaking);
    Ui::on(g_window, "style-updated", colourTags);
    colourTags();
    updateTabs();
    DictionaryService::onUpdate(serviceUpdated);
}

} // namespace

namespace Dictionary {

void show(const std::string& text) {
    Front::remember();
    DictionaryService::start();
    if (!g_window)
        create();
    //a selection may be a whole paragraph: its first line, not too long
    std::string query = text.substr(0, text.find_first_of("\r\n"));
    if (g_utf8_strlen(query.c_str(), -1) > 100) {
        gchar* cut = g_utf8_substring(query.c_str(), 0, 100);
        query = cut;
        g_free(cut);
    }
    Ui::setText(g_search, query);
    gtk_editable_select_region(GTK_EDITABLE(g_search), 0, -1);
    Ui::present(g_window);
    setManager(!DictionaryService::hasInstalled());
}

void showManager() {
    show();
    setManager(true);
}

} // namespace Dictionary
