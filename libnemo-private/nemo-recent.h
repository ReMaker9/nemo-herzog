

#ifndef __NEMO_RECENT_H__
#define __NEMO_RECENT_H__

#include <gtk/gtk.h>
#include <libnemo-private/nemo-file.h>
#include <gio/gio.h>

typedef enum {
    NEMO_RECENT_ALL,
    NEMO_RECENT_FOLDERS,
    NEMO_RECENT_FILES,
    NEMO_RECENT_SYSTEM,
    NEMO_RECENT_N_FILTERS
} NemoRecentFilter;

gboolean   nemo_recent_system_available (void);
gboolean   nemo_recent_matches        (NemoRecentFilter filter, gboolean system, gboolean folder);
gboolean   nemo_recent_clear          (NemoRecentFilter filter, GError **error);
void       nemo_recent_init           (void);
gboolean   nemo_recent_is_enabled     (void);
void       nemo_recent_add_folder     (GFile       *location);
void       nemo_recent_add_file       (NemoFile    *file,
                                       GAppInfo    *application);
gboolean   nemo_recent_remove_items   (const GList *files, GError **error);

/* Pass NULL for the directory itself. The caller owns the returned infos. */
GFileInfo *nemo_recent_get_file_info  (const char  *name);
GList     *nemo_recent_get_file_infos (void);

#endif
