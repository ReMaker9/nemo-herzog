/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*- */
/*
 * Copyright (C) 2002 James Willcox
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Suite 500, 
 * Boston, MA 02110-1335, USA. 
 */

#include "nemo-recent.h"
#include "nemo-global-preferences.h"
#include "nemo-directory-private.h"
#include <glib/gi18n.h>
#include <time.h>

#include <eel/eel-vfs-extensions.h>

#define DEFAULT_APP_EXEC "gnome-open %u"

gboolean
nemo_recent_is_enabled (void)
{
    return g_settings_get_boolean (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_ENABLED) &&
           g_settings_get_int (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_MAX_AGE) != 0;
}

gboolean
nemo_recent_system_available (void)
{
    gboolean enabled = FALSE;
    GtkSettings *settings = gtk_settings_get_default ();
    if (settings) {
        g_object_get (settings, "gtk-recent-files-enabled", &enabled, NULL);
    }
    return enabled && nemo_recent_is_enabled () && eel_vfs_supports_uri_scheme ("recent");
}

gboolean
nemo_recent_matches (NemoRecentFilter filter, gboolean system, gboolean folder)
{
    if (system) {
        return filter == NEMO_RECENT_SYSTEM;
    }
    return filter == NEMO_RECENT_ALL ||
           (filter == NEMO_RECENT_FOLDERS && folder) ||
           (filter == NEMO_RECENT_FILES && !folder);
}

/* One private history per user. The desktop recent backend omits directories
 * and can expire documents sooner than Nemo's own retention period. */
static GKeyFile *history;
static GFile *history_file;
static guint expiry_timer;
static guint save_idle_id;

static gboolean
save_history (gpointer unused)
{
    save_idle_id = 0;
    gsize len;
    g_autofree char *data = g_key_file_to_data (history, &len, NULL);
    g_autoptr(GError) error = NULL;
    if (!g_file_replace_contents (history_file, data, len, NULL, FALSE,
                                  G_FILE_CREATE_PRIVATE | G_FILE_CREATE_REPLACE_DESTINATION,
                                  NULL, NULL, &error)) {
        g_warning ("Could not save Nemo history: %s", error->message);
    }

    g_autoptr(GFile) location = g_file_new_for_uri (NEMO_RECENT_URI);
    NemoDirectory *directory = nemo_directory_get_existing (location);
    if (directory != NULL) {
        if (nemo_directory_is_file_list_monitored (directory)) {
            nemo_directory_force_reload_internal (directory, 0);
        }
        nemo_directory_unref (directory);
    }
    return G_SOURCE_REMOVE;
}

/* Opening several files at once only needs one write and one view update. */
static void
queue_save (void)
{
    if (save_idle_id == 0) {
        save_idle_id = g_idle_add (save_history, NULL);
    }
}

static gboolean
expire_history (gpointer unused)
{
    gint64 now = time (NULL);
    gint64 age = (gint64) g_settings_get_uint (nemo_preferences, NEMO_PREFERENCES_RECENT_DAYS) * 86400;
    gboolean enabled = nemo_recent_is_enabled ();
    gboolean changed = FALSE;
    gint64 next = 0;
    g_auto(GStrv) names = g_key_file_get_groups (history, NULL);

    expiry_timer = 0;
    for (int i = 0; names[i] != NULL; i++) {
        gint64 opened = g_key_file_get_int64 (history, names[i], "opened", NULL);
        if (!enabled || opened <= now - age || opened > now) {
            g_key_file_remove_group (history, names[i], NULL);
            changed = TRUE;
        } else if (next == 0 || opened + age < next) {
            next = opened + age;
        }
    }
    if (next != 0) {
        expiry_timer = g_timeout_add_seconds (next - now, expire_history, NULL);
    }
    if (changed) {
        queue_save ();
    }
    return G_SOURCE_REMOVE;
}

static void
retention_changed (GSettings *settings, const char *key, gpointer data)
{
    g_clear_handle_id (&expiry_timer, g_source_remove);
    expire_history (NULL);
}

static void
set_entry (const char *uri, const char *mime, gint64 opened_us)
{
    g_autofree char *id = g_compute_checksum_for_string (G_CHECKSUM_SHA256, uri, -1);
    g_key_file_set_string (history, id, "uri", uri);
    g_key_file_set_string (history, id, "mime", mime ? mime : "application/octet-stream");
    /* Keep the existing seconds field for expiry and older history files. */
    g_key_file_set_int64 (history, id, "opened", opened_us / G_USEC_PER_SEC);
    g_key_file_set_integer (history, id, "opened-usec", opened_us % G_USEC_PER_SEC);
}

static void
remember (const char *uri, const char *mime)
{
    if (history == NULL || !nemo_recent_is_enabled ()) {
        return;
    }

    set_entry (uri, mime, g_get_real_time ());
    if (expiry_timer == 0) {
        expire_history (NULL);
    }
    queue_save ();
}

/* Import once, so entries removed by the user stay removed. */
static void
import_recent_items (void)
{
    if (!nemo_recent_is_enabled ()) {
        return;
    }

    const char *app = g_get_application_name ();
    GList *items = gtk_recent_manager_get_items (gtk_recent_manager_get_default ());

    for (GList *l = items; l != NULL; l = l->next) {
        GtkRecentInfo *info = l->data;
        time_t opened;

        if (gtk_recent_info_has_application (info, app) &&
            gtk_recent_info_get_application_info (info, app, NULL, NULL, &opened)) {
            set_entry (gtk_recent_info_get_uri (info), gtk_recent_info_get_mime_type (info),
                       (gint64) opened * G_USEC_PER_SEC);
        }
    }
    g_list_free_full (items, (GDestroyNotify) gtk_recent_info_unref);
}

void
nemo_recent_init (void)
{
    g_autofree char *dir = g_build_filename (g_get_user_data_dir (), "nemo", "history", NULL);
    g_autofree char *path = g_build_filename (dir, "recent.ini", NULL);
    g_autoptr(GError) error = NULL;

    if (g_mkdir_with_parents (dir, 0700) != 0) {
        g_warning ("Could not create the Nemo history directory");
        return;
    }

    history = g_key_file_new ();
    history_file = g_file_new_for_path (path);
    if (!g_key_file_load_from_file (history, path, G_KEY_FILE_NONE, &error)) {
        if (!g_error_matches (error, G_FILE_ERROR, G_FILE_ERROR_NOENT)) {
            g_warning ("Could not load Nemo history: %s", error->message);
            g_clear_pointer (&history, g_key_file_unref);
            g_clear_object (&history_file);
            return;
        }

        import_recent_items ();
        queue_save ();
    }

    g_signal_connect (nemo_preferences, "changed::" NEMO_PREFERENCES_RECENT_DAYS,
                      G_CALLBACK (retention_changed), NULL);
    g_signal_connect (cinnamon_privacy_preferences, "changed::" NEMO_PREFERENCES_RECENT_ENABLED,
                      G_CALLBACK (retention_changed), NULL);
    g_signal_connect (cinnamon_privacy_preferences, "changed::" NEMO_PREFERENCES_RECENT_MAX_AGE,
                      G_CALLBACK (retention_changed), NULL);
    expire_history (NULL);
}

void
nemo_recent_add_folder (GFile *location)
{
    if (!g_file_is_native (location)) {
        return;
    }

    g_autofree char *path = g_file_get_path (location);
    if (g_strcmp0 (path, g_get_home_dir ()) == 0 || g_strcmp0 (path, "/") == 0) {
        return;
    }

    g_autofree char *uri = g_file_get_uri (location);
    remember (uri, "inode/directory");
}

/* Each row gets a stable virtual name. Only the activation URI points to
 * the real file, so equally named files in different folders stay distinct. */
GFileInfo *
nemo_recent_get_file_info (const char *name)
{
    g_autoptr(GFileInfo) info = g_file_info_new ();
    g_autoptr(GIcon) icon = NULL;
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_WRITE, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_RENAME, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_TRASH, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_DELETE, name != NULL);

    if (name == NULL) {
        g_file_info_set_name (info, "/");
        g_file_info_set_display_name (info, _("Recently Used"));
        g_file_info_set_file_type (info, G_FILE_TYPE_DIRECTORY);
        g_file_info_set_content_type (info, "inode/directory");
        icon = g_themed_icon_new ("document-open-recent");
    } else {
        if (history == NULL || !nemo_recent_is_enabled ()) {
            return NULL;
        }
        g_autofree char *uri = g_key_file_get_string (history, name, "uri", NULL);
        g_autofree char *mime = g_key_file_get_string (history, name, "mime", NULL);
        if (uri == NULL || mime == NULL) {
            return NULL;
        }
        g_autoptr(GFile) target = g_file_new_for_uri (uri);
        g_autofree char *base = g_file_get_basename (target);
        g_autofree char *display = base ? g_filename_display_name (base) : g_file_get_parse_name (target);
        gboolean folder = g_str_equal (mime, "inode/directory");
        g_file_info_set_name (info, name);
        g_file_info_set_display_name (info, display);
        g_file_info_set_file_type (info, folder ? G_FILE_TYPE_DIRECTORY : G_FILE_TYPE_REGULAR);
        g_file_info_set_content_type (info, mime);
        g_file_info_set_attribute_string (info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI, uri);
        /* The virtual entry changes when the target is opened. */
        gint64 opened = g_key_file_get_int64 (history, name, "opened", NULL);
        guint32 usec = g_key_file_get_integer (history, name, "opened-usec", NULL);
        g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_ACCESS, opened);
        g_file_info_set_attribute_uint32 (info, G_FILE_ATTRIBUTE_TIME_ACCESS_USEC, usec);
        g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_MODIFIED, opened);
        icon = g_content_type_get_icon (mime);
    }
    g_file_info_set_icon (info, icon);
    return g_steal_pointer (&info);
}

GList *
nemo_recent_get_file_infos (void)
{
    GList *infos = NULL;
    if (history == NULL || !nemo_recent_is_enabled ()) {
        return NULL;
    }
    g_auto(GStrv) names = g_key_file_get_groups (history, NULL);
    for (int i = 0; names[i] != NULL; i++) {
        GFileInfo *info = nemo_recent_get_file_info (names[i]);
        if (info != NULL) {
            infos = g_list_prepend (infos, info);
        }
    }
    return infos;
}

/* Only edit the two history stores. Never send a target to file operations. */
gboolean
nemo_recent_remove_items (const GList *files, GError **error)
{
    gboolean changed = FALSE;
    for (const GList *l = files; l; l = l->next) {
        NemoFile *file = l->data;
        if (!nemo_file_is_in_recent (file)) {
            continue;
        }
        g_autofree char *uri = nemo_file_get_uri (file);
        if (g_str_has_prefix (uri, NEMO_RECENT_SCHEME ":")) {
            g_autofree char *id = nemo_file_get_name (file);
            if (history && g_key_file_remove_group (history, id, NULL)) {
                changed = TRUE;
            }
        } else if (g_str_has_prefix (uri, "recent:") && nemo_recent_system_available ()) {
            g_autofree char *target = nemo_file_get_activation_uri (file);
            GtkRecentManager *manager = gtk_recent_manager_get_default ();
            if (target && gtk_recent_manager_has_item (manager, target) &&
                !gtk_recent_manager_remove_item (manager, target, error)) {
                return FALSE;
            }
        }
    }
    if (changed) queue_save ();
    return TRUE;
}

gboolean
nemo_recent_clear (NemoRecentFilter filter, GError **error)
{
    if (filter == NEMO_RECENT_SYSTEM) {
        if (!nemo_recent_system_available ()) {
            g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
                                 _("System-wide history is unavailable."));
            return FALSE;
        }
        return gtk_recent_manager_purge_items (gtk_recent_manager_get_default (), error) >= 0;
    }
    if (!history) return TRUE;

    gboolean changed = FALSE;
    g_auto(GStrv) names = g_key_file_get_groups (history, NULL);
    for (int i = 0; names[i]; i++) {
        g_autofree char *mime = g_key_file_get_string (history, names[i], "mime", NULL);
        if (nemo_recent_matches (filter, FALSE, g_strcmp0 (mime, "inode/directory") == 0)) {
            g_key_file_remove_group (history, names[i], NULL);
            changed = TRUE;
        }
    }
    if (changed) queue_save ();
    return TRUE;
}

void
nemo_recent_add_file (NemoFile *file,
			  GAppInfo *application)
{
	GtkRecentData recent_data;
	char *uri;

    if (!nemo_recent_is_enabled ()) {
        return;
    }

    uri = nemo_file_get_activation_uri (file);
    if (uri == NULL) {
        uri = nemo_file_get_uri (file);
    }

	/* do not add trash:// etc */
	if (eel_uri_is_trash (uri)  ||
	    eel_uri_is_search (uri) ||
        eel_uri_is_recent (uri) ||
        eel_uri_is_favorite (uri) ||
	    eel_uri_is_desktop (uri)) {
		g_free (uri);
		return;
	}

	recent_data.display_name = NULL;
	recent_data.description = NULL;

	recent_data.mime_type = nemo_file_get_mime_type (file);
    remember (uri, recent_data.mime_type);
	recent_data.app_name = g_strdup (g_get_application_name ());

	if (application != NULL)
		recent_data.app_exec = g_strdup (g_app_info_get_commandline (application));
	else
		recent_data.app_exec = g_strdup (DEFAULT_APP_EXEC);

	recent_data.groups = NULL;
	recent_data.is_private = FALSE;

	gtk_recent_manager_add_full (gtk_recent_manager_get_default (),
				     uri, &recent_data);

	g_free (recent_data.mime_type);
	g_free (recent_data.app_name);
	g_free (recent_data.app_exec);
	
	g_free (uri);
}
