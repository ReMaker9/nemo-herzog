/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-applications.h"

#include <glib/gi18n.h>
#include <string.h>

/* Use the same user overrides, OnlyShowIn and NoDisplay rules as the menu.
 * Keep Steam itself, but omit the launchers it creates for individual games. */
static gboolean
is_visible (GAppInfo *app)
{
    if (!G_IS_DESKTOP_APP_INFO (app) || !g_app_info_get_id (app)) return FALSE;

    GDesktopAppInfo *entry = G_DESKTOP_APP_INFO (app);
    if (g_desktop_app_info_get_nodisplay (entry) || g_desktop_app_info_get_is_hidden (entry)) {
        return FALSE;
    }

    /* Nemo sets GIO's desktop to GNOME at startup, even on Cinnamon. */
    const char *desktop = g_getenv ("XDG_CURRENT_DESKTOP");
    g_auto(GStrv) desktops = g_strsplit (desktop && *desktop ? desktop : "GNOME", ":", -1);
    gboolean visible = FALSE;
    for (int i = 0; desktops[i] && !visible; i++) {
        visible = g_desktop_app_info_get_show_in (entry, desktops[i]);
    }
    if (!visible) return FALSE;

    const char *exec = g_app_info_get_commandline (app);
    return !exec || (!strstr (exec, "steam://rungameid/") && !strstr (exec, "steam://run/") &&
                     !strstr (exec, "steam://launch/") &&
                     !(strstr (exec, "steam") && strstr (exec, "-applaunch ")));
}

GDesktopAppInfo *
nemo_applications_lookup (const char *id)
{
    /* Resolve only registered desktop IDs, never a path or a command from a URI. */
    if (!id || strchr (id, '/') || !g_str_has_suffix (id, ".desktop")) {
        return NULL;
    }

    g_autoptr(GDesktopAppInfo) app = g_desktop_app_info_new (id);
    return app && is_visible (G_APP_INFO (app)) ? g_steal_pointer (&app) : NULL;
}

static const char *
category (GDesktopAppInfo *app)
{
    static const struct {
        const char *key;
        const char *label;
    } categories[] = {
        { "Settings", N_("System Programs") },
        { "System", N_("System Programs") },
        { "Development", N_("Development") },
        { "Office", N_("Office") },
        { "Network", N_("Internet") },
        { "Graphics", N_("Graphics") },
        { "AudioVideo", N_("Sound & Video") },
        { "Audio", N_("Sound & Video") },
        { "Video", N_("Sound & Video") },
        { "Education", N_("Education") },
        { "Science", N_("Science") },
        { "Game", N_("Games") },
        { "Utility", N_("Accessories") }
    };

    const char *list = g_desktop_app_info_get_categories (app);
    if (list) {
        g_auto(GStrv) keys = g_strsplit (list, ";", -1);
        for (guint i = 0; i < G_N_ELEMENTS (categories); i++) {
            if (g_strv_contains ((const char * const *) keys, categories[i].key)) {
                return categories[i].label;
            }
        }
    }
    return N_("Other Programs");
}

const char *
nemo_applications_get_format (GDesktopAppInfo *app)
{
    const char *path = g_desktop_app_info_get_filename (app);
    const char *binary = g_app_info_get_executable (G_APP_INFO (app));

    if (g_desktop_app_info_has_key (app, "X-Flatpak") ||
        (path && strstr (path, "/flatpak/exports/share/applications/"))) {
        return "Flatpak";
    }
    if (g_desktop_app_info_has_key (app, "X-SnapInstanceName") ||
        (path && g_str_has_prefix (path, "/var/lib/snapd/desktop/applications/"))) {
        return "Snap";
    }
    if (g_desktop_app_info_has_key (app, "X-AppImage-Version") ||
        (binary && g_str_has_suffix (binary, ".AppImage"))) {
        return "AppImage";
    }
    return NULL;
}

static GFileInfo *
application_info (GAppInfo *app)
{
    /* Optional size and date columns refer to the menu entry, not package size. */
    GFileInfo *info = NULL;
    if (app) {
        const char *path = g_desktop_app_info_get_filename (G_DESKTOP_APP_INFO (app));
        g_autoptr(GFile) launcher = g_file_new_for_path (path);
        info = g_file_query_info (launcher, "standard::size,time::created,time::modified",
                                  G_FILE_QUERY_INFO_NONE, NULL, NULL);
    }
    if (!info) info = g_file_info_new ();
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_EXECUTE, app == NULL);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_WRITE, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_RENAME, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_TRASH, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_DELETE, FALSE);

    if (!app) {
        g_autoptr(GIcon) icon = g_themed_icon_new ("applications-other");
        g_file_info_set_name (info, "/");
        g_file_info_set_display_name (info, _("Programs"));
        g_file_info_set_file_type (info, G_FILE_TYPE_DIRECTORY);
        g_file_info_set_content_type (info, "inode/directory");
        g_file_info_set_icon (info, icon);
        return info;
    }

    g_file_info_set_name (info, g_app_info_get_id (app));
    g_file_info_set_display_name (info, g_app_info_get_display_name (app));
    g_file_info_set_file_type (info, G_FILE_TYPE_REGULAR);
    g_file_info_set_content_type (info, "application/x-executable");
    g_file_info_set_attribute_string (info, G_FILE_ATTRIBUTE_STANDARD_DESCRIPTION,
                                      category (G_DESKTOP_APP_INFO (app)));
    GIcon *icon = g_app_info_get_icon (app);
    if (icon) {
        g_file_info_set_icon (info, icon);
    } else {
        g_autoptr(GIcon) fallback = g_themed_icon_new ("application-x-executable");
        g_file_info_set_icon (info, fallback);
    }
    return info;
}

GFileInfo *
nemo_applications_get_file_info (const char *id)
{
    if (!id) {
        return application_info (NULL);
    }
    g_autoptr(GDesktopAppInfo) app = nemo_applications_lookup (id);
    return app ? application_info (G_APP_INFO (app)) : NULL;
}

GList *
nemo_applications_get_file_list (void)
{
    GList *apps = g_app_info_get_all ();
    GList *infos = NULL;
    for (GList *l = apps; l; l = l->next) {
        if (is_visible (l->data)) {
            infos = g_list_prepend (infos, application_info (l->data));
        }
    }
    g_list_free_full (apps, g_object_unref);
    return infos;
}
