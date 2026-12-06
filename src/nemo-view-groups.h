/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "nemo-view.h"
#include "nemo-grouping.h"

typedef struct {
    NemoGroupKey key;
    char *sort_key;
    guint count;
    gboolean collapsed;
    GSequenceIter *position;
    int y;  /* Header position in canvas pixels. */
} NemoFileGroup;

struct NemoViewGroups {
    NemoGroupMode mode;
    gboolean reversed;
    gboolean show_count;
    gboolean hiding;
    GHashTable *files;     /* NemoFile -> NemoFileGroup, including collapsed files */
    GHashTable *by_key;
    GHashTable *collapsed;
    GHashTable *dirty;
    GSequence *ordered;
    NemoFileGroup *focus;
    NemoGroupCalendar calendar;
    guint day_timer;
};

typedef enum {
    NEMO_GROUP_ADD, NEMO_GROUP_CHANGE, NEMO_GROUP_REMOVE, NEMO_GROUP_SKIP
} NemoGroupEvent;

void nemo_view_groups_load (NemoView *view);
void nemo_view_groups_clear (NemoView *view);
void nemo_view_groups_add_menu (NemoView *view, GtkActionGroup *actions);
void nemo_view_groups_bind_preferences (GtkBuilder *builder);
NemoGroupEvent nemo_view_groups_track (NemoView *view, NemoFile *file, NemoGroupEvent event);
void nemo_view_groups_flush (NemoView *view);
int nemo_view_groups_compare (gconstpointer a, gconstpointer b, gpointer data);
void nemo_view_groups_toggle (NemoView *view, NemoFileGroup *group);
gboolean nemo_view_groups_key (GtkWidget *widget, GdkEventKey *event, NemoView *view);
int nemo_view_groups_height (GtkWidget *widget);
void nemo_view_groups_draw (NemoView *view, GtkWidget *widget, cairo_t *cr, NemoFileGroup *group,
                            int x, int y, int width, int height);
