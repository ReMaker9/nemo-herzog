/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <libnemo-private/nemo-applications.h>
#include <glib/gstdio.h>

static const struct {
    const char *id;
    const char *entry;
} fixtures[] = {
    { "settings.desktop", "OnlyShowIn=X-Cinnamon;\nCategories=GTK;Settings;\nIcon=preferences-system" },
    { "other.desktop", "OnlyShowIn=GNOME;" },
    { "hidden.desktop", "NoDisplay=true" },
    { "steam.desktop", "Categories=Game;" },
    { "game.desktop", "Exec=/bin/true steam://rungameid/100" },
    { "flatpak.desktop", "X-Flatpak=org.example.Editor\nCategories=Office;" },
    { "snap.desktop", "X-SnapInstanceName=editor" },
    { "image.desktop", "X-AppImage-Version=1" }
};

static void
test_menu (void)
{
    GList *items = nemo_applications_get_file_list ();
    g_assert_cmpuint (g_list_length (items), ==, 5);
    for (GList *l = items; l; l = l->next) {
        GFileInfo *info = l->data;
        g_autoptr(GDesktopAppInfo) app = nemo_applications_lookup (g_file_info_get_name (info));
        g_assert_nonnull (app);
        g_assert_nonnull (g_file_info_get_icon (info));
        g_assert_false (g_file_info_get_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_DELETE));
        g_assert_false (g_file_info_get_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_RENAME));
    }
    g_list_free_full (items, g_object_unref);
    g_assert_null (nemo_applications_lookup ("other.desktop"));
    g_assert_null (nemo_applications_lookup ("hidden.desktop"));
    g_assert_null (nemo_applications_lookup ("game.desktop"));
    g_assert_null (nemo_applications_lookup ("../settings.desktop"));
    g_autoptr(GDesktopAppInfo) steam = nemo_applications_lookup ("steam.desktop");
    g_assert_nonnull (steam);
}

static void
test_categories (void)
{
    g_autoptr(GFileInfo) root = nemo_applications_get_file_info (NULL);
    g_assert_cmpint (g_file_info_get_file_type (root), ==, G_FILE_TYPE_DIRECTORY);
    g_autoptr(GFileInfo) settings = nemo_applications_get_file_info ("settings.desktop");
    g_assert_nonnull (settings);
    g_assert_cmpstr (g_file_info_get_attribute_string (settings, G_FILE_ATTRIBUTE_STANDARD_DESCRIPTION),
                     ==, "System Programs");
    g_autoptr(GFileInfo) office = nemo_applications_get_file_info ("flatpak.desktop");
    g_assert_cmpstr (g_file_info_get_attribute_string (office, G_FILE_ATTRIBUTE_STANDARD_DESCRIPTION),
                     ==, "Office");
}

static void
test_formats (void)
{
    const char *ids[] = { "flatpak.desktop", "snap.desktop", "image.desktop", "settings.desktop" };
    const char *formats[] = { "Flatpak", "Snap", "AppImage", NULL };
    for (guint i = 0; i < G_N_ELEMENTS (ids); i++) {
        g_autoptr(GDesktopAppInfo) app = nemo_applications_lookup (ids[i]);
        g_assert_nonnull (app);
        g_assert_cmpstr (nemo_applications_get_format (app), ==, formats[i]);
    }
}

int
main (int argc, char **argv)
{
    g_autofree char *root = g_dir_make_tmp ("nemo-applications-XXXXXX", NULL);
    g_autofree char *dir = g_build_filename (root, "applications", NULL);
    g_assert_cmpint (g_mkdir (dir, 0700), ==, 0);
    g_setenv ("XDG_DATA_HOME", root, TRUE);
    g_setenv ("XDG_DATA_DIRS", root, TRUE);
    g_setenv ("XDG_CURRENT_DESKTOP", "X-Cinnamon", TRUE);
    g_test_init (&argc, &argv, NULL);
    for (guint i = 0; i < G_N_ELEMENTS (fixtures); i++) {
        g_autofree char *path = g_build_filename (dir, fixtures[i].id, NULL);
        g_autofree char *data = g_strdup_printf ("[Desktop Entry]\nType=Application\nName=Example\n%s%s\n",
            g_str_has_prefix (fixtures[i].entry, "Exec=") ? "" : "Exec=/bin/true\n", fixtures[i].entry);
        g_assert_true (g_file_set_contents (path, data, -1, NULL));
    }
    g_test_add_func ("/applications/menu", test_menu);
    g_test_add_func ("/applications/categories", test_categories);
    g_test_add_func ("/applications/formats", test_formats);
    int status = g_test_run ();
    for (guint i = 0; i < G_N_ELEMENTS (fixtures); i++) {
        g_autofree char *path = g_build_filename (dir, fixtures[i].id, NULL);
        g_remove (path);
    }
    g_rmdir (dir);
    g_rmdir (root);
    return status;
}
