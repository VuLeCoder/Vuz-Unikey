#include "settings_window.h"
#include "toolkit_window.h"
#include "core/config_manager.h"

#include <cstdlib>
#include <string>
#include <unordered_map>

namespace unikey {

namespace {

struct SettingsWidgets {
    GtkWidget* window = nullptr;
    GtkComboBoxText* combo_charset = nullptr;
    GtkComboBoxText* combo_input_method = nullptr;
    GtkComboBoxText* combo_output_mode = nullptr;
    GtkRadioButton* radio_ctrl_shift = nullptr;
    GtkRadioButton* radio_alt_z = nullptr;

    GtkToggleButton* chk_modern_tone = nullptr;
    GtkToggleButton* chk_free_tone = nullptr;
    GtkToggleButton* chk_spell_check = nullptr;
    GtkToggleButton* chk_auto_restore = nullptr;
    GtkToggleButton* chk_macro_enabled = nullptr;

    GtkListStore* macro_store = nullptr;
    GtkTreeView* macro_view = nullptr;
    GtkEntry* entry_macro_key = nullptr;
    GtkEntry* entry_macro_val = nullptr;
};

void notify_engine_reload() {
    int ret = std::system("pkill -USR1 -f ibus-engine-unikey-ubuntu >/dev/null 2>&1");
    (void)ret;
}

void on_add_macro(GtkButton*, gpointer data) {
    auto* w = static_cast<SettingsWidgets*>(data);
    const char* k = gtk_entry_get_text(w->entry_macro_key);
    const char* v = gtk_entry_get_text(w->entry_macro_val);
    if (!k || k[0] == '\0' || !v || v[0] == '\0') return;

    GtkTreeIter iter;
    gtk_list_store_append(w->macro_store, &iter);
    gtk_list_store_set(w->macro_store, &iter, 0, k, 1, v, -1);

    gtk_entry_set_text(w->entry_macro_key, "");
    gtk_entry_set_text(w->entry_macro_val, "");
}

void on_remove_macro(GtkButton*, gpointer data) {
    auto* w = static_cast<SettingsWidgets*>(data);
    GtkTreeSelection* sel = gtk_tree_view_get_selection(w->macro_view);
    GtkTreeModel* model = nullptr;
    GtkTreeIter iter;
    if (gtk_tree_selection_get_selected(sel, &model, &iter)) {
        gtk_list_store_remove(w->macro_store, &iter);
    }
}

void on_open_toolkit(GtkButton*, gpointer) {
    GtkWidget* tk = create_toolkit_window();
    gtk_widget_show_all(tk);
}

void on_save_clicked(GtkButton*, gpointer data) {
    auto* w = static_cast<SettingsWidgets*>(data);
    UnikeyConfig cfg = ConfigManager::load_config();

    cfg.charset = static_cast<Charset>(gtk_combo_box_get_active(GTK_COMBO_BOX(w->combo_charset)));
    cfg.input_method = static_cast<InputMethod>(gtk_combo_box_get_active(GTK_COMBO_BOX(w->combo_input_method)));
    cfg.output_mode = static_cast<OutputMode>(gtk_combo_box_get_active(GTK_COMBO_BOX(w->combo_output_mode)));
    cfg.toggle_hotkey = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(w->radio_ctrl_shift))
                            ? ToggleHotkey::CtrlShift
                            : ToggleHotkey::AltZ;

    cfg.modern_tone = gtk_toggle_button_get_active(w->chk_modern_tone);
    cfg.free_tone = gtk_toggle_button_get_active(w->chk_free_tone);
    cfg.spell_check = gtk_toggle_button_get_active(w->chk_spell_check);
    cfg.auto_restore_non_vn = gtk_toggle_button_get_active(w->chk_auto_restore);
    cfg.macro_enabled = gtk_toggle_button_get_active(w->chk_macro_enabled);

    ConfigManager::save_config(cfg);

    // Save macros
    std::unordered_map<std::string, std::string> macros;
    GtkTreeIter iter;
    gboolean valid = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(w->macro_store), &iter);
    while (valid) {
        gchar* k = nullptr;
        gchar* v = nullptr;
        gtk_tree_model_get(GTK_TREE_MODEL(w->macro_store), &iter, 0, &k, 1, &v, -1);
        if (k && v) {
            macros[k] = v;
        }
        g_free(k);
        g_free(v);
        valid = gtk_tree_model_iter_next(GTK_TREE_MODEL(w->macro_store), &iter);
    }
    ConfigManager::save_macros(macros);
    notify_engine_reload();

    GtkWidget* dlg = gtk_message_dialog_new(
        GTK_WINDOW(w->window),
        GTK_DIALOG_MODAL,
        GTK_MESSAGE_INFO,
        GTK_BUTTONS_OK,
        "Đã lưu cấu hình và áp dụng cho bộ gõ Unikey Ubuntu!");
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

} // namespace

GtkWidget* create_settings_window() {
    auto* w = new SettingsWidgets();
    UnikeyConfig cfg = ConfigManager::load_config();
    auto macros = ConfigManager::load_macros();

    w->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(w->window), "Unikey Ubuntu - Bảng điều khiển");
    gtk_window_set_default_size(GTK_WINDOW(w->window), 460, 440);
    gtk_container_set_border_width(GTK_CONTAINER(w->window), 12);

    g_signal_connect(w->window, "destroy", G_CALLBACK(+[](GtkWidget*, gpointer data) {
        delete static_cast<SettingsWidgets*>(data);
        gtk_main_quit();
    }), w);

    GtkWidget* main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_add(GTK_CONTAINER(w->window), main_box);

    GtkWidget* notebook = gtk_notebook_new();
    gtk_box_pack_start(GTK_BOX(main_box), notebook, TRUE, TRUE, 0);

    // --- Tab 1: General ---
    GtkWidget* tab1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(tab1), 12);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab1, gtk_label_new("Điều khiển chính"));

    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_box_pack_start(GTK_BOX(tab1), grid, FALSE, FALSE, 0);

    // Charset
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Bảng mã:"), 0, 0, 1, 1);
    w->combo_charset = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_combo_box_text_append_text(w->combo_charset, "Unicode (UTF-8 dựng sẵn)");
    gtk_combo_box_text_append_text(w->combo_charset, "TCVN3 (ABC)");
    gtk_combo_box_text_append_text(w->combo_charset, "VNI Windows");
    gtk_combo_box_text_append_text(w->combo_charset, "Unicode Tổ hợp (NFD)");
    gtk_combo_box_set_active(GTK_COMBO_BOX(w->combo_charset), static_cast<int>(cfg.charset));
    gtk_widget_set_hexpand(GTK_WIDGET(w->combo_charset), TRUE);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(w->combo_charset), 1, 0, 1, 1);

    // Input method
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Kiểu gõ:"), 0, 1, 1, 1);
    w->combo_input_method = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_combo_box_text_append_text(w->combo_input_method, "Telex");
    gtk_combo_box_text_append_text(w->combo_input_method, "VNI");
    gtk_combo_box_text_append_text(w->combo_input_method, "VIQR");
    gtk_combo_box_set_active(GTK_COMBO_BOX(w->combo_input_method), static_cast<int>(cfg.input_method));
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(w->combo_input_method), 1, 1, 1, 1);

    // Output mode (No-underline!)
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Chế độ gõ:"), 0, 2, 1, 1);
    w->combo_output_mode = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_combo_box_text_append_text(w->combo_output_mode, "Trực tiếp - Không gạch chân (Hybrid uinput/XTest)");
    gtk_combo_box_text_append_text(w->combo_output_mode, "IBus Surrounding Text (Không gạch chân)");
    gtk_combo_box_text_append_text(w->combo_output_mode, "IBus Forward Key (Không gạch chân)");
    gtk_combo_box_text_append_text(w->combo_output_mode, "Preedit (Có gạch chân truyền thống)");
    gtk_combo_box_set_active(GTK_COMBO_BOX(w->combo_output_mode), static_cast<int>(cfg.output_mode));
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(w->combo_output_mode), 1, 2, 1, 1);

    // Hotkey frame
    GtkWidget* hk_frame = gtk_frame_new("Phím chuyển Anh / Việt");
    gtk_box_pack_start(GTK_BOX(tab1), hk_frame, FALSE, FALSE, 4);
    GtkWidget* hk_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_container_set_border_width(GTK_CONTAINER(hk_box), 8);
    gtk_container_add(GTK_CONTAINER(hk_frame), hk_box);

    w->radio_ctrl_shift = GTK_RADIO_BUTTON(gtk_radio_button_new_with_label(nullptr, "Ctrl + Shift"));
    w->radio_alt_z = GTK_RADIO_BUTTON(gtk_radio_button_new_with_label_from_widget(w->radio_ctrl_shift, "Alt + Z"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(
        cfg.toggle_hotkey == ToggleHotkey::CtrlShift ? w->radio_ctrl_shift : w->radio_alt_z), TRUE);
    gtk_box_pack_start(GTK_BOX(hk_box), GTK_WIDGET(w->radio_ctrl_shift), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hk_box), GTK_WIDGET(w->radio_alt_z), FALSE, FALSE, 0);

    // Advanced checkboxes
    GtkWidget* opt_frame = gtk_frame_new("Tùy chọn bỏ dấu & chính tả");
    gtk_box_pack_start(GTK_BOX(tab1), opt_frame, FALSE, FALSE, 4);
    GtkWidget* opt_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_container_set_border_width(GTK_CONTAINER(opt_box), 8);
    gtk_container_add(GTK_CONTAINER(opt_frame), opt_box);

    w->chk_modern_tone = GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Đặt dấu kiểu mới (òa, óe, úy thay vì oà, oé, uý)"));
    w->chk_free_tone = GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Cho phép đặt dấu tự do"));
    w->chk_spell_check = GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Bật kiểm tra chính tả tiếng Việt"));
    w->chk_auto_restore = GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Tự động khôi phục phím với từ sai (từ tiếng Anh)"));
    w->chk_macro_enabled = GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Cho phép gõ tắt (Macro)"));

    gtk_toggle_button_set_active(w->chk_modern_tone, cfg.modern_tone);
    gtk_toggle_button_set_active(w->chk_free_tone, cfg.free_tone);
    gtk_toggle_button_set_active(w->chk_spell_check, cfg.spell_check);
    gtk_toggle_button_set_active(w->chk_auto_restore, cfg.auto_restore_non_vn);
    gtk_toggle_button_set_active(w->chk_macro_enabled, cfg.macro_enabled);

    gtk_box_pack_start(GTK_BOX(opt_box), GTK_WIDGET(w->chk_modern_tone), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(opt_box), GTK_WIDGET(w->chk_free_tone), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(opt_box), GTK_WIDGET(w->chk_spell_check), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(opt_box), GTK_WIDGET(w->chk_auto_restore), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(opt_box), GTK_WIDGET(w->chk_macro_enabled), FALSE, FALSE, 0);

    // --- Tab 2: Macros ---
    GtkWidget* tab2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(tab2), 12);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab2, gtk_label_new("Bảng gõ tắt"));

    w->macro_store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
    for (const auto& [k, v] : macros) {
        GtkTreeIter iter;
        gtk_list_store_append(w->macro_store, &iter);
        gtk_list_store_set(w->macro_store, &iter, 0, k.c_str(), 1, v.c_str(), -1);
    }

    w->macro_view = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(w->macro_store)));
    gtk_tree_view_append_column(w->macro_view, gtk_tree_view_column_new_with_attributes(
        "Từ viết tắt", gtk_cell_renderer_text_new(), "text", 0, nullptr));
    gtk_tree_view_append_column(w->macro_view, gtk_tree_view_column_new_with_attributes(
        "Nội dung thay thế", gtk_cell_renderer_text_new(), "text", 1, nullptr));

    GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(w->macro_view));
    gtk_box_pack_start(GTK_BOX(tab2), scroll, TRUE, TRUE, 0);

    GtkWidget* add_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    w->entry_macro_key = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_placeholder_text(w->entry_macro_key, "Viết tắt (vd: dc)");
    w->entry_macro_val = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_placeholder_text(w->entry_macro_val, "Thay thế (vd: được)");
    GtkWidget* btn_add = gtk_button_new_with_label("Thêm");
    GtkWidget* btn_del = gtk_button_new_with_label("Xóa");
    g_signal_connect(btn_add, "clicked", G_CALLBACK(on_add_macro), w);
    g_signal_connect(btn_del, "clicked", G_CALLBACK(on_remove_macro), w);

    gtk_box_pack_start(GTK_BOX(add_box), GTK_WIDGET(w->entry_macro_key), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(add_box), GTK_WIDGET(w->entry_macro_val), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(add_box), btn_add, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(add_box), btn_del, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tab2), add_box, FALSE, FALSE, 0);

    // --- Bottom Buttons ---
    GtkWidget* btn_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(main_box), btn_box, FALSE, FALSE, 0);

    GtkWidget* btn_toolkit = gtk_button_new_with_label("Công cụ chuyển mã (Ctrl+Shift+F6)");
    g_signal_connect(btn_toolkit, "clicked", G_CALLBACK(on_open_toolkit), nullptr);
    gtk_box_pack_start(GTK_BOX(btn_box), btn_toolkit, FALSE, FALSE, 0);

    GtkWidget* btn_save = gtk_button_new_with_label("Lưu & Áp dụng");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_save), "suggested-action");
    g_signal_connect(btn_save, "clicked", G_CALLBACK(on_save_clicked), w);
    gtk_box_pack_end(GTK_BOX(btn_box), btn_save, FALSE, FALSE, 0);

    return w->window;
}

} // namespace unikey
