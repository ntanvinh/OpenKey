//
//  About.cpp
//  VOpenKey AI, Linux
//
//  The donate window and the one that says who made the program.
//
#include "Panels.h"
#include "App.h"
#include "Ui.h"
#include "../../engine/DonationInfo.h"

namespace {

GtkWidget* g_donation = NULL;
GtkWidget *g_ask, *g_thanks, *g_notice;

void addValue(GtkWidget* grid, int line, const std::string& label, const std::string& value, bool copy) {
    gtk_grid_attach(GTK_GRID(grid), Ui::label(label, "hint"), 0, line * 2, 2, 1);
    GtkWidget* text = Ui::label(value, "heading");
    gtk_label_set_selectable(GTK_LABEL(text), TRUE);
    gtk_widget_set_can_focus(text, FALSE);
    gtk_widget_set_hexpand(text, TRUE);
    gtk_grid_attach(GTK_GRID(grid), text, 0, line * 2 + 1, 1, 1);
    if (!copy)
        return;
    GtkWidget* button = Ui::button("Sao chép", [label, value]() {
        Ui::setClipboardText(value);
        Ui::setStatus(g_notice, "Đã sao chép: " + label + ".", "success");
    });
    Ui::describe(button, "Sao chép " + label);
    gtk_grid_attach(GTK_GRID(grid), button, 1, line * 2 + 1, 1, 1);
}

GtkWidget* valueGrid() {
    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 3);
    gtk_widget_set_valign(grid, GTK_ALIGN_CENTER);
    return grid;
}

void showThanks(bool thanks) {
    gtk_widget_set_visible(g_ask, !thanks);
    gtk_widget_set_visible(g_thanks, thanks);
    gtk_window_set_title(GTK_WINDOW(g_donation), thanks ? "Cảm ơn bạn - VOpenKey AI" : "Ủng hộ VOpenKey AI");
    gtk_window_resize(GTK_WINDOW(g_donation), 560, 1);
}

void buildDonation() {
    g_donation = Ui::window("Ủng hộ VOpenKey AI", 560, -1, false);
    GtkWidget* both = Ui::column(0, 20);
    Ui::fill(g_donation, both);

    g_ask = Ui::add(both, Ui::column(12));
    Ui::add(g_ask, Ui::label("Một chút ủng hộ, thêm nhiều động lực.", "title"));
    Ui::add(g_ask, Ui::label("Nếu VOpenKey AI giúp bạn gõ và viết thuận tiện hơn, bạn có thể góp sức để app tiếp tục phát triển.", "hint"));
    GtkWidget* tabs = Ui::add(g_ask, gtk_notebook_new());

    GtkWidget* bank = Ui::row(20);
    gtk_container_set_border_width(GTK_CONTAINER(bank), 14);
    GtkWidget* code = Ui::add(bank, Ui::column(6));
    GdkPixbuf* picture = gdk_pixbuf_new_from_resource("/vn/io/lssoft/vopenkey/donation-qr.bmp", NULL);
    if (picture) {
        //one pixel for a module: enlarged by a whole number, without smoothing, on white whatever the theme is
        int factor = 200 / gdk_pixbuf_get_width(picture) + 1;
        GdkPixbuf* large = gdk_pixbuf_scale_simple(picture, gdk_pixbuf_get_width(picture) * factor, gdk_pixbuf_get_height(picture) * factor, GDK_INTERP_NEAREST);
        GtkWidget* image = Ui::add(code, gtk_image_new_from_pixbuf(large));
        Ui::describe(image, "Mã VietQR chuyển khoản ủng hộ VOpenKey AI: " VOK_DONATION_BANK_NAME " " VOK_DONATION_ACCOUNT_NO ", người nhận " VOK_DONATION_ACCOUNT_NAME);
        g_object_unref(large);
        g_object_unref(picture);
    }
    GtkWidget* caption = Ui::add(code, Ui::label("Quét bằng app ngân hàng và nhập số tiền bạn muốn ủng hộ.", "hint"));
    gtk_label_set_max_width_chars(GTK_LABEL(caption), 28);
    GtkWidget* grid = Ui::add(bank, valueGrid(), true);
    addValue(grid, 0, "Ngân hàng", VOK_DONATION_BANK_NAME, false);
    addValue(grid, 1, "Số tài khoản", VOK_DONATION_ACCOUNT_NO, true);
    addValue(grid, 2, "Người nhận", VOK_DONATION_ACCOUNT_NAME, false);
    addValue(grid, 3, "Nội dung chuyển khoản", VOK_DONATION_NOTE, true);
    gtk_notebook_append_page(GTK_NOTEBOOK(tabs), bank, gtk_label_new("Việt Nam"));

    GtkWidget* abroad = Ui::column(12, 14);
    grid = Ui::add(abroad, valueGrid());
    addValue(grid, 0, "Người nhận (PayPal)", VOK_DONATION_PAYPAL_NAME, false);
    addValue(grid, 1, "Liên kết thanh toán", VOK_DONATION_PAYPAL_URL, true);
    gtk_widget_set_halign(Ui::add(abroad, Ui::button("Mở PayPal", []() { App::openUri(VOK_DONATION_PAYPAL_URL); })), GTK_ALIGN_START);
    Ui::add(abroad, Ui::label("Chọn số tiền tùy ý trên PayPal. Liên kết mở trong trình duyệt và cần có internet.", "hint"));
    gtk_notebook_append_page(GTK_NOTEBOOK(tabs), abroad, gtk_label_new("Quốc tế"));
    Ui::on(tabs, "switch-page", []() {
        if (g_notice)
            Ui::setStatus(g_notice, "");
    });

    g_notice = Ui::add(g_ask, Ui::label("", "hint"));
    Ui::add(g_ask, Ui::label("Sau khi ủng hộ, hãy xác nhận để ẩn mục Ủng hộ khỏi menu. App tin vào xác nhận của bạn và không đối soát giao dịch.", "hint"));
    GtkWidget* bottom = Ui::add(g_ask, Ui::row(8));
    gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Tôi đã ủng hộ", []() {
        APP_SET_DATA(vDonationAcknowledged, 1);
        App::changed();
        showThanks(true);
    }, "suggested-action"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Đóng", []() { gtk_window_close(GTK_WINDOW(g_donation)); }), FALSE, FALSE, 0);

    g_thanks = Ui::add(both, Ui::column(12));
    Ui::add(g_thanks, Ui::label("Cảm ơn bạn đã ủng hộ!", "title"));
    Ui::add(g_thanks, Ui::label("Sự ủng hộ của bạn giúp VOpenKey AI tiếp tục phát triển. Mục Ủng hộ đã được ẩn khỏi menu của biểu tượng khay; "
                                "bạn vẫn mở lại được ở \"Gợi ý, snippet và công cụ...\"."));
    bottom = Ui::add(g_thanks, Ui::row(8));
    Ui::add(bottom, Ui::button("Bấm nhầm? Hoàn tác", []() {
        APP_SET_DATA(vDonationAcknowledged, 0);
        App::changed();
        showThanks(false);
    }));
    gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Xong", []() { gtk_window_close(GTK_WINDOW(g_donation)); }, "suggested-action"), FALSE, FALSE, 0);
}

GtkWidget* webLink(const char* uri, const char* text) {
    GtkWidget* label = Ui::label("");
    gtk_label_set_markup(GTK_LABEL(label), ("<a href=\"" + std::string(uri) + "\">" + Ui::escaped(text) + "</a>").c_str());
    return label;
}

} // namespace

namespace Panels {

void showDonation() {
    if (!g_donation)
        buildDonation();
    Ui::setStatus(g_notice, "");
    Ui::present(g_donation);
    showThanks(vDonationAcknowledged != 0);
}

void showAbout() {
    static GtkWidget* window = NULL;
    if (!window) {
        window = Ui::window("Giới thiệu VOpenKey AI", 440, -1, false);
        GtkWidget* all = Ui::column(10, 20);
        gtk_container_add(GTK_CONTAINER(window), all);
        GtkWidget* top = Ui::add(all, Ui::row(16));
        GdkPixbuf* icon = gdk_pixbuf_new_from_resource_at_scale("/vn/io/lssoft/vopenkey/vopenkey.png", 72, 72, TRUE, NULL);
        Ui::add(top, gtk_image_new_from_pixbuf(icon));
        if (icon)
            g_object_unref(icon);
        GtkWidget* names = Ui::add(top, Ui::column(4), true);
        gtk_widget_set_valign(names, GTK_ALIGN_CENTER);
        Ui::add(names, Ui::label(VOK_APP_NAME, "title"));
        Ui::add(names, Ui::label("Phiên bản " + App::version() + " cho Linux", "hint"));
        Ui::add(names, Ui::label("Bộ gõ Tiếng Việt nguồn mở đa nền tảng"));
        const struct { const char* label; const char* uri; const char* text; } lines[] = {
            {"Mã nguồn:", "https://github.com/ntanvinh/OpenKey", "github.com/ntanvinh/OpenKey"},
            {"Bản phát hành:", "https://github.com/ntanvinh/OpenKey/releases", "github.com/ntanvinh/OpenKey/releases"},
            {"Phát triển bởi:", "https://lssoft.io.vn", "LSSoft - lssoft.io.vn"},
            {"Liên hệ:", "mailto:lssoft.adm@gmail.com", "lssoft.adm@gmail.com"},
        };
        GtkWidget* grid = Ui::add(all, gtk_grid_new());
        gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
        gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
        for (int i = 0; i < 4; i++) {
            gtk_grid_attach(GTK_GRID(grid), Ui::label(lines[i].label), 0, i, 1, 1);
            gtk_grid_attach(GTK_GRID(grid), webLink(lines[i].uri, lines[i].text), 1, i, 1, 1);
        }
        Ui::add(all, Ui::label("Dựa trên OpenKey, Mai Vũ Tuyên © 2019. Giấy phép GPL.", "hint"));
        GtkWidget* bottom = Ui::add(all, Ui::row(8));
        gtk_box_pack_end(GTK_BOX(bottom), Ui::button("Đóng", []() { gtk_window_close(GTK_WINDOW(window)); }), FALSE, FALSE, 0);
        Ui::add(bottom, Ui::button("Kiểm tra bản mới...", []() { Updater::checkNow(window); }));
    }
    Ui::present(window);
}

} // namespace Panels
