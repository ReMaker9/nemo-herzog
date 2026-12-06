/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gio/gdesktopappinfo.h>
#include <glib/gstdio.h>
#include <libnemo-private/nemo-global-preferences.h>

static void
test_change_and_reset (void)
{
    const char *key = NEMO_PREFERENCES_EXECUTABLE_TEXT_VIEWERS;
    g_autofree char *dir = g_dir_make_tmp ("nemo-viewers-XXXXXX", NULL);
    const char *id;

    g_assert_nonnull (dir);
    g_autofree char *path = g_build_filename (dir, "editor.desktop", NULL);
    g_assert_true (g_file_set_contents (path, "[Desktop Entry]\nType=Application\n"
                                        "Name=Editor\nExec=/bin/true %f\n", -1, NULL));
    g_autoptr(GDesktopAppInfo) app = g_desktop_app_info_new_from_filename (path);
    g_assert_nonnull (app);
    nemo_global_preferences_init ();
    g_settings_set_value (nemo_preferences, key,
                          g_variant_new_parsed ("{'application/x-php': <'old.desktop'>,"
                                                " 'text/x-python': <'other.desktop'>}"));

    nemo_global_preferences_set_text_viewer ("application/x-php", G_APP_INFO (app));
    g_autoptr(GVariant) changed = g_settings_get_value (nemo_preferences, key);
    g_assert_true (g_variant_lookup (changed, "application/x-php", "&s", &id));
    g_assert_cmpstr (id, ==, "editor.desktop");
    g_assert_true (g_variant_lookup (changed, "text/x-python", "&s", &id));
    g_assert_cmpstr (id, ==, "other.desktop");

    nemo_global_preferences_set_text_viewer ("application/x-php", NULL);
    g_autoptr(GVariant) reset = g_settings_get_value (nemo_preferences, key);
    g_assert_cmpuint (g_variant_n_children (reset), ==, 1);
    g_assert_true (g_variant_lookup (reset, "text/x-python", "&s", &id));
    g_assert_cmpstr (id, ==, "other.desktop");
    g_remove (path);
    g_rmdir (dir);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/text-viewers/change-and-reset", test_change_and_reset);
    return g_test_run ();
}
