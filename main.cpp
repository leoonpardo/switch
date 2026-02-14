// comando para ejecutar
// g++ main.cpp -o selector_ventanas `pkg-config --cflags --libs gtk+-3.0 libwnck-3.0`

#include <gtk/gtk.h>
#define WNCK_I_KNOW_THIS_IS_UNSTABLE
#include <libwnck/libwnck.h>
#include <string>
#include <vector>
#include <algorithm>

// Función para seleccionar la primera fila visible automáticamente
void select_first_row(GtkTreeView *tree_view) {
    GtkTreeModel *model = gtk_tree_view_get_model(tree_view);
    GtkTreeIter iter;
    if (gtk_tree_model_get_iter_first(model, &iter)) {
        GtkTreeSelection *selection = gtk_tree_view_get_selection(tree_view);
        gtk_tree_selection_select_iter(selection, &iter);
        GtkTreePath *path = gtk_tree_model_get_path(model, &iter);
        gtk_tree_view_set_cursor(tree_view, path, NULL, FALSE);
        gtk_tree_path_free(path);
    }
}

void activate_selected_window(GtkTreeView *tree_view) {
    GtkTreeSelection *selection = gtk_tree_view_get_selection(tree_view);
    GtkTreeIter iter;
    GtkTreeModel *model;

    if (gtk_tree_selection_get_selected(selection, &model, &iter)) {
        WnckWindow *win;
        gtk_tree_model_get(model, &iter, 1, &win, -1);
        
        if (wnck_window_is_minimized(win)) {
            wnck_window_unminimize(win, gtk_get_current_event_time());
        }
        wnck_window_activate(win, gtk_get_current_event_time());
        gtk_main_quit();
    }
}

static gboolean is_visible(GtkTreeModel *model, GtkTreeIter *iter, gpointer data) {
    GtkEntry *entry = GTK_ENTRY(data);
    const char *search_text = gtk_entry_get_text(entry);
    if (strlen(search_text) == 0) return TRUE;

    char *window_title;
    gtk_tree_model_get(model, iter, 0, &window_title, -1);
    std::string title = window_title;
    std::string search = search_text;
    std::transform(title.begin(), title.end(), title.begin(), ::tolower);
    std::transform(search.begin(), search.end(), search.begin(), ::tolower);

    gboolean res = (title.find(search) != std::string::npos);
    g_free(window_title);
    return res;
}

int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);

GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider,
        "window { background-color: #2e3440; border: 2px solid #4c566a; border-radius: 10px; }"
        "entry { background: #3b4252; color: white; font-size: 32px; border-radius: 8px; padding: 15px; margin: 10px; border: none; }"
        "treeview { background-color: #2e3440; color: #d8dee9; font-size: 24px; }"
        "treeview:selected { background-color: #88c0d0; color: #2e3440; border-radius: 5px; }", -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION); 

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(window), FALSE);
    gtk_window_set_default_size(GTK_WINDOW(window), 550, 350);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    gtk_window_set_keep_above(GTK_WINDOW(window), TRUE);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_has_frame(GTK_ENTRY(entry), FALSE);
    
    // CORRECCIÓN DEL ERROR DE MARGENES:
    gtk_widget_set_margin_start(entry, 12);
    gtk_widget_set_margin_end(entry, 12);
    gtk_widget_set_margin_top(entry, 12);
    gtk_widget_set_margin_bottom(entry, 8);
    
    gtk_box_pack_start(GTK_BOX(vbox), entry, FALSE, FALSE, 0);
    
    // ... (El resto del código de la lista y señales sigue igual) ...
    // Lista y Modelo
    GtkListStore *list_store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_POINTER);
    WnckHandle *handle = wnck_handle_new(WNCK_CLIENT_TYPE_PAGER);
    WnckScreen *screen = wnck_handle_get_default_screen(handle);
    wnck_screen_force_update(screen);
    
    GList *windows = wnck_screen_get_windows(screen);
    for (GList *l = windows; l != NULL; l = l->next) {
        WnckWindow *win = WNCK_WINDOW(l->data);
        if (wnck_window_get_window_type(win) != WNCK_WINDOW_NORMAL) continue;
        const char* name = wnck_window_get_name(win);
        if (name) {
            GtkTreeIter iter;
            gtk_list_store_append(list_store, &iter);
            gtk_list_store_set(list_store, &iter, 0, name, 1, win, -1);
        }
    }

    GtkTreeModelFilter *filter_model = GTK_TREE_MODEL_FILTER(gtk_tree_model_filter_new(GTK_TREE_MODEL(list_store), NULL));
    gtk_tree_model_filter_set_visible_func(filter_model, is_visible, entry, NULL);

    GtkWidget *tree_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(filter_model));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(tree_view), FALSE); // Quita cabecera de columna
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tree_view), -1, NULL, renderer, "text", 0, NULL);
    
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_box_pack_start(GTK_BOX(vbox), scroll, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(scroll), tree_view);

    // --- SEÑALES ---
    g_signal_connect(entry, "changed", G_CALLBACK(+[](GtkWidget *e, gpointer data) {
        gtk_tree_model_filter_refilter(GTK_TREE_MODEL_FILTER(gtk_tree_view_get_model(GTK_TREE_VIEW(data))));
        select_first_row(GTK_TREE_VIEW(data));
    }), tree_view);

    g_signal_connect(entry, "activate", G_CALLBACK(+[](GtkWidget *e, gpointer data) {
        activate_selected_window(GTK_TREE_VIEW(data));
    }), tree_view);

    // Cerrar con Escape
    g_signal_connect(window, "key-press-event", G_CALLBACK(+[](GtkWidget *w, GdkEventKey *event) -> gboolean {
        if (event->keyval == GDK_KEY_Escape) {
            gtk_main_quit();
            return TRUE;
        }
        return FALSE;
    }), NULL);

    gtk_widget_show_all(window);
    select_first_row(GTK_TREE_VIEW(tree_view)); // Seleccionar primera al abrir
    gtk_main();
    return 0;
}
