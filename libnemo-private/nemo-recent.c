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
#include <time.h>

#include <eel/eel-vfs-extensions.h>

#define DEFAULT_APP_EXEC "gnome-open %u"

static GtkRecentManager *
nemo_recent_get_manager (void)
{
	static GtkRecentManager *manager = NULL;

	if (manager == NULL) {
		manager = gtk_recent_manager_get_default ();
	}

	return manager;
}

gboolean
nemo_recent_is_enabled (void)
{
    return g_settings_get_boolean (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_ENABLED) &&
           g_settings_get_int (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_MAX_AGE) != 0;
}

void
nemo_recent_add_folder (GFile *location)
{
    if (!nemo_recent_is_enabled () || !g_file_is_native (location)) {
        return;
    }

    /* The default start location and filesystem root already have shortcuts. */
    g_autofree char *path = g_file_get_path (location);
    if (g_strcmp0 (path, g_get_home_dir ()) == 0 || g_strcmp0 (path, "/") == 0) {
        return;
    }

    g_autofree char *uri = g_file_get_uri (location);
    GtkRecentData data = {
        .mime_type = "inode/directory",
        .app_name = (char *) g_get_application_name (),
        .app_exec = "nemo %u",
        .is_private = TRUE
    };

    gtk_recent_manager_add_full (nemo_recent_get_manager (), uri, &data);
}

/* Use Nemo's own timestamp. A later open in another application must not
 * move a file up in this menu or extend its lifetime here. */
static time_t
last_opened_in_nemo (GtkRecentInfo *info)
{
    time_t opened = 0;
    if (gtk_recent_info_has_application (info, g_get_application_name ())) {
        gtk_recent_info_get_application_info (info, g_get_application_name (), NULL, NULL, &opened);
    }
    return opened;
}

static gint
compare_recent_items (gconstpointer a, gconstpointer b)
{
    time_t first = last_opened_in_nemo ((GtkRecentInfo *) a);
    time_t second = last_opened_in_nemo ((GtkRecentInfo *) b);
    return (first < second) - (first > second);
}

/* The caller owns the list and each GtkRecentInfo reference. */
GList *
nemo_recent_get_items (void)
{
    if (!nemo_recent_is_enabled ()) {
        return NULL;
    }

    gint days = g_settings_get_int (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_MAX_AGE);
    gint64 cutoff = days < 0 ? 0 : time (NULL) - (gint64) days * 86400;
    GList *items = gtk_recent_manager_get_items (nemo_recent_get_manager ());
    GList *next;

    for (GList *l = items; l != NULL; l = next) {
        GtkRecentInfo *info = l->data;
        next = l->next;
        time_t opened = last_opened_in_nemo (info);
        if (opened == 0 || opened < cutoff) {
            gtk_recent_info_unref (info);
            items = g_list_delete_link (items, l);
        }
    }

    return g_list_sort (items, compare_recent_items);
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
	recent_data.app_name = g_strdup (g_get_application_name ());

	if (application != NULL)
		recent_data.app_exec = g_strdup (g_app_info_get_commandline (application));
	else
		recent_data.app_exec = g_strdup (DEFAULT_APP_EXEC);

	recent_data.groups = NULL;
	recent_data.is_private = FALSE;

	gtk_recent_manager_add_full (nemo_recent_get_manager (),
				     uri, &recent_data);

	g_free (recent_data.mime_type);
	g_free (recent_data.app_name);
	g_free (recent_data.app_exec);
	
	g_free (uri);
}
