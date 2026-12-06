/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <glib/gstdio.h>
#include <libnemo-private/nemo-global-preferences.h>
#include <libnemo-private/nemo-recent.h>
#include <time.h>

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
        "[second]\nuri=file:///two/report.txt\nmime=text/plain\nopened=%" G_GINT64_FORMAT "\n",
        now - 10 * 86400, now - 15 * 86400);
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

    g_settings_set_uint (nemo_preferences, NEMO_PREFERENCES_RECENT_DAYS, 5);
    g_assert_null (nemo_recent_get_file_info ("first"));
    nemo_recent_add_folder (folder);
    nemo_recent_add_folder (folder);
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
    int result = g_test_run ();
    g_autofree char *nemo = g_build_filename (tmp, "nemo", NULL);
    g_rmdir (nemo);
    g_rmdir (tmp);
    return result;
}
