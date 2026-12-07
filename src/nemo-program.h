/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <gio/gio.h>

typedef enum {
    NEMO_PROGRAM_NONE,
    NEMO_PROGRAM_WINDOWS,
    NEMO_PROGRAM_MSI,
    NEMO_PROGRAM_PACKAGE,
    NEMO_PROGRAM_NATIVE,
    NEMO_PROGRAM_SHELL
} NemoProgramType;

NemoProgramType nemo_program_type (const char *name, const char *mime_type);
GList *nemo_program_applications (NemoProgramType type, const char *mime_type);
