/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-directory-compare.h"
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/vfs.h>
#include <linux/magic.h>
#endif

static gboolean
changed (GError **error)
{
    g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_BUSY,
                         _("The folders changed. Review a new preview before synchronizing."));
    return FALSE;
}

static gboolean
same_directory (int a, int b)
{
    struct stat left, right;
    return fstat (a, &left) == 0 && fstat (b, &right) == 0 &&
           left.st_dev == right.st_dev && left.st_ino == right.st_ino;
}

/* Resolve ancestors by identity, including aliases reached through symlinks. */
static gboolean
contains_directory (int parent, int child)
{
    int fd = dup (child);
    while (fd >= 0) {
        if (same_directory (fd, parent)) {
            close (fd);
            return TRUE;
        }
        int up = openat (fd, "..", O_DIRECTORY | O_RDONLY | O_CLOEXEC);
        gboolean root = up >= 0 && same_directory (up, fd);
        close (fd);
        if (root) {
            close (up);
            return FALSE;
        }
        fd = up;
    }
    return TRUE;
}

gboolean
nemo_sync_open_roots (NemoComparison *comparison, GError **error)
{
    for (int i = 0; i < 2; i++) {
        GFile *root = comparison->root[i];
        g_autofree char *path = g_file_get_path (root);
        if (!path || !g_path_is_absolute (path) || !g_file_test ("/proc/self/fd", G_FILE_TEST_IS_DIR))
            goto unavailable;

        int fd = open (path, O_DIRECTORY | O_RDONLY | O_CLOEXEC);
        if (fd == -1) goto unavailable;
        comparison->fd[i] = fd;
        if (!g_file_is_native (root)) {
#ifdef __linux__
            struct statfs fs;
            if (fstatfs (fd, &fs) || fs.f_type != FUSE_SUPER_MAGIC) goto unavailable;
#else
            goto unavailable;
#endif
            comparison->root[i] = g_file_new_for_path (path);
            g_object_unref (root);
        }
    }
    if (contains_directory (comparison->fd[0], comparison->fd[1]) ||
        contains_directory (comparison->fd[1], comparison->fd[0])) {
        g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
            _("Choose two different folders. Neither folder can be inside the other."));
        return FALSE;
    }
    return TRUE;

unavailable:
    g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_NOT_MOUNTED,
        _("Synchronization needs two accessible local or mounted folders. Mount the share first. You can still compare it using GIO."));
    return FALSE;
}

static gboolean
same_info (GFileInfo *a, GFileInfo *b)
{
    if (!a || !b) return a == b;
    return g_file_info_get_file_type (a) == g_file_info_get_file_type (b) &&
        g_file_info_get_size (a) == g_file_info_get_size (b) &&
        g_file_info_get_attribute_uint64 (a, "unix::inode") == g_file_info_get_attribute_uint64 (b, "unix::inode") &&
        g_file_info_get_attribute_uint32 (a, "unix::device") == g_file_info_get_attribute_uint32 (b, "unix::device") &&
        g_file_info_get_attribute_uint64 (a, "time::changed") == g_file_info_get_attribute_uint64 (b, "time::changed") &&
        g_file_info_get_attribute_uint32 (a, "time::changed-usec") == g_file_info_get_attribute_uint32 (b, "time::changed-usec") &&
        g_strcmp0 (g_file_info_get_etag (a), g_file_info_get_etag (b)) == 0;
}

static gboolean
validate_plan (NemoComparison *plan, GCancellable *cancel, GError **error)
{
    g_autoptr(NemoComparison) now = nemo_comparison_new (plan->root[0], plan->root[1], &plan->options);
    if (!nemo_comparison_scan (now, cancel, error)) return FALSE;
    if (!same_directory (now->fd[0], plan->fd[0]) || !same_directory (now->fd[1], plan->fd[1]) ||
        now->items->len != plan->items->len) return changed (error);

    for (guint i = 0; i < plan->items->len; i++) {
        NemoCompareItem *old = g_ptr_array_index (plan->items, i);
        NemoCompareItem *item = g_ptr_array_index (now->items, i);
        if (!g_str_equal (old->path, item->path) || old->status != item->status ||
            !same_info (old->info[0], item->info[0]) || !same_info (old->info[1], item->info[1]))
            return changed (error);
        if (!old->selected) continue;
        if (item->action == SYNC_CONFLICT && item->status != COMPARE_TYPE) {
            if (old->action != SYNC_TO_LEFT && old->action != SYNC_TO_RIGHT && old->action != SYNC_KEEP_BOTH)
                return changed (error);
        } else if (old->action != item->action || !item->selected) {
            return changed (error);
        }
        if (old->action == SYNC_DELETE && (now->incomplete || plan->options.direction == BOTH_WAYS))
            return changed (error);
        g_autofree char *dir = g_path_get_dirname (item->path);
        NemoCompareItem *parent = g_hash_table_lookup (plan->by_path, dir);
        if (parent && (!parent->info[0] || !parent->info[1]) && !parent->selected && old->action != SYNC_DELETE) {
            g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                _("Select the missing parent folder as well, or deselect its contents."));
            return FALSE;
        }
    }
    return TRUE;
}

typedef struct {
    NemoComparison *plan;
    NemoProgressInfo *progress;
    GCancellable *cancel;
    const char *program;
    guint64 total, transferred;
    gint64 start;
} Transfer;

static void
report_progress (Transfer *transfer, const char *file, guint64 bytes)
{
    if (!transfer->progress) return;
    guint64 done = MIN (transfer->transferred + bytes, transfer->total);
    double elapsed = (g_get_monotonic_time () - transfer->start) / 1000000.0;
    double speed = elapsed > 0 ? done / elapsed : 0;
    g_autofree char *size = g_format_size (done);
    g_autofree char *total = g_format_size (transfer->total);
    g_autofree char *rate = g_format_size (speed);
    g_autofree char *details = g_strdup_printf (_("%s of %s · %s/s"), size, total, rate);
    if (speed > 0 && elapsed > 1 && done < transfer->total) {
        char *eta = g_strdup_printf (_("%s · about %.0f s remaining"), details, (transfer->total - done) / speed);
        g_free (details);
        details = eta;
    }
    if (file) {
        g_autofree char *name = g_filename_display_name (file);
        nemo_progress_info_take_status (transfer->progress, g_strdup_printf (_("Synchronizing %s"), name));
    }
    nemo_progress_info_set_details (transfer->progress, details);
    if (transfer->total) nemo_progress_info_set_progress (transfer->progress, done, transfer->total);
}

static void
stop_rsync (GCancellable *cancel, GSubprocess *child)
{
    g_subprocess_send_signal (child, SIGINT);
}

static const char *
rsync_error (int code, const char *message)
{
    if (strstr (message, "Permission denied") || strstr (message, "Read-only file system"))
        return _("Permission denied. Check the folder permissions.");
    if (strstr (message, "No space left") || strstr (message, "Disk quota exceeded"))
        return _("There is not enough space at the destination.");
    if (code == 24 || strstr (message, "vanished")) return _("Files changed during the transfer.");
    if (code == 10 || code == 12 || code == 30 || code == 35 || strstr (message, "Transport endpoint") ||
        strstr (message, "Input/output error")) return _("The connection or drive became unavailable.");
    if (code == 23) return _("Only part of the data could be transferred.");
    return _("The transfer failed.");
}

/* A NUL-separated allow-list is the only source of recursion. In particular,
 * listing a directory must never implicitly include an unchecked child. */
static gboolean
run_rsync (Transfer *transfer, int side, GString *list, const char *single,
           guint64 volume, guint count, gboolean preview, GError **error)
{
    NemoComparison *plan = transfer->plan;
    if (g_cancellable_set_error_if_cancelled (transfer->cancel, error)) return FALSE;
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new (
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_MERGE);
    g_subprocess_launcher_setenv (launcher, "LC_ALL", "C", TRUE);
    for (int i = 0; i < 2; i++) {
        int fd = dup (plan->fd[i == 0 ? side : 1 - side]);
        if (fd < 0) return changed (error);
        g_subprocess_launcher_take_fd (launcher, fd, 5 + i);
    }
    const char *argv[22];
    int n = 0;
    argv[n++] = transfer->program;
    argv[n++] = "--no-recursive";
    argv[n++] = "--dirs";
    argv[n++] = "--no-implied-dirs";
    argv[n++] = "--out-format=FILE %n";
    argv[n++] = "--info=progress2";
    argv[n++] = "--no-human-readable";
    argv[n++] = "--outbuf=L";
    if (preview) argv[n++] = "--dry-run";
    if (plan->options.times) argv[n++] = "--times";
    if (plan->options.exact) argv[n++] = "--checksum";
    /* The plan can explicitly resolve an equal-size, equal-time conflict. */
    argv[n++] = "--ignore-times";

    g_autofree char *src = NULL, *dst = NULL;
    if (single) {
        g_autofree char *copy = g_strconcat (single, side ? ".right" : ".left", NULL);
        src = g_strconcat ("/proc/self/fd/5/", single, NULL);
        dst = g_strconcat ("/proc/self/fd/6/", copy, NULL);
        struct stat st;
        if (g_hash_table_contains (plan->by_path, copy) ||
            fstatat (plan->fd[1 - side], copy, &st, AT_SYMLINK_NOFOLLOW) == 0 ||
            errno != ENOENT) {
            g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_EXISTS,
                _("A .left or .right copy already exists. Choose another conflict resolution."));
            return FALSE;
        }
        argv[n++] = "--ignore-existing";
    } else {
        g_autofree char *tmp = NULL;
        int fd = g_file_open_tmp ("nemo-sync-XXXXXX", &tmp, error);
        if (fd < 0) return FALSE;
        g_subprocess_launcher_take_stdin_fd (launcher, fd);
        if (g_unlink (tmp)) return changed (error);
        for (gsize pos = 0; pos < list->len;) {
            ssize_t written = write (fd, list->str + pos, list->len - pos);
            if (written <= 0) {
                g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_FAILED, _("Could not write the transfer list."));
                return FALSE;
            }
            pos += written;
        }
        if (lseek (fd, 0, SEEK_SET) < 0) return changed (error);
        argv[n++] = "--from0";
        argv[n++] = "--files-from=-";
    }
    argv[n++] = "--";
    argv[n++] = src ? src : "/proc/self/fd/5/";
    argv[n++] = dst ? dst : "/proc/self/fd/6/";
    argv[n] = NULL;

    g_autoptr(GSubprocess) child = g_subprocess_launcher_spawnv (launcher, argv, error);
    if (!child) return FALSE;
    gulong handler = g_cancellable_connect (transfer->cancel, G_CALLBACK (stop_rsync), child, NULL);
    g_autoptr(GDataInputStream) output = g_data_input_stream_new (g_subprocess_get_stdout_pipe (child));
    g_data_input_stream_set_newline_type (output, G_DATA_STREAM_NEWLINE_TYPE_ANY);
    g_autoptr(GString) messages = g_string_new (NULL);
    char *line;
    guint64 current = 0;
    guint finished = 0;
    while ((line = g_data_input_stream_read_line (output, NULL, NULL, NULL))) {
        const char *text = g_strchug (line);
        if (g_str_has_prefix (text, "rsync") && messages->len < 2048)
            g_string_append_printf (messages, "%s\n", text);
        else if (!preview && g_str_has_prefix (text, "FILE "))
            report_progress (transfer, text + 5, current);
        else if (!preview && g_ascii_isdigit (*text)) {
            const char *counter = strstr (text, "(xfr#");
            if (counter) finished = g_ascii_strtoull (counter + 5, NULL, 10);
            current = g_ascii_strtoull (text, NULL, 10);
            report_progress (transfer, NULL, current);
        }
        g_free (line);
    }
    gboolean waited = g_subprocess_wait (child, NULL, error);
    g_cancellable_disconnect (transfer->cancel, handler);
    if (!preview) plan->completed += MIN (finished, count);
    if (!waited || g_cancellable_set_error_if_cancelled (transfer->cancel, error)) return FALSE;
    if (!g_subprocess_get_successful (child)) {
        int code = g_subprocess_get_if_exited (child) ? g_subprocess_get_exit_status (child) : -1;
        g_autofree char *detail = g_utf8_make_valid (messages->str, -1);
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED, "%s\n%s",
                     rsync_error (code, detail), detail);
        return FALSE;
    }
    if (!preview) {
        transfer->transferred += volume;
        plan->completed += count - MIN (finished, count);
        report_progress (transfer, NULL, 0);
    }
    return TRUE;
}

static gboolean
transfer_selected (Transfer *transfer, gboolean preview, GError **error)
{
    NemoComparison *plan = transfer->plan;
    for (int side = 0; side < 2; side++) {
        g_autoptr(GString) list = g_string_new (NULL);
        guint count = 0;
        guint64 bytes = 0;
        for (guint i = 0; i < plan->items->len; i++) {
            NemoCompareItem *item = g_ptr_array_index (plan->items, i);
            if (!item->selected) continue;
            if (item->action == SYNC_KEEP_BOTH) {
                if (!run_rsync (transfer, side, NULL, item->path, g_file_info_get_size (item->info[side]),
                                1, preview, error)) return FALSE;
            } else if (item->action == (side ? SYNC_TO_LEFT : SYNC_TO_RIGHT)) {
                /* rsync treats leading # and ; as comments even with --from0. */
                g_string_append (list, "./");
                g_string_append (list, item->path);
                g_string_append_c (list, 0);
                count++;
                bytes += nemo_compare_volume (item);
            }
        }
        if (count && !run_rsync (transfer, side, list, NULL, bytes, count, preview, error)) return FALSE;
    }
    return TRUE;
}

/* Only remove reviewed regular files. Never pass --delete to rsync.
 * Walk each parent without following links and recheck the missing source. */
static gboolean
delete_file (NemoComparison *plan, NemoCompareItem *item, GError **error)
{
    int side = item->info[0] ? 0 : 1;
    GFileInfo *info = item->info[side];
    g_auto(GStrv) parts = g_strsplit (item->path, "/", -1);
    int fd = dup (plan->fd[side]);
    int i;
    for (i = 0; parts[i + 1] && fd >= 0; i++) {
        int child = openat (fd, parts[i], O_RDONLY | O_NOFOLLOW | O_DIRECTORY | O_CLOEXEC);
        close (fd);
        fd = child;
    }
    if (fd < 0) return changed (error);
    struct stat st;
    gboolean valid = fstatat (plan->fd[1 - side], item->path, &st, AT_SYMLINK_NOFOLLOW) < 0 && errno == ENOENT &&
        fstatat (fd, parts[i], &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISREG (st.st_mode) &&
        st.st_ino == g_file_info_get_attribute_uint64 (info, "unix::inode") &&
        st.st_dev == g_file_info_get_attribute_uint32 (info, "unix::device") &&
        st.st_size == g_file_info_get_size (info) &&
        st.st_ctim.tv_sec == g_file_info_get_attribute_uint64 (info, "time::changed") &&
        st.st_ctim.tv_nsec / 1000 == g_file_info_get_attribute_uint32 (info, "time::changed-usec");
    if (!valid) {
        close (fd);
        return changed (error);
    }
    int result = unlinkat (fd, parts[i], 0);
    int saved_errno = errno;
    close (fd);
    if (result != 0) {
        g_set_error_literal (error, G_IO_ERROR, g_io_error_from_errno (saved_errno), g_strerror (saved_errno));
        return FALSE;
    }
    plan->completed++;
    return TRUE;
}

gboolean
nemo_sync_execute (NemoComparison *plan, NemoProgressInfo *progress, GCancellable *cancel, GError **error)
{
    g_autofree char *program = g_find_program_in_path ("rsync");
    if (!program) {
        g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, _("Synchronization requires rsync."));
        return FALSE;
    }
    if (!plan->options.sync || plan->fd[0] < 0 || plan->fd[1] < 0) return changed (error);
    Transfer transfer = { plan, progress, cancel, program, 0, 0, 0 };
    if (progress) nemo_progress_info_set_status (progress, _("Checking the transfer plan…"));
    if (g_cancellable_set_error_if_cancelled (cancel, error) ||
        !validate_plan (plan, cancel, error)) return FALSE;
    for (guint i = 0; i < plan->items->len; i++) {
        NemoCompareItem *item = g_ptr_array_index (plan->items, i);
        if (item->selected) transfer.total += nemo_compare_volume (item);
    }
    if (!transfer_selected (&transfer, TRUE, error) || !validate_plan (plan, cancel, error)) return FALSE;
    transfer.start = g_get_monotonic_time ();
    if (!transfer_selected (&transfer, FALSE, error)) return FALSE;
    for (guint i = 0; i < plan->items->len; i++) {
        NemoCompareItem *item = g_ptr_array_index (plan->items, i);
        if (g_cancellable_set_error_if_cancelled (cancel, error)) return FALSE;
        if (item->selected && item->action == SYNC_DELETE && !delete_file (plan, item, error)) return FALSE;
    }
    return TRUE;
}
