/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "nemo-program.h"
#include <string.h>

NemoProgramType
nemo_program_type (const char *name, const char *mime_type)
{
    const char *suffix = strrchr (name, '.');
    static const char * const packages[] = {
        "application/vnd.debian.binary-package", "application/x-deb",
        "application/x-rpm", "application/vnd.flatpak", "application/vnd.flatpak.ref", NULL
    };

    /* Windows libraries and drivers can share the same content type as EXEs. */
    if (suffix && !g_ascii_strcasecmp (suffix, ".exe")) return NEMO_PROGRAM_WINDOWS;
    if (g_str_equal (mime_type, "application/x-msi") ||
        (suffix && !g_ascii_strcasecmp (suffix, ".msi"))) return NEMO_PROGRAM_MSI;
    if (g_strv_contains (packages, mime_type)) return NEMO_PROGRAM_PACKAGE;
    if (g_content_type_is_a (mime_type, "application/x-shellscript")) return NEMO_PROGRAM_SHELL;
    if (g_str_equal (mime_type, "application/x-executable") ||
        g_str_equal (mime_type, "application/x-pie-executable") ||
        g_str_equal (mime_type, "application/vnd.appimage") ||
        g_str_equal (mime_type, "application/x-iso9660-appimage")) return NEMO_PROGRAM_NATIVE;
    return NEMO_PROGRAM_NONE;
}

/* Some distributions ship Wine without registering its desktop file. */
GList *
nemo_program_applications (NemoProgramType type, const char *mime_type)
{
    /* AppImages also inherit disk image handlers, including disk writers. */
    if (type == NEMO_PROGRAM_NATIVE) return g_app_info_get_recommended_for_type (mime_type);

    GList *apps = g_app_info_get_all_for_type (mime_type);
    if (type != NEMO_PROGRAM_WINDOWS && type != NEMO_PROGRAM_MSI) return apps;

    for (GList *l = apps; l; l = l->next) {
        const char *executable = g_app_info_get_executable (l->data);
        if (!executable) continue;
        g_autofree char *name = g_path_get_basename (executable);
        if (g_str_equal (name, "wine") || g_str_equal (name, "wine64")) return apps;
    }

    g_autofree char *wine = g_find_program_in_path ("wine");
    const char *command = wine ? "wine start /unix" : "wine64 start /unix";
    if (!wine) wine = g_find_program_in_path ("wine64");
    if (wine) {
        GAppInfo *app = g_app_info_create_from_commandline (command, "Wine", G_APP_INFO_CREATE_NONE, NULL);
        if (app) apps = g_list_prepend (apps, app);
    }
    return apps;
}
