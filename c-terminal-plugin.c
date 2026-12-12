/**
# gcc -shared -fPIC c-terminal-plugin.c -o libc-terminal.so $(pkg-config --cflags libgedit-tepl-6 --libs gedit libpeas-1.0 vte-2.91)
*/

#include <glib.h>
#include <glib-object.h>
#include <gmodule.h>
#include <gtk/gtk.h>
#include <vte/vte.h>
#include <libpeas/peas.h>
#include <tepl/tepl.h>
#include <gedit/gedit-window.h>
#include <gedit/gedit-window-activatable.h>
#include <gedit/gedit-document.h>

#define C_TYPE_TERMINAL_PLUGIN (c_terminal_plugin_get_type ())
G_DECLARE_FINAL_TYPE (CTerminalPlugin, c_terminal_plugin, C, TERMINAL_PLUGIN, PeasExtensionBase)

struct _CTerminalPlugin
{
    PeasExtensionBase parent_instance;
    GeditWindow *window;
    GtkWidget *scrolled_window;
    GtkWidget *terminal;
    TeplPanelItem *panel_item;
};

static void gedit_window_activatable_iface_init (GeditWindowActivatableInterface *iface);

G_DEFINE_DYNAMIC_TYPE_EXTENDED (
    CTerminalPlugin,
    c_terminal_plugin,
    PEAS_TYPE_EXTENSION_BASE,
    0,
    G_IMPLEMENT_INTERFACE_DYNAMIC (GEDIT_TYPE_WINDOW_ACTIVATABLE, gedit_window_activatable_iface_init)
)

enum {
    PROP_0,
    PROP_WINDOW
};

/* --- 右クリックメニューの各アクション --- */

static void
on_menu_copy (GtkMenuItem *item, gpointer user_data)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (user_data);
    vte_terminal_copy_clipboard_format (VTE_TERMINAL (self->terminal), VTE_FORMAT_TEXT);
}

static void
on_menu_paste (GtkMenuItem *item, gpointer user_data)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (user_data);
    vte_terminal_paste_clipboard (VTE_TERMINAL (self->terminal));
}

/* アクティブなドキュメントの親ディレクトリパスを取得（呼び出し側で g_free が必要） */
static gchar *
get_active_document_dir (CTerminalPlugin *self)
{
    GeditDocument *doc;
    GtkSourceFile *file;
    GFile *location;
    GFile *parent;
    gchar *dir_path = NULL;

    doc = gedit_window_get_active_document (self->window);
    if (doc == NULL) {
        return NULL;
    }

    file = gedit_document_get_file (doc);
    if (file == NULL) {
        return NULL;
    }

    location = gtk_source_file_get_location (file);
    if (location == NULL) {
        return NULL;
    }

    parent = g_file_get_parent (location);
    if (parent != NULL) {
        dir_path = g_file_get_path (parent); /* ローカルファイル以外は NULL を返す */
        g_object_unref (parent);
    }

    return dir_path;
}

static void
on_menu_cd_current_dir (GtkMenuItem *item, gpointer user_data)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (user_data);
    gchar *dir_path = get_active_document_dir (self);

    if (dir_path != NULL) {
        gchar *quoted_path = g_shell_quote (dir_path);
        /* 先頭にスペースを入れるとシェル履歴（HISTCONTROL=ignorespace等）を汚しにくい */
        gchar *cmd = g_strdup_printf (" cd %s\n", quoted_path);

        vte_terminal_feed_child (VTE_TERMINAL (self->terminal), cmd, -1);

        g_free (cmd);
        g_free (quoted_path);
        g_free (dir_path);
    }
}

static gboolean
on_terminal_button_press (GtkWidget *widget, GdkEventButton *event, gpointer user_data)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (user_data);

    if (event->type == GDK_BUTTON_PRESS && event->button == GDK_BUTTON_SECONDARY) {
        GtkWidget *menu = gtk_menu_new ();
        GtkWidget *item_copy;
        GtkWidget *item_paste;
        GtkWidget *item_sep;
        GtkWidget *item_cd;
        gchar *dir_path;

        /* コピー */
        item_copy = gtk_menu_item_new_with_label ("コピー");
        gtk_widget_set_sensitive (item_copy, vte_terminal_get_has_selection (VTE_TERMINAL (self->terminal)));
        g_signal_connect (item_copy, "activate", G_CALLBACK (on_menu_copy), self);
        gtk_menu_shell_append (GTK_MENU_SHELL (menu), item_copy);

        /* 貼り付け */
        item_paste = gtk_menu_item_new_with_label ("貼り付け");
        g_signal_connect (item_paste, "activate", G_CALLBACK (on_menu_paste), self);
        gtk_menu_shell_append (GTK_MENU_SHELL (menu), item_paste);

        /* セパレータ */
        item_sep = gtk_separator_menu_item_new ();
        gtk_menu_shell_append (GTK_MENU_SHELL (menu), item_sep);

        /* ディレクトリ移動 */
        item_cd = gtk_menu_item_new_with_label ("現在のファイルのディレクトリへ移動");
        dir_path = get_active_document_dir (self);
        if (dir_path != NULL) {
            gtk_widget_set_sensitive (item_cd, TRUE);
            g_free (dir_path);
        } else {
            gtk_widget_set_sensitive (item_cd, FALSE);
        }
        g_signal_connect (item_cd, "activate", G_CALLBACK (on_menu_cd_current_dir), self);
        gtk_menu_shell_append (GTK_MENU_SHELL (menu), item_cd);

        /* メニューを閉じた後に自動破棄 */
        g_signal_connect (menu, "selection-done", G_CALLBACK (gtk_widget_destroy), NULL);

        gtk_widget_show_all (menu);
        gtk_menu_popup_at_pointer (GTK_MENU (menu), (GdkEvent *) event);

        return TRUE;
    }

    return FALSE;
}

/* --- プラグイン基本処理 --- */

static void
c_terminal_plugin_set_property (GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (object);
    switch (prop_id) {
        case PROP_WINDOW:
            self->window = GEDIT_WINDOW (g_value_dup_object (value));
            break;
        default:
            G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
            break;
    }
}

static void
c_terminal_plugin_get_property (GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (object);
    switch (prop_id) {
        case PROP_WINDOW:
            g_value_set_object (value, self->window);
            break;
        default:
            G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
            break;
    }
}

static void
c_terminal_plugin_dispose (GObject *object)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (object);
    g_clear_object (&self->panel_item);
    g_clear_object (&self->window);
    G_OBJECT_CLASS (c_terminal_plugin_parent_class)->dispose (object);
}

static void
on_child_exited (VteTerminal *terminal, gint status, gpointer user_data)
{
    gchar *shell = vte_get_user_shell ();
    if (shell == NULL) {
        shell = g_strdup ("/bin/sh");
    }
    gchar *argv[] = { shell, NULL };

    vte_terminal_spawn_async (
        terminal,
        VTE_PTY_DEFAULT,
        NULL,
        argv,
        NULL,
        G_SPAWN_DEFAULT,
        NULL, NULL, NULL,
        -1,
        NULL, NULL, NULL
    );
    g_free (shell);
}

static void
c_terminal_plugin_activate (GeditWindowActivatable *activatable)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (activatable);
    TeplPanel *bottom_panel;
    gchar *shell;
    gchar *argv[2];

    self->terminal = vte_terminal_new ();
    self->scrolled_window = gtk_scrolled_window_new (NULL, NULL);
    gtk_container_add (GTK_CONTAINER (self->scrolled_window), self->terminal);
    gtk_widget_show_all (self->scrolled_window);

    /* ユーザーシェルを起動 */
    shell = vte_get_user_shell ();
    if (shell == NULL) {
        shell = g_strdup ("/bin/bash");
    }
    argv[0] = shell;
    argv[1] = NULL;

    vte_terminal_spawn_async (
        VTE_TERMINAL (self->terminal),
        VTE_PTY_DEFAULT,
        g_get_home_dir (),
        argv,
        NULL,
        G_SPAWN_DEFAULT,
        NULL, NULL, NULL,
        -1,
        NULL, NULL, NULL
    );
    g_free (shell);

    g_signal_connect (self->terminal, "child-exited", G_CALLBACK (on_child_exited), self);
    g_signal_connect (self->terminal, "button-press-event", G_CALLBACK (on_terminal_button_press), self);

    /* TeplPanelItem を作成して下部パネルへ登録 */
    bottom_panel = gedit_window_get_bottom_panel (self->window);
    self->panel_item = tepl_panel_item_new (
        self->scrolled_window,
        "c-embedded-terminal",
        "Terminal (C)",
        "utilities-terminal-symbolic",
        0
    );
    tepl_panel_add (bottom_panel, self->panel_item);
}

static void
c_terminal_plugin_deactivate (GeditWindowActivatable *activatable)
{
    CTerminalPlugin *self = C_TERMINAL_PLUGIN (activatable);
    TeplPanel *bottom_panel;

    if (self->panel_item != NULL) {
        bottom_panel = gedit_window_get_bottom_panel (self->window);
        tepl_panel_remove (bottom_panel, self->panel_item);
        g_clear_object (&self->panel_item);
        self->scrolled_window = NULL;
        self->terminal = NULL;
    }
}

static void
gedit_window_activatable_iface_init (GeditWindowActivatableInterface *iface)
{
    iface->activate = c_terminal_plugin_activate;
    iface->deactivate = c_terminal_plugin_deactivate;
}

static void
c_terminal_plugin_init (CTerminalPlugin *self)
{
}

static void
c_terminal_plugin_class_init (CTerminalPluginClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS (klass);
    object_class->set_property = c_terminal_plugin_set_property;
    object_class->get_property = c_terminal_plugin_get_property;
    object_class->dispose = c_terminal_plugin_dispose;

    g_object_class_override_property (object_class, PROP_WINDOW, "window");
}

static void
c_terminal_plugin_class_finalize (CTerminalPluginClass *klass)
{
}

G_MODULE_EXPORT void
peas_register_types (PeasObjectModule *module)
{
    c_terminal_plugin_register_type (G_TYPE_MODULE (module));
    peas_object_module_register_extension_type (
        module,
        GEDIT_TYPE_WINDOW_ACTIVATABLE,
        C_TYPE_TERMINAL_PLUGIN
    );
}

