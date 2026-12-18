#include "toolkit_window.h"
#include "core/charset_converter.h"

#include <string>

namespace unikey {

namespace {

struct ToolkitWidgets {
    GtkWidget* window = nullptr;
    GtkComboBoxText* combo_src = nullptr;
    GtkComboBoxText* combo_dst = nullptr;
    GtkComboBoxText* combo_case = nullptr;
    GtkToggleButton* chk_strip_accents = nullptr;
    GtkTextView* text_view = nullptr;
    bool quit_on_close = false;
};

std::string apply_toolkit_transform(const std::string& input, ToolkitWidgets* w) {
    Charset src = static_cast<Charset>(gtk_combo_box_get_active(GTK_COMBO_BOX(w->combo_src)));
    Charset dst = static_cast<Charset>(gtk_combo_box_get_active(GTK_COMBO_BOX(w->combo_dst)));

    // Convert to UTF-8 first for text transformations
    std::string utf8 = CharsetConverter::convert(input, src, Charset::Unicode);

    if (gtk_toggle_button_get_active(w->chk_strip_accents)) {
        utf8 = CharsetConverter::strip_accents(utf8);
    }

    int case_mode = gtk_combo_box_get_active(GTK_COMBO_BOX(w->combo_case));
    switch (case_mode) {
        case 1: utf8 = CharsetConverter::to_uppercase(utf8); break;
        case 2: utf8 = CharsetConverter::to_lowercase(utf8); break;
        case 3: utf8 = CharsetConverter::to_title_case(utf8); break;
        case 4: utf8 = CharsetConverter::to_sentence_case(utf8); break;
        default: break;
    }

    return CharsetConverter::from_utf8(utf8, dst);
}

void on_convert_clipboard(GtkButton*, gpointer data) {
    auto* w = static_cast<ToolkitWidgets*>(data);
    GtkClipboard* cb = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gchar* text = gtk_clipboard_wait_for_text(cb);
    if (!text) {
        GtkWidget* dlg = gtk_message_dialog_new(
            GTK_WINDOW(w->window), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
            "Clipboard đang trống hoặc không chứa văn bản.");
        gtk_dialog_run(GTK_DIALOG(dlg));
        gtk_widget_destroy(dlg);
        return;
    }

    std::string converted = apply_toolkit_transform(text, w);
    g_free(text);

    gtk_clipboard_set_text(cb, converted.c_str(), static_cast<gint>(converted.size()));
    gtk_clipboard_store(cb);

    GtkTextBuffer* buf = gtk_text_view_get_buffer(w->text_view);
    gtk_text_buffer_set_text(buf, converted.c_str(), static_cast<gint>(converted.size()));

    GtkWidget* dlg = gtk_message_dialog_new(
        GTK_WINDOW(w->window), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
        "Đã chuyển mã thành công nội dung Clipboard!");
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

void on_convert_text_box(GtkButton*, gpointer data) {
    auto* w = static_cast<ToolkitWidgets*>(data);
    GtkTextBuffer* buf = gtk_text_view_get_buffer(w->text_view);
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(buf, &start, &end);
    gchar* text = gtk_text_buffer_get_text(buf, &start, &end, FALSE);
    if (!text) return;

    std::string converted = apply_toolkit_transform(text, w);
    g_free(text);
    gtk_text_buffer_set_text(buf, converted.c_str(), static_cast<gint>(converted.size()));
}

} // namespace

GtkWidget* create_toolkit_window(bool quit_on_close) {
    auto* w = new ToolkitWidgets();
    w->quit_on_close = quit_on_close;

    w->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(w->window), "Vuz Unikey - Công cụ chuyển mã");
    gtk_window_set_default_size(GTK_WINDOW(w->window), 440, 380);
    gtk_container_set_border_width(GTK_CONTAINER(w->window), 12);

    g_signal_connect(w->window, "destroy", G_CALLBACK(+[](GtkWidget*, gpointer data) {
        auto* tw = static_cast<ToolkitWidgets*>(data);
        bool should_quit = tw->quit_on_close;
        delete tw;
        if (should_quit) gtk_main_quit();
    }), w);

    GtkWidget* main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_add(GTK_CONTAINER(w->window), main_box);

    GtkWidget* help_button = gtk_menu_button_new();
    gtk_button_set_label(GTK_BUTTON(help_button), "?");
    gtk_widget_set_tooltip_text(help_button, "Hướng dẫn chuyển mã");
    atk_object_set_name(gtk_widget_get_accessible(help_button), "Hướng dẫn chuyển mã");
    gtk_widget_set_halign(help_button, GTK_ALIGN_END);
    gtk_box_pack_start(GTK_BOX(main_box), help_button, FALSE, FALSE, 0);

    GtkWidget* help_popover = gtk_popover_new(help_button);
    GtkWidget* help = gtk_label_new(
        "Chọn bảng mã của văn bản và bảng mã muốn chuyển sang. "
        "Để chỉ đổi hoa/thường hoặc bỏ dấu trong văn bản Unicode, chọn Unicode ở cả hai mục.\n\n"
        "Dán văn bản vào ô bên dưới rồi chọn «Chuyển văn bản ở trên» để xem kết quả. "
        "Hoặc sao chép văn bản, chọn «Chuyển mã Clipboard» rồi dán kết quả vào ứng dụng cần dùng.");
    gtk_label_set_xalign(GTK_LABEL(help), 0.0);
    gtk_label_set_line_wrap(GTK_LABEL(help), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(help), 44);
    gtk_container_set_border_width(GTK_CONTAINER(help_popover), 12);
    gtk_container_add(GTK_CONTAINER(help_popover), help);
    gtk_widget_show(help);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(help_button), help_popover);

    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_box_pack_start(GTK_BOX(main_box), grid, FALSE, FALSE, 0);

    auto populate_charsets = [](GtkComboBoxText* cb) {
        gtk_combo_box_text_append_text(cb, "Unicode (UTF-8)");
        gtk_combo_box_text_append_text(cb, "TCVN3 (ABC)");
        gtk_combo_box_text_append_text(cb, "VNI Windows");
        gtk_combo_box_text_append_text(cb, "Unicode Tổ hợp (NFD)");
    };

    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Bảng mã nguồn:"), 0, 0, 1, 1);
    w->combo_src = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    populate_charsets(w->combo_src);
    gtk_combo_box_set_active(GTK_COMBO_BOX(w->combo_src), 1); // TCVN3 default
    gtk_widget_set_hexpand(GTK_WIDGET(w->combo_src), TRUE);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(w->combo_src), 1, 0, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Bảng mã đích:"), 0, 1, 1, 1);
    w->combo_dst = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    populate_charsets(w->combo_dst);
    gtk_combo_box_set_active(GTK_COMBO_BOX(w->combo_dst), 0); // Unicode default
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(w->combo_dst), 1, 1, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Đổi kiểu chữ:"), 0, 2, 1, 1);
    w->combo_case = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_combo_box_text_append_text(w->combo_case, "Không đổi");
    gtk_combo_box_text_append_text(w->combo_case, "CHỮ HOA (UPPERCASE)");
    gtk_combo_box_text_append_text(w->combo_case, "chữ thường (lowercase)");
    gtk_combo_box_text_append_text(w->combo_case, "Hoa Đầu Mỗi Từ (Title Case)");
    gtk_combo_box_text_append_text(w->combo_case, "Hoa đầu câu (Sentence case)");
    gtk_combo_box_set_active(GTK_COMBO_BOX(w->combo_case), 0);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(w->combo_case), 1, 2, 1, 1);

    w->chk_strip_accents = GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Loại bỏ dấu tiếng Việt"));
    gtk_box_pack_start(GTK_BOX(main_box), GTK_WIDGET(w->chk_strip_accents), FALSE, FALSE, 0);

    // Text preview/input area
    GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    w->text_view = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_wrap_mode(w->text_view, GTK_WRAP_WORD_CHAR);
    gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(w->text_view));
    gtk_box_pack_start(GTK_BOX(main_box), scroll, TRUE, TRUE, 0);

    // Action buttons
    GtkWidget* btn_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(main_box), btn_box, FALSE, FALSE, 0);

    GtkWidget* btn_text = gtk_button_new_with_label("Chuyển văn bản ở trên");
    g_signal_connect(btn_text, "clicked", G_CALLBACK(on_convert_text_box), w);
    gtk_box_pack_start(GTK_BOX(btn_box), btn_text, FALSE, FALSE, 0);

    GtkWidget* btn_clip = gtk_button_new_with_label("Chuyển mã Clipboard");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_clip), "suggested-action");
    g_signal_connect(btn_clip, "clicked", G_CALLBACK(on_convert_clipboard), w);
    gtk_box_pack_end(GTK_BOX(btn_box), btn_clip, FALSE, FALSE, 0);

    return w->window;
}

} // namespace unikey
