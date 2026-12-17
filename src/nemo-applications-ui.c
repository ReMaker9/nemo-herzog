/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-applications-ui.h"

#include <glib/gi18n.h>
#include <libnemo-private/nemo-applications.h>
#include <string.h>

static void
show_error (GtkWindow *parent, const char *message)
{
    GtkWidget *dialog = gtk_message_dialog_new (parent, GTK_DIALOG_DESTROY_WITH_PARENT,
                                                GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", message);
    g_signal_connect (dialog, "response", G_CALLBACK (gtk_widget_destroy), NULL);
    gtk_widget_show (dialog);
}

static GDesktopAppInfo *
lookup_app (GtkWindow *parent, const char *id)
{
    GDesktopAppInfo *app = nemo_applications_lookup (id);
    if (!app) {
        show_error (parent, _("This program is no longer available. Refresh the view and try again."));
    }
    return app;
}

void
nemo_applications_launch (GtkWindow *parent, const char *id)
{
    g_autoptr(GDesktopAppInfo) app = lookup_app (parent, id);
    if (!app) return;

    GdkDisplay *display = gtk_widget_get_display (GTK_WIDGET (parent));
    g_autoptr(GdkAppLaunchContext) context = gdk_display_get_app_launch_context (display);
    gdk_app_launch_context_set_timestamp (context, gtk_get_current_event_time ());
    g_autoptr(GError) error = NULL;
    if (!g_app_info_launch (G_APP_INFO (app), NULL, G_APP_LAUNCH_CONTEXT (context), &error)) {
        show_error (parent, error->message);
    }
}

static GtkWidget *
add_field (GtkGrid *grid, int row, const char *title, const char *text)
{
    GtkWidget *label = gtk_label_new (title);
    gtk_widget_set_halign (label, GTK_ALIGN_END);
    gtk_widget_set_valign (label, GTK_ALIGN_START);
    gtk_style_context_add_class (gtk_widget_get_style_context (label), "dim-label");
    gtk_grid_attach (grid, label, 0, row, 1, 1);

    GtkWidget *value = gtk_label_new (text);
    gtk_label_set_selectable (GTK_LABEL (value), TRUE);
    gtk_label_set_xalign (GTK_LABEL (value), 0);
    gtk_label_set_line_wrap (GTK_LABEL (value), TRUE);
    gtk_label_set_line_wrap_mode (GTK_LABEL (value), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars (GTK_LABEL (value), 55);
    gtk_grid_attach (grid, value, 1, row, 1, 1);
    return value;
}

/* dpkg records ownership, but cannot tell us which front end installed it. */
static void
package_ready (GObject *source, GAsyncResult *result, gpointer data)
{
    g_autoptr(GtkLabel) label = data;
    g_autofree char *output = NULL;
    GSubprocess *query = G_SUBPROCESS (source);
    if (g_subprocess_communicate_utf8_finish (query, result, &output, NULL, NULL) &&
        g_subprocess_get_successful (query)) {
        char *end = strstr (output, ": ");
        if (end) {
            *end = '\0';
            g_autofree char *package = g_strdup_printf (_("Debian package (dpkg) — %s"), output);
            gtk_label_set_text (label, package);
            return;
        }
    }
    gtk_label_set_text (label, _("Unknown"));
}

static void
query_package (GtkWidget *label, const char *path)
{
    /* --search interprets wildcard characters even when passed as argv. */
    if (!g_path_is_absolute (path) || strpbrk (path, "*?[\\") != NULL) return;

    g_autoptr(GSubprocess) query = g_subprocess_new (G_SUBPROCESS_FLAGS_STDOUT_PIPE |
                                                    G_SUBPROCESS_FLAGS_STDERR_SILENCE,
                                                    NULL, "dpkg-query", "--search", path, NULL);
    if (query) {
        gtk_label_set_text (GTK_LABEL (label), _("Checking…"));
        g_subprocess_communicate_utf8_async (query, NULL, NULL, package_ready, g_object_ref (label));
    }
}

/* The exported Flatpak desktop file links into the active deployment. */
static char *
installation_folder (GDesktopAppInfo *app, const char *format)
{
    g_autofree char *folder = NULL;
    if (g_strcmp0 (format, "Flatpak") == 0) {
        const char *path = g_desktop_app_info_get_filename (app);
        g_autofree char *target = g_file_read_link (path, NULL);
        if (!target) return NULL;
        g_autofree char *base = g_path_get_dirname (path);
        g_autofree char *resolved = g_canonicalize_filename (target, base);
        char *export = g_strrstr (resolved, "/export/share/applications/");
        if (!export) return NULL;
        *export = '\0';
        folder = g_build_filename (resolved, "files", NULL);
    } else if (g_strcmp0 (format, "Snap") == 0) {
        g_autofree char *name = g_desktop_app_info_get_string (app, "X-SnapInstanceName");
        if (!name || strchr (name, '/')) return NULL;
        folder = g_build_filename ("/snap", name, "current", NULL);
    }
    return folder && g_file_test (folder, G_FILE_TEST_IS_DIR) ? g_steal_pointer (&folder) : NULL;
}

void
nemo_applications_show_properties (GtkWindow *parent, const char *id)
{
    g_autoptr(GDesktopAppInfo) app = lookup_app (parent, id);
    if (!app) return;

    GAppInfo *info = G_APP_INFO (app);
    const char *name = g_app_info_get_display_name (info);
    const char *path = g_desktop_app_info_get_filename (app);
    const char *format = nemo_applications_get_format (app);
    const char *exec = g_app_info_get_executable (info);
    g_autofree char *binary = exec ? g_find_program_in_path (exec) : NULL;

    GtkWidget *dialog = gtk_dialog_new_with_buttons (_("Program Properties"), parent,
        GTK_DIALOG_DESTROY_WITH_PARENT, _("_Close"), GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_resizable (GTK_WINDOW (dialog), FALSE);
    gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_CLOSE);
    g_signal_connect (dialog, "response", G_CALLBACK (gtk_widget_destroy), NULL);

    GtkGrid *grid = GTK_GRID (gtk_grid_new ());
    gtk_container_set_border_width (GTK_CONTAINER (grid), 18);
    gtk_grid_set_row_spacing (grid, 10);
    gtk_grid_set_column_spacing (grid, 14);
    gtk_container_add (GTK_CONTAINER (gtk_dialog_get_content_area (GTK_DIALOG (dialog))), GTK_WIDGET (grid));

    GIcon *icon = g_app_info_get_icon (info);
    GtkWidget *image = icon ? gtk_image_new_from_gicon (icon, GTK_ICON_SIZE_DIALOG)
                            : gtk_image_new_from_icon_name ("application-x-executable", GTK_ICON_SIZE_DIALOG);
    gtk_grid_attach (grid, image, 0, 0, 1, 1);
    GtkWidget *title = gtk_label_new (name);
    gtk_label_set_xalign (GTK_LABEL (title), 0);
    gtk_style_context_add_class (gtk_widget_get_style_context (title), "title");
    gtk_grid_attach (grid, title, 1, 0, 1, 1);

    GtkWidget *source = add_field (grid, 1, _("Installation"), format ? format : _("Unknown"));
    if (!format && path) query_package (source, path);
    if (path) add_field (grid, 2, _("Menu entry"), path);
    if (exec) add_field (grid, 3, _("Executable"), binary ? binary : exec);
    if (g_app_info_get_commandline (info)) {
        add_field (grid, 4, _("Launch command"), g_app_info_get_commandline (info));
    }
    if (g_desktop_app_info_has_key (app, "X-Flatpak")) {
        g_autofree char *flatpak = g_desktop_app_info_get_string (app, "X-Flatpak");
        add_field (grid, 5, _("Flatpak ID"), flatpak);
    }
    g_autofree char *folder = installation_folder (app, format);
    if (folder) add_field (grid, 6, _("Installation folder"), folder);
    gtk_widget_show_all (dialog);
}
