

#ifndef __NEMO_RECENT_H__
#define __NEMO_RECENT_H__

#include <gtk/gtk.h>
#include <libnemo-private/nemo-file.h>
#include <gio/gio.h>

gboolean nemo_recent_is_enabled (void);
void nemo_recent_add_folder (GFile *location);
GList *nemo_recent_get_items (void);

void nemo_recent_add_file (NemoFile *file,
			       GAppInfo *application);

#endif
