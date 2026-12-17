/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <gio/gdesktopappinfo.h>

GDesktopAppInfo *nemo_applications_lookup        (const char *id);
GFileInfo       *nemo_applications_get_file_info (const char *id);
GList           *nemo_applications_get_file_list (void);
const char      *nemo_applications_get_format    (GDesktopAppInfo *app);
