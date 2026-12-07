/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <src/nemo-program.h>
#include <glib/gstdio.h>

static void
test_types (void)
{
    static const struct {
        const char *name;
        const char *mime;
        NemoProgramType type;
    } cases[] = {
        { "Beispiel.Setup.exe", "application/x-msdownload", NEMO_PROGRAM_WINDOWS },
        { "Setup.EXE", "application/octet-stream", NEMO_PROGRAM_WINDOWS },
        { "Setup.Msi", "application/x-msi", NEMO_PROGRAM_MSI },
        { "driver.dll", "application/vnd.microsoft.portable-executable", NEMO_PROGRAM_NONE },
        { "Setup.exe.txt", "text/plain", NEMO_PROGRAM_NONE },
        { "script.sh", "application/x-shellscript", NEMO_PROGRAM_SHELL },
        { "script.php", "application/x-php", NEMO_PROGRAM_NONE },
        { "tool", "application/x-executable", NEMO_PROGRAM_NATIVE },
        { "tool.AppImage", "application/vnd.appimage", NEMO_PROGRAM_NATIVE },
        { "tool.deb", "application/vnd.debian.binary-package", NEMO_PROGRAM_PACKAGE },
        { "tool.flatpakref", "application/vnd.flatpak.ref", NEMO_PROGRAM_PACKAGE },
        { "image.iso", "application/x-cd-image", NEMO_PROGRAM_NONE }
    };

    for (guint i = 0; i < G_N_ELEMENTS (cases); i++)
        g_assert_cmpint (nemo_program_type (cases[i].name, cases[i].mime), ==, cases[i].type);
}

static void
test_wine_fallback (void)
{
    const char *mime = "application/x-nemo-test-windows";
    g_autofree char *dir = g_dir_make_tmp ("nemo-program-XXXXXX", NULL);
    g_assert_nonnull (dir);
    g_autofree char *wine = g_build_filename (dir, "wine", NULL);
    g_autofree char *path = g_strdup (g_getenv ("PATH"));
    g_setenv ("PATH", dir, TRUE);
    g_assert_null (nemo_program_applications (NEMO_PROGRAM_WINDOWS, mime));
    g_assert_true (g_file_set_contents (wine, "", 0, NULL));
    g_assert_cmpint (g_chmod (wine, 0700), ==, 0);
    GList *apps = nemo_program_applications (NEMO_PROGRAM_WINDOWS, mime);
    g_assert_cmpuint (g_list_length (apps), ==, 1);
    g_assert_cmpstr (g_app_info_get_name (apps->data), ==, "Wine");
    g_assert_true (g_app_info_supports_files (apps->data));
    g_list_free_full (apps, g_object_unref);
    g_assert_null (nemo_program_applications (NEMO_PROGRAM_PACKAGE, mime));
    g_setenv ("PATH", path, TRUE);
    g_remove (wine);
    g_rmdir (dir);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/program/types", test_types);
    g_test_add_func ("/program/wine-fallback", test_wine_fallback);
    return g_test_run ();
}
