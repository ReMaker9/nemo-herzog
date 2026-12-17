/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <glib/gstdio.h>
#include <eel/eel-vfs-extensions.h>
#include <libnemo-private/nemo-file-private.h>
#include <libnemo-private/nemo-global-preferences.h>
#include <libnemo-private/nemo-recent.h>
#include <string.h>
#include <time.h>

static void
test_history_view (void)
{
    const char *key = NEMO_PREFERENCES_RECENT_FOLDER_VIEWER;
    const char *views[] = { NEMO_ICON_VIEW_IID, NEMO_COMPACT_VIEW_IID, NEMO_LIST_VIEW_IID };
    nemo_global_preferences_init ();
    g_settings_set_enum (nemo_preferences, NEMO_PREFERENCES_DEFAULT_FOLDER_VIEWER,
                         NEMO_DEFAULT_FOLDER_VIEWER_ICON_VIEW);
    for (guint i = 0; i < G_N_ELEMENTS (views); i++) {
        nemo_global_preferences_set_folder_viewer_from_iid (key, views[i]);
        g_autofree char *saved = nemo_global_preferences_get_folder_viewer_as_iid (key);
        g_assert_cmpstr (saved, ==, views[i]);
    }
    g_autofree char *normal = nemo_global_preferences_get_folder_viewer_as_iid (NEMO_PREFERENCES_DEFAULT_FOLDER_VIEWER);
    g_assert_cmpstr (normal, ==, NEMO_ICON_VIEW_IID);
    nemo_global_preferences_set_folder_viewer_from_iid (key, NEMO_COMPACT_VIEW_IID);
    g_settings_reset (nemo_preferences, key);
    g_autofree char *reset = nemo_global_preferences_get_folder_viewer_as_iid (key);
    g_assert_cmpstr (reset, ==, NEMO_LIST_VIEW_IID);
}

static void
test_recent_thumbnail (void)
{
    if (!gtk_init_check (NULL, NULL)) {
        g_test_skip ("NemoFile requires a GTK icon theme and display");
        return;
    }

    nemo_global_preferences_init ();
    g_autofree char *path = g_build_filename (g_get_user_data_dir (), "preview.png", NULL);
    g_autofree char *uri = g_filename_to_uri (path, NULL, NULL);
    g_autoptr(GFileInfo) info = g_file_info_new ();
    g_autoptr(GIcon) icon = g_content_type_get_icon ("image/png");
    g_file_info_set_name (info, "preview.png");
    g_file_info_set_display_name (info, "preview.png");
    g_file_info_set_icon (info, icon);
    g_file_info_set_file_type (info, G_FILE_TYPE_REGULAR);
    g_file_info_set_content_type (info, "image/png");
    g_file_info_set_size (info, 200);
    g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_MODIFIED, 100);
    NemoFile *target = nemo_file_get_by_uri (uri);
    nemo_file_update_info (target, info);
    target->details->thumbnail = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, 64, 64);
    gdk_pixbuf_fill (target->details->thumbnail, 0x214365ff);

    /* The row has a different URI and opening time from the cached preview. */
    NemoFile *entry = nemo_file_get_by_uri (NEMO_RECENT_URI "preview");
    g_file_info_set_name (info, "preview");
    g_file_info_set_attribute_string (info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI, uri);
    g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_MODIFIED, 200);
    nemo_file_update_info (entry, info);
    g_autoptr(GdkPixbuf) preview = nemo_file_get_icon_pixbuf (entry, 64, TRUE, 1,
        NEMO_FILE_ICON_FLAGS_USE_THUMBNAILS | NEMO_FILE_ICON_FLAGS_FORCE_THUMBNAIL_SIZE);
    g_assert_nonnull (preview);
    const guchar *pixel = gdk_pixbuf_get_pixels (preview) + 32 * gdk_pixbuf_get_rowstride (preview)
                        + 32 * gdk_pixbuf_get_n_channels (preview);
    g_assert_cmphex (pixel[0], ==, 0x21);
    g_assert_cmphex (pixel[1], ==, 0x43);
    g_assert_cmphex (pixel[2], ==, 0x65);
    g_assert_cmpint (nemo_file_get_mtime (entry), ==, 200);
    nemo_file_unref (entry);
    nemo_file_unref (target);
}

static void
test_file_size (void)
{
    g_autofree char *path = g_build_filename (g_get_user_data_dir (), "report.txt", NULL);
    g_autofree char *uri = g_filename_to_uri (path, NULL, NULL);
    g_autoptr(GFileInfo) info = g_file_info_new ();

    nemo_global_preferences_init ();
    g_auto(GStrv) columns = g_settings_get_strv (nemo_list_view_preferences,
                                                NEMO_PREFERENCES_LIST_VIEW_RECENT_COLUMNS);
    g_assert_true (g_strv_contains ((const char * const *) columns, "size"));

    if (!gtk_init_check (NULL, NULL)) {
        g_test_skip ("NemoFile requires a GTK icon theme and display");
        return;
    }

    NemoFile *file = nemo_file_get_by_uri (NEMO_RECENT_URI "entry");
    g_autoptr(GIcon) icon = g_content_type_get_icon ("text/plain");
    g_file_info_set_icon (info, icon);
    g_file_info_set_name (info, "entry");
    g_file_info_set_display_name (info, "report.txt");
    g_file_info_set_file_type (info, G_FILE_TYPE_REGULAR);
    g_file_info_set_content_type (info, "text/plain");
    g_file_info_set_attribute_string (info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI, uri);

    /* The same history entry must reflect changes to its target on reload. */
    const char *contents[] = { "abc", "longer text", "" };
    for (guint i = 0; i < G_N_ELEMENTS (contents); i++) {
        goffset expected = strlen (contents[i]);
        g_assert_true (g_file_set_contents (path, contents[i], -1, NULL));
        nemo_file_update_info (file, info);
        gint64 deadline = g_get_monotonic_time () + 2 * G_TIME_SPAN_SECOND;
        while (file->details->size != expected && g_get_monotonic_time () < deadline) {
            g_main_context_iteration (NULL, FALSE);
            g_usleep (1000);
        }
        g_assert_cmpint (file->details->size, ==, expected);
    }
    nemo_file_unref (file);
    g_remove (path);
}

static void
test_open_order (void)
{
    if (!gtk_init_check (NULL, NULL)) {
        g_test_skip ("NemoFile requires a GTK icon theme and display");
        return;
    }

    nemo_global_preferences_init ();
    NemoFile *folder = nemo_file_get_by_uri (NEMO_RECENT_URI "folder");
    NemoFile *file = nemo_file_get_by_uri (NEMO_RECENT_URI "file");
    g_autoptr(GFileInfo) info = g_file_info_new ();
    g_autoptr(GIcon) icon = g_themed_icon_new ("folder");
    g_file_info_set_icon (info, icon);
    g_file_info_set_display_name (info, "Z");
    g_file_info_set_file_type (info, G_FILE_TYPE_DIRECTORY);
    g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_ACCESS, 100);
    nemo_file_update_info (folder, info);

    g_file_info_set_display_name (info, "A");
    g_file_info_set_file_type (info, G_FILE_TYPE_REGULAR);
    g_file_info_set_attribute_uint32 (info, G_FILE_ATTRIBUTE_TIME_ACCESS_USEC, 500);
    nemo_file_update_info (file, info);

    /* List view uses access time. Icon and compact views use modification time. */
    const NemoFileSortType sorts[] = { NEMO_FILE_SORT_BY_ATIME, NEMO_FILE_SORT_BY_MTIME };
    for (guint i = 0; i < G_N_ELEMENTS (sorts); i++) {
        g_assert_cmpint (nemo_file_compare_for_sort (file, folder, sorts[i], TRUE, TRUE, TRUE, NULL), <, 0);
    }

    g_file_info_set_file_type (info, G_FILE_TYPE_DIRECTORY);
    g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_ACCESS, 101);
    nemo_file_update_info (folder, info);
    for (guint i = 0; i < G_N_ELEMENTS (sorts); i++) {
        g_assert_cmpint (nemo_file_compare_for_sort (file, folder, sorts[i], TRUE, TRUE, TRUE, NULL), >, 0);
    }
    nemo_file_unref (folder);
    nemo_file_unref (file);
}

static void
test_system_date (void)
{
    if (!gtk_init_check (NULL, NULL)) {
        g_test_skip ("NemoFile requires a GTK icon theme and display");
        return;
    }

    nemo_global_preferences_init ();
    NemoFile *file = nemo_file_get_by_uri ("recent:///entry");
    g_autoptr(GFileInfo) info = g_file_info_new ();
    g_autoptr(GIcon) icon = g_content_type_get_icon ("text/plain");
    g_file_info_set_icon (info, icon);
    g_file_info_set_display_name (info, "report.txt");
    g_file_info_set_file_type (info, G_FILE_TYPE_REGULAR);
    g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_MODIFIED, 1234);
    g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_ACCESS, 5678);
    g_file_info_set_attribute_int64 (info, G_FILE_ATTRIBUTE_RECENT_MODIFIED, 9000);
    nemo_file_update_info (file, info);
    g_assert_cmpint (file->details->atime, ==, 9000);

    /* Missing history timestamps must not fall back to filesystem dates. */
    g_file_info_remove_attribute (info, G_FILE_ATTRIBUTE_RECENT_MODIFIED);
    nemo_file_update_info (file, info);
    g_assert_cmpint (file->details->atime, ==, 0);
    nemo_file_unref (file);
}

static void
test_filters (void)
{
    for (int i = 0; i < NEMO_RECENT_N_FILTERS; i++) {
        g_assert_cmpint (nemo_recent_matches (i, TRUE, FALSE), ==, i == NEMO_RECENT_SYSTEM);
        g_assert_cmpint (nemo_recent_matches (i, TRUE, TRUE), ==, i == NEMO_RECENT_SYSTEM);
        g_assert_cmpint (nemo_recent_matches (i, FALSE, FALSE), ==,
                         i == NEMO_RECENT_ALL || i == NEMO_RECENT_FILES);
        g_assert_cmpint (nemo_recent_matches (i, FALSE, TRUE), ==,
                         i == NEMO_RECENT_ALL || i == NEMO_RECENT_FOLDERS);
    }
}

static void
test_history (void)
{
    g_autofree char *dir = g_build_filename (g_get_user_data_dir (), "nemo", "history", NULL);
    g_autofree char *path = g_build_filename (dir, "recent.ini", NULL);
    g_autoptr(GFile) folder = g_file_new_for_path (dir);
    GStatBuf st;

    /* Seed a previous session without touching the desktop's recent manager. */
    g_assert_cmpint (g_mkdir_with_parents (dir, 0700), ==, 0);
    gint64 now = time (NULL);
    g_autofree char *data = g_strdup_printf (
        "[first]\nuri=file:///one/report.txt\nmime=text/plain\nopened=%" G_GINT64_FORMAT "\n"
        "[second]\nuri=file:///two/report.txt\nmime=text/plain\nopened=%" G_GINT64_FORMAT "\n"
        "[third]\nuri=file:///three/report.txt\nmime=text/plain\nopened=%" G_GINT64_FORMAT "\n",
        now - 10 * 86400, now - 15 * 86400, now);
    g_assert_true (g_file_set_contents (path, data, -1, NULL));

    nemo_global_preferences_init ();
    g_settings_set_boolean (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_ENABLED, TRUE);
    g_settings_set_int (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_MAX_AGE, 7);
    g_assert_cmpuint (g_settings_get_uint (nemo_preferences, NEMO_PREFERENCES_RECENT_DAYS), ==, 14);
    nemo_recent_init ();

    g_autoptr(GFileInfo) item = nemo_recent_get_file_info ("first");
    g_assert_nonnull (item);
    g_assert_cmpstr (g_file_info_get_display_name (item), ==, "report.txt");
    g_assert_cmpstr (g_file_info_get_attribute_string (item, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI),
                     ==, "file:///one/report.txt");
    g_assert_null (nemo_recent_get_file_info ("second"));
    while (g_main_context_iteration (NULL, FALSE)) {}
    g_assert_cmpint (g_stat (path, &st), ==, 0);
    g_assert_cmpint (st.st_mode & 077, ==, 0);

    nemo_recent_add_folder (folder);
    g_assert_true (nemo_recent_clear (NEMO_RECENT_FOLDERS, NULL));
    GList *remaining = nemo_recent_get_file_infos ();
    g_assert_cmpuint (g_list_length (remaining), ==, 2);
    g_list_free_full (remaining, g_object_unref);

    g_assert_true (g_settings_set_uint (nemo_preferences, NEMO_PREFERENCES_RECENT_DAYS, 365));
    g_autoptr(GFileInfo) retained = nemo_recent_get_file_info ("first");
    g_assert_nonnull (retained);
    g_assert_true (g_settings_set_uint (nemo_preferences, NEMO_PREFERENCES_RECENT_DAYS, 1));
    g_assert_null (nemo_recent_get_file_info ("first"));
    g_autoptr(GFileInfo) today = nemo_recent_get_file_info ("third");
    g_assert_nonnull (today);
    nemo_recent_add_folder (folder);
    nemo_recent_add_folder (folder);
    g_assert_true (nemo_recent_clear (NEMO_RECENT_FILES, NULL));
    g_assert_null (nemo_recent_get_file_info ("third"));
    GList *infos = nemo_recent_get_file_infos ();
    g_assert_cmpuint (g_list_length (infos), ==, 1);
    g_assert_cmpint (g_file_info_get_file_type (infos->data), ==, G_FILE_TYPE_DIRECTORY);
    g_list_free_full (infos, g_object_unref);

    g_settings_set_boolean (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_ENABLED, FALSE);
    nemo_recent_add_folder (folder);
    g_settings_set_boolean (cinnamon_privacy_preferences, NEMO_PREFERENCES_RECENT_ENABLED, TRUE);
    g_assert_null (nemo_recent_get_file_infos ());
    while (g_main_context_iteration (NULL, FALSE)) {}
    g_remove (path);
    g_rmdir (dir);
}

int
main (int argc, char **argv)
{
    g_autofree char *tmp = g_dir_make_tmp ("nemo-recent-XXXXXX", NULL);
    g_assert_nonnull (tmp);
    g_setenv ("XDG_DATA_HOME", tmp, TRUE);
    g_setenv ("GSETTINGS_BACKEND", "memory", TRUE);
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/recent/retention-and-privacy", test_history);
    g_test_add_func ("/recent/file-size", test_file_size);
    g_test_add_func ("/recent/thumbnail", test_recent_thumbnail);
    g_test_add_func ("/recent/open-order", test_open_order);
    g_test_add_func ("/recent/system-date", test_system_date);
    g_test_add_func ("/recent/filters", test_filters);
    g_test_add_func ("/recent/view", test_history_view);
    int result = g_test_run ();
    g_autofree char *nemo = g_build_filename (tmp, "nemo", NULL);
    g_rmdir (nemo);
    g_rmdir (tmp);
    return result;
}
