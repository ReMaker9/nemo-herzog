/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-directory-compare.h"
#include <glib/gi18n.h>
#include <unistd.h>

#define COMPARE_ATTRIBUTES "standard::name,standard::type,standard::size,standard::is-hidden," \
    "standard::is-symlink,access::can-read,time::modified,time::modified-usec," \
    "time::changed,time::changed-usec,unix::device,unix::inode,unix::is-mountpoint,etag::value"

static void
item_free (gpointer data)
{
    NemoCompareItem *item = data;
    g_clear_object (&item->info[0]);
    g_clear_object (&item->info[1]);
    g_free (item->path);
    g_free (item);
}

NemoComparison *
nemo_comparison_new (GFile *left, GFile *right, const NemoCompareOptions *options)
{
    NemoComparison *comparison = g_new0 (NemoComparison, 1);
    comparison->root[0] = g_object_ref (left);
    comparison->root[1] = g_object_ref (right);
    comparison->fd[0] = comparison->fd[1] = -1;
    comparison->options = *options;
    comparison->options.exclude = g_strdup (options->exclude ? options->exclude : "");
    comparison->items = g_ptr_array_new_with_free_func (item_free);
    comparison->by_path = g_hash_table_new (g_str_hash, g_str_equal);
    return comparison;
}

void
nemo_comparison_free (NemoComparison *comparison)
{
    for (int i = 0; i < 2; i++) {
        g_object_unref (comparison->root[i]);
        if (comparison->fd[i] >= 0) close (comparison->fd[i]);
    }
    g_free (comparison->options.exclude);
    g_hash_table_unref (comparison->by_path);
    g_ptr_array_unref (comparison->items);
    g_free (comparison);
}

const char *
nemo_compare_status (NemoCompareStatus status)
{
    static const char * const labels[] = {
        N_("Identical"), N_("Probably identical"), N_("Only on the left"), N_("Only on the right"),
        N_("Left is newer"), N_("Right is newer"), N_("Different contents"), N_("Different object types"),
        N_("Not checked"), N_("Error")
    };
    return _(labels[status]);
}

static gboolean
excluded (const char *path, GFileInfo *info, char **patterns)
{
    for (int i = 0; patterns[i]; i++) {
        const char *pat = patterns[i];
        if (!*pat) continue;
        if (g_str_has_suffix (pat, "/")) {
            if (g_file_info_get_file_type (info) != G_FILE_TYPE_DIRECTORY) continue;
            g_autofree char *dir = g_strconcat (path, "/", NULL);
            g_autofree char *name = g_strconcat (g_file_info_get_name (info), "/", NULL);
            if (g_pattern_match_simple (pat, name) || g_pattern_match_simple (pat, dir)) return TRUE;
        } else if (g_pattern_match_simple (pat, g_file_info_get_name (info)) ||
                   g_pattern_match_simple (pat, path)) return TRUE;
    }
    return FALSE;
}

static NemoCompareStatus
compare_contents (NemoComparison *comparison, NemoCompareItem *item, GCancellable *cancel)
{
    g_autoptr(GFile) left = g_file_resolve_relative_path (comparison->root[0], item->path);
    g_autoptr(GFile) right = g_file_resolve_relative_path (comparison->root[1], item->path);
    g_autoptr(GFileInputStream) a = g_file_read (left, cancel, NULL);
    g_autoptr(GFileInputStream) b = g_file_read (right, cancel, NULL);
    if (!a || !b) return COMPARE_UNCHECKED;

    guint8 first[65536], second[65536];
    for (;;) {
        gsize n, m;
        if (!g_input_stream_read_all (G_INPUT_STREAM (a), first, sizeof first, &n, cancel, NULL) ||
            !g_input_stream_read_all (G_INPUT_STREAM (b), second, sizeof second, &m, cancel, NULL))
            return COMPARE_ERROR;
        if (n != m || memcmp (first, second, n)) return COMPARE_DIFFERENT;
        if (n == 0) return COMPARE_EQUAL;
    }
}

static int
compare_dates (NemoCompareItem *item)
{
    g_autoptr(GDateTime) a = g_file_info_get_modification_date_time (item->info[0]);
    g_autoptr(GDateTime) b = g_file_info_get_modification_date_time (item->info[1]);
    return a && b ? g_date_time_compare (a, b) : 0;
}

static NemoCompareStatus
compare_files (NemoComparison *comparison, NemoCompareItem *item, GCancellable *cancel)
{
    NemoCompareOptions *options = &comparison->options;
    int date = options->date ? compare_dates (item) : 0;
    gboolean exact = options->exact || (options->sync && !date && options->direction == BOTH_WAYS);
    gboolean different_size = g_file_info_get_size (item->info[0]) != g_file_info_get_size (item->info[1]);
    if (options->size && !exact &&
        (!g_file_info_has_attribute (item->info[0], "standard::size") ||
         !g_file_info_has_attribute (item->info[1], "standard::size"))) return COMPARE_UNCHECKED;
    if (!exact && options->date &&
        (!g_file_info_has_attribute (item->info[0], "time::modified") ||
         !g_file_info_has_attribute (item->info[1], "time::modified"))) return COMPARE_UNCHECKED;
    if (exact && !different_size) {
        NemoCompareStatus status = compare_contents (comparison, item, cancel);
        if (status != COMPARE_DIFFERENT) return status;
    }
    if (date) return date > 0 ? COMPARE_LEFT_NEWER : COMPARE_RIGHT_NEWER;
    if (exact || (options->size && different_size)) return COMPARE_DIFFERENT;
    return COMPARE_LIKELY;
}

static NemoSyncAction
plan_item (NemoComparison *comparison, NemoCompareItem *item)
{
    NemoCompareOptions *options = &comparison->options;
    gboolean both = options->direction == BOTH_WAYS;
    gboolean from_left = item->status == COMPARE_LEFT_ONLY || item->status == COMPARE_LEFT_NEWER;
    gboolean forward = both || (from_left == (options->direction == LEFT_TO_RIGHT));
    NemoSyncAction copy = from_left ? SYNC_TO_RIGHT : SYNC_TO_LEFT;

    switch (item->status) {
    case COMPARE_LEFT_ONLY:
    case COMPARE_RIGHT_ONLY:
        if (forward) return options->missing ? copy : SYNC_SKIP;
        if (options->remove && !comparison->incomplete &&
            g_file_info_get_file_type (item->info[!from_left]) == G_FILE_TYPE_REGULAR)
            return SYNC_DELETE;
        return SYNC_SKIP;
    case COMPARE_LEFT_NEWER:
    case COMPARE_RIGHT_NEWER:
        if (!options->newer) return SYNC_SKIP;
        return forward ? copy : SYNC_CONFLICT;
    case COMPARE_DIFFERENT:
        if (item->info[0] && g_file_info_get_file_type (item->info[0]) == G_FILE_TYPE_DIRECTORY)
            return SYNC_SKIP;
        return SYNC_CONFLICT;
    case COMPARE_TYPE:
        return SYNC_CONFLICT;
    default:
        return SYNC_SKIP;
    }
}

guint64
nemo_compare_volume (NemoCompareItem *item)
{
    guint64 bytes = 0;
    for (int i = 0; i < 2; i++) {
        if (!item->info[i] || g_file_info_get_file_type (item->info[i]) != G_FILE_TYPE_REGULAR) continue;
        if (item->action == SYNC_KEEP_BOTH || item->action == (i ? SYNC_TO_LEFT : SYNC_TO_RIGHT))
            bytes += g_file_info_get_size (item->info[i]);
    }
    return bytes;
}

/* Build the union before classifying missing entries. A failed enumeration
 * must never turn the other side into a list of deletion candidates. */
static gboolean
read_directory (NemoComparison *comparison, const char *path, int side, GHashTable *children,
                GCancellable *cancel, GError **error)
{
    g_autoptr(GFile) dir = g_file_resolve_relative_path (comparison->root[side], path);
    g_autoptr(GFileEnumerator) files = g_file_enumerate_children (dir, COMPARE_ATTRIBUTES,
                                            G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, cancel, error);
    if (!files) return FALSE;
    GFileInfo *info;
    while ((info = g_file_enumerator_next_file (files, cancel, error))) {
        const char *name = g_file_info_get_name (info);
        if (!name || !*name || strchr (name, '/') || g_str_equal (name, ".") || g_str_equal (name, "..")) {
            g_object_unref (info);
            g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_INVALID_FILENAME, _("Invalid relative file name"));
            return FALSE;
        }
        NemoCompareItem *item = g_hash_table_lookup (children, name);
        if (!item) {
            item = g_new0 (NemoCompareItem, 1);
            item->path = g_build_filename (path, name, NULL);
            g_hash_table_insert (children, g_strdup (name), item);
        }
        if (item->info[side]) {
            g_object_unref (info);
            g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_BUSY,
                                 _("The folders changed. Review a new preview before synchronizing."));
            return FALSE;
        }
        item->info[side] = info;
    }
    return !*error;
}

static gboolean
scan_directory (NemoComparison *comparison, NemoCompareItem *parent, char **patterns,
                GCancellable *cancel, GError **error)
{
    const char *path = parent ? parent->path : "";
    g_autoptr(GHashTable) children = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, item_free);
    for (int i = 0; i < 2; i++) {
        if (parent && !parent->info[i]) continue;
        g_autoptr(GError) local = NULL;
        if (!read_directory (comparison, path, i, children, cancel, &local)) {
            if (!parent || g_error_matches (local, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
                g_propagate_error (error, g_steal_pointer (&local));
                return FALSE;
            }
            parent->status = COMPARE_UNCHECKED;
            comparison->incomplete = TRUE;
            return TRUE;
        }
    }

    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init (&iter, children);
    while (g_hash_table_iter_next (&iter, &key, &value)) {
        if (g_cancellable_set_error_if_cancelled (cancel, error)) return FALSE;
        NemoCompareItem *item = value;
        gboolean skip = FALSE, unreadable = FALSE;
        for (int i = 0; i < 2; i++) {
            GFileInfo *info = item->info[i];
            if (!info) continue;
            if ((!comparison->options.recursive && g_file_info_get_file_type (info) == G_FILE_TYPE_DIRECTORY) ||
                (!comparison->options.hidden && g_file_info_get_is_hidden (info)) ||
                excluded (item->path, info, patterns)) skip = TRUE;
            if (g_file_info_get_is_symlink (info) ||
                g_file_info_get_attribute_boolean (info, G_FILE_ATTRIBUTE_UNIX_IS_MOUNTPOINT) ||
                (g_file_info_has_attribute (info, G_FILE_ATTRIBUTE_ACCESS_CAN_READ) &&
                 !g_file_info_get_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_READ)))
                unreadable = TRUE;
        }
        if (skip) continue;
        g_hash_table_iter_steal (&iter);
        g_free (key);
        g_ptr_array_add (comparison->items, item);
        g_hash_table_insert (comparison->by_path, item->path, item);

        GFileInfo *a = item->info[0], *b = item->info[1];
        GFileType type = g_file_info_get_file_type (a ? a : b);
        if (unreadable || (type != G_FILE_TYPE_REGULAR && type != G_FILE_TYPE_DIRECTORY)) {
            item->status = COMPARE_UNCHECKED;
        } else if (a && b && type != g_file_info_get_file_type (b)) {
            item->status = COMPARE_TYPE;
        } else {
            item->status = !a ? COMPARE_RIGHT_ONLY : !b ? COMPARE_LEFT_ONLY : COMPARE_EQUAL;
            if (type == G_FILE_TYPE_DIRECTORY) {
                if (!scan_directory (comparison, item, patterns, cancel, error)) return FALSE;
            } else if (a && b) {
                item->status = compare_files (comparison, item, cancel);
            }
        }
        if (item->status >= COMPARE_UNCHECKED) comparison->incomplete = TRUE;
        if (parent && parent->info[0] && parent->info[1]) {
            if (item->status > COMPARE_LIKELY) parent->status = COMPARE_DIFFERENT;
            else if (item->status == COMPARE_LIKELY && parent->status == COMPARE_EQUAL)
                parent->status = COMPARE_LIKELY;
        }
    }
    return !g_cancellable_set_error_if_cancelled (cancel, error);
}

static gint
compare_paths (gconstpointer a, gconstpointer b)
{
    const NemoCompareItem *left = *(NemoCompareItem * const *) a;
    const NemoCompareItem *right = *(NemoCompareItem * const *) b;
    return strcmp (left->path, right->path);
}

gboolean
nemo_comparison_scan (NemoComparison *comparison, GCancellable *cancel, GError **error)
{
    if (comparison->options.sync && !nemo_sync_open_roots (comparison, error)) return FALSE;
    g_auto(GStrv) patterns = g_strsplit_set (comparison->options.exclude, ";\n", -1);
    for (int i = 0; patterns[i]; i++) g_strstrip (patterns[i]);
    if (!scan_directory (comparison, NULL, patterns, cancel, error)) return FALSE;
    g_ptr_array_sort (comparison->items, compare_paths);
    for (guint i = 0; i < comparison->items->len; i++) {
        NemoCompareItem *item = g_ptr_array_index (comparison->items, i);
        item->action = plan_item (comparison, item);
        item->conflict = item->action == SYNC_CONFLICT;
        item->selected = item->action != SYNC_SKIP && !item->conflict;
    }
    return TRUE;
}
