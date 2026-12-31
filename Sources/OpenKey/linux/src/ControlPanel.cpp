//
//  ControlPanel.cpp
//  VOpenKey AI, Linux
//
//  "Bảng điều khiển": the settings of the typing.
//
#include "Panels.h"
#include "App.h"
#include "Shortcut.h"
#include "Suggestion.h"
#include "Typing.h"
#include "Ui.h"

namespace {

GtkWidget* g_window = NULL;
GtkWidget *g_state, *g_choose, *g_status;
GtkWidget *g_inputType, *g_codeTable, *g_vietnamese, *g_english, *g_switchKey, *g_beep;

GtkWidget* option(GtkWidget* box, const char* text, const char* tip, int* variable, const char* setting, const Ui::Action& changed = Ui::Action()) {
    GtkWidget* check = Ui::add(box, Ui::check(text, variable, setting, changed));
    gtk_widget_set_tooltip_text(check, tip);
    return check;
}

const Shortcut::Entry& switchEntry() {
    for (const Shortcut::Entry& entry : Shortcut::entries()) {
        if (entry.shortcut == &vSwitchKeyStatus)
            return entry;
    }
    return Shortcut::entries()[0];
}

void refresh() {
    if (!g_window || !gtk_widget_get_visible(g_window))
        return;
    Typing::Status status = Typing::status();
    Ui::setStatus(g_state, status == Typing::Status::Ready ? "VOpenKey AI đang là bộ gõ của máy."
                         : status == Typing::Status::NotChosen ? "VOpenKey AI chưa phải là bộ gõ đang dùng, nên chưa gõ được tiếng Việt."
                         : "IBus chưa chạy. Mở \"Phương thức nhập\" (Input Method) trong cài đặt hệ thống, chọn IBus, rồi đăng xuất và đăng nhập lại.",
                  status == Typing::Status::Ready ? "success" : "warning");
    gtk_widget_set_visible(g_choose, status == Typing::Status::NotChosen);
    gtk_combo_box_set_active(GTK_COMBO_BOX(g_inputType), vInputType);
    gtk_combo_box_set_active(GTK_COMBO_BOX(g_codeTable), vCodeTable);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(vLanguage ? g_vietnamese : g_english), TRUE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_beep), (vSwitchKeyStatus & Shortcut::kBeep) != 0);
    if (!Shortcut::isRecording())
        gtk_button_set_label(GTK_BUTTON(g_switchKey), Shortcut::describe(vSwitchKeyStatus).c_str());
}

GtkWidget* labelled(GtkWidget* grid, int line, const char* text, GtkWidget* field) {
    GtkWidget* label = Ui::label(text);
    gtk_grid_attach(GTK_GRID(grid), label, 0, line, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), field, 1, line, 1, 1);
    gtk_widget_set_hexpand(field, TRUE);
    Ui::describe(field, text);
    return field;
}

GtkWidget* page(GtkWidget* tabs, const char* title) {
    GtkWidget* box = Ui::column(4, 14);
    gtk_notebook_append_page(GTK_NOTEBOOK(tabs), box, gtk_label_new(title));
    return box;
}

void build() {
    g_window = Ui::window(std::string(VOK_APP_NAME) + " " + App::version() + " - Bộ gõ Tiếng Việt", 560, -1, false);
    GtkWidget* all = Ui::column(12, 16);
    Ui::fill(g_window, all);

    GtkWidget* top = Ui::add(all, Ui::row(12));
    g_state = Ui::add(top, Ui::label(""), true);
    g_choose = Ui::add(top, Ui::button("Dùng VOpenKey AI để gõ", []() {
        Typing::chooseAsInputMethod([](bool ok) {
            Ui::setStatus(g_status, ok ? "" : "Không bật được bộ gõ. Hãy đăng xuất, đăng nhập lại rồi thử lần nữa.", "error");
        });
    }, "suggested-action"));
    gtk_widget_set_valign(g_choose, GTK_ALIGN_CENTER);

    Ui::add(all, Ui::heading("Điều khiển"));
    GtkWidget* grid = Ui::add(all, gtk_grid_new());
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
    g_inputType = labelled(grid, 0, "Kiểu gõ", Ui::combo({"Telex", "VNI", "Simple Telex"}, vInputType));
    Ui::on(g_inputType, "changed", []() {
        int chosen = gtk_combo_box_get_active(GTK_COMBO_BOX(g_inputType));
        if (chosen >= 0 && chosen != vInputType)
            App::setInputType(chosen);
    });
    g_codeTable = labelled(grid, 1, "Bảng mã", Ui::combo({"Unicode dựng sẵn", "TCVN3 (ABC)", "VNI Windows", "Unicode tổ hợp", "Vietnamese locale CP 1258"}, vCodeTable));
    Ui::on(g_codeTable, "changed", []() {
        int chosen = gtk_combo_box_get_active(GTK_COMBO_BOX(g_codeTable));
        if (chosen >= 0 && chosen != vCodeTable)
            App::setCodeTable(chosen);
    });
    GtkWidget* keys = Ui::row(12);
    g_switchKey = Ui::add(keys, Shortcut::field(switchEntry(), [](const std::string& text) { Ui::setStatus(g_status, text); }));
    g_beep = Ui::add(keys, gtk_check_button_new_with_label("Kêu Beep"));
    gtk_widget_set_tooltip_text(g_beep, "Kêu tiếng bíp mỗi khi chuyển chế độ gõ, không áp dụng với Loại trừ ứng dụng thông minh");
    Ui::on(g_beep, "toggled", []() {
        bool on = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(g_beep)) != FALSE;
        if (on != ((vSwitchKeyStatus & Shortcut::kBeep) != 0))
            Shortcut::save(switchEntry(), vSwitchKeyStatus ^ Shortcut::kBeep);
    });
    labelled(grid, 2, "Phím chuyển", keys);
    GtkWidget* modes = Ui::row(16);
    g_vietnamese = Ui::add(modes, gtk_radio_button_new_with_label(NULL, "Tiếng Việt"));
    g_english = Ui::add(modes, gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(g_vietnamese), "Tiếng Anh"));
    Ui::on(g_vietnamese, "toggled", []() {
        if ((gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(g_vietnamese)) != FALSE) != (vLanguage != 0))
            Typing::switchLanguage();
    });
    labelled(grid, 3, "Chế độ gõ", modes);

    GtkWidget* tabs = Ui::add(all, gtk_notebook_new());
    Ui::Action spelling = []() { vSetCheckSpelling(); };
    Ui::Action macros = []() { Suggestion::applySettings(); };
    GtkWidget* box = page(tabs, "Bộ gõ");
    option(box, "Kiểm tra chính tả", "Kiểm tra chính tả tương đối, hạn chế gõ sai từ, dễ gõ tiếng Anh hơn khi đang bật tiếng Việt", &vCheckSpelling, "vCheckSpelling", spelling);
    option(box, "Tự khôi phục phím với từ sai", "Từ nào sai tiếng Việt thì tự động phục hồi lại những phím đã gõ", &vRestoreIfWrongSpelling, "vRestoreIfWrongSpelling");
    option(box, "Tạm tắt chính tả bằng phím Ctrl", "Tạm tắt kiểm tra chính tả cho từ đang gõ, ví dụ Đắk Lắk, Krông. Từ tiếp theo lại được kiểm tra", &vTempOffSpelling, "vTempOffSpelling");
    option(box, "Cho phép \"z w j f\" làm phụ âm đầu", "Vẫn cho phép dùng các chữ z w f j làm phụ âm khi có bật kiểm tra chính tả", &vAllowConsonantZFWJ, "vAllowConsonantZFWJ", spelling);
    option(box, "Đặt dấu oà, uý (thay vì òa, úy)", "Bỏ dấu kiểu mới: \"hoà, thuý\" thay vì kiểu cũ: \"hòa, thúy\"", &vUseModernOrthography, "vUseModernOrthography");
    option(box, "Viết Hoa chữ cái đầu câu", "Tự động viết hoa sau dấu chấm ngắt câu và sau khi xuống dòng", &vUpperCaseFirstChar, "vUpperCaseFirstChar");
    option(box, "Loại trừ ứng dụng thông minh", "Nhớ tiếng Việt hay tiếng Anh cho từng chương trình và tự chuyển khi bạn đổi chương trình", &vUseSmartSwitchKey, "vUseSmartSwitchKey");
    option(box, "Tự ghi nhớ bảng mã theo ứng dụng", "Nhớ bảng mã đã dùng cho từng chương trình và tự chuyển sang bảng mã đó", &vRememberCode, "vRememberCode");
    option(box, "Cho phép gõ trong các ngôn ngữ khác", "Cho phép gõ tiếng Việt với các ngôn ngữ ngoài tiếng Anh", &vOtherLanguage, "vOtherLanguage");
    option(box, "Tạm tắt VOpenKey AI bằng phím Alt", "Bấm phím Alt thì VOpenKey AI tạm ngừng cho tới khi bạn gõ một từ mới", &vTempOffOpenKey, "vTempOffOpenKey");
    option(box, "Sửa lỗi gợi ý (trình duyệt)", "Sửa lỗi đúp từ trên thanh địa chỉ của trình duyệt", &vFixRecommendBrowser, "vFixRecommendBrowser");
    option(box, "Gõ có gạch chân", "Từ đang gõ có gạch chân và chỉ được ghi vào khi gõ xong. Bật khi một chương trình gõ bị mất hoặc lặp chữ", &vAlwaysPreedit, "vAlwaysPreedit",
           []() { Typing::resetWord(); });

    box = page(tabs, "Gõ tắt");
    option(box, "Gõ nhanh (cc=ch, gg=gi, nn=ng,...)", "Thay thế cc=ch, gg=gi, kk=kh, nn=ng, qq=qu, pp=ph, tt=th", &vQuickTelex, "vQuickTelex");
    option(box, "Gõ tắt phụ âm đầu: f→ph, j→gi, w→qu", "Ví dụ: fải→phải, jảng→giảng, wên→quên", &vQuickStartConsonant, "vQuickStartConsonant");
    option(box, "Gõ tắt phụ âm cuối: g→ng, h→nh, k→ch", "Ví dụ: trươg→trương, nhah→nhanh, bák→bách", &vQuickEndConsonant, "vQuickEndConsonant");
    option(box, "Cho phép gõ tắt", "Bật tính năng gõ tắt", &vUseMacro, "vUseMacro", macros);
    option(box, "Gõ tắt cả khi tắt gõ tiếng Việt", "Vẫn có thể gõ tắt khi bạn đang ở chế độ tiếng Anh", &vUseMacroInEnglishMode, "vUseMacroInEnglishMode", macros);
    option(box, "Tự động viết hoa theo phím tắt", "Ví dụ có gõ tắt \"ko = không\": gõ \"KO\" thành \"KHÔNG\", gõ \"Ko\" thành \"Không\"", &vAutoCapsMacro, "vAutoCapsMacro", macros);
    GtkWidget* table = Ui::add(box, Ui::button("Bảng gõ tắt...", []() { App::run(App::OpenMacros); }));
    gtk_widget_set_halign(table, GTK_ALIGN_START);

    box = page(tabs, "Hệ thống");
    option(box, "Bật bảng này khi khởi động", "Hiện bảng điều khiển mỗi lần chạy VOpenKey AI", &vShowOnStartup, "vShowOnStartup");
    option(box, "Khởi động cùng Linux", "Tự chạy VOpenKey AI khi bạn đăng nhập", &vRunAtStartup, "vRunAtStartup", []() { App::setRunAtStartup(vRunAtStartup != 0); });
    option(box, "Biểu tượng hiện đại", "Biểu tượng một màu trắng trên thanh hệ thống, cho thanh nền tối", &vUseWhiteIcon, "vUseWhiteIcon");
    option(box, "Thông báo khi bật/tắt Caps Lock", "Hiện một dòng thông báo ngắn trên màn hình", &vCapsLockToast, "vCapsLockToast");
    option(box, "Tự động kiểm tra bản mới", "Kiểm tra bản mới khi khởi động VOpenKey AI, rồi vài giờ một lần", &vCheckNewVersion, "vCheckNewVersion");
    GtkWidget* buttons = Ui::add(box, Ui::row(8));
    Ui::add(buttons, Ui::button("Kiểm tra bản mới...", []() { Updater::checkNow(g_window); }));
    Ui::add(buttons, Ui::button("Mã nguồn...", []() { App::openUri("https://github.com/ntanvinh/OpenKey"); }));

    g_status = Ui::add(all, Ui::label("", "hint"));
    GtkWidget* bottom = Ui::add(all, Ui::row(8));
    Ui::add(bottom, Ui::button("Tắt VOpenKey AI", []() { App::run(App::Quit); }));
    Ui::add(bottom, Ui::button("Cài đặt gốc", []() {
        if (Ui::confirm(g_window, "Cài đặt gốc", "Bạn có chắc chắn muốn thiết lập lại cài đặt gốc?", "Thiết lập lại", true))
            App::resetTypingSettings();
    }));
    GtkWidget* close = Ui::button("Đóng", []() { gtk_window_close(GTK_WINDOW(g_window)); });
    gtk_box_pack_end(GTK_BOX(bottom), close, FALSE, FALSE, 0);
    App::onChange(refresh);
}

} // namespace

namespace Panels {

void showControlPanel() {
    if (!g_window)
        build();
    Ui::setStatus(g_status, "");
    Ui::present(g_window);
    refresh();
}

} // namespace Panels
