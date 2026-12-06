/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <glib.h>

typedef struct _NemoTypeahead NemoTypeahead;

NemoTypeahead *nemo_typeahead_new          (const char *text);
gboolean       nemo_typeahead_add          (NemoTypeahead *search,
                                            const char    *name,
                                            gboolean       directory,
                                            guint          position);
gint           nemo_typeahead_get_position (NemoTypeahead *search);
void           nemo_typeahead_free         (NemoTypeahead *search);
