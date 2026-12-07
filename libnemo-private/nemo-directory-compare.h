/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <gio/gio.h>
#include "nemo-progress-info.h"

typedef enum {
    COMPARE_EQUAL, COMPARE_LIKELY, COMPARE_LEFT_ONLY, COMPARE_RIGHT_ONLY,
    COMPARE_LEFT_NEWER, COMPARE_RIGHT_NEWER, COMPARE_DIFFERENT, COMPARE_TYPE,
    COMPARE_UNCHECKED, COMPARE_ERROR
} NemoCompareStatus;

typedef enum {
    SYNC_SKIP, SYNC_TO_RIGHT, SYNC_TO_LEFT, SYNC_KEEP_BOTH, SYNC_DELETE, SYNC_CONFLICT
} NemoSyncAction;

typedef enum { LEFT_TO_RIGHT, RIGHT_TO_LEFT, BOTH_WAYS } NemoSyncDirection;

typedef struct {
    gboolean recursive, date, size, exact, hidden, differences;
    char *exclude;
    gboolean sync, missing, newer, times, remove;
    NemoSyncDirection direction;
} NemoCompareOptions;

typedef struct {
    char *path;
    GFileInfo *info[2];
    NemoCompareStatus status;
    NemoSyncAction action;
    gboolean selected, conflict;
} NemoCompareItem;

typedef struct {
    GFile *root[2];
    int fd[2];
    NemoCompareOptions options;
    GPtrArray *items;
    GHashTable *by_path;
    gboolean incomplete;
    guint completed;
} NemoComparison;

NemoComparison *nemo_comparison_new (GFile *left, GFile *right, const NemoCompareOptions *options);
void nemo_comparison_free (NemoComparison *comparison);
G_DEFINE_AUTOPTR_CLEANUP_FUNC (NemoComparison, nemo_comparison_free)

gboolean nemo_comparison_scan (NemoComparison *comparison, GCancellable *cancel, GError **error);
const char *nemo_compare_status (NemoCompareStatus status);
guint64 nemo_compare_volume (NemoCompareItem *item);
gboolean nemo_sync_open_roots (NemoComparison *comparison, GError **error);
gboolean nemo_sync_execute (NemoComparison *comparison, NemoProgressInfo *progress,
                            GCancellable *cancel, GError **error);
