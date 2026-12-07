/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <libnemo-private/nemo-directory-compare.h>
#include <glib/gstdio.h>
#include <utime.h>
#include <unistd.h>

static char *root, *left, *right;
static NemoCompareOptions options;
static GCancellable *cancel;

static void
put (const char *folder, const char *name, const char *text, time_t when)
{
    g_autofree char *path = g_build_filename (folder, name, NULL);
    g_autofree char *dir = g_path_get_dirname (path);
    g_assert_cmpint (g_mkdir_with_parents (dir, 0700), ==, 0);
    g_assert_true (g_file_set_contents (path, text, -1, NULL));
    struct utimbuf times = { when, when };
    g_assert_cmpint (utime (path, &times), ==, 0);
}

static void
check (const char *folder, const char *name, const char *expected)
{
    g_autofree char *path = g_build_filename (folder, name, NULL);
    g_autofree char *text = NULL;
    if (expected) {
        g_assert_true (g_file_get_contents (path, &text, NULL, NULL));
        g_assert_cmpstr (text, ==, expected);
    } else g_assert_false (g_file_test (path, G_FILE_TEST_EXISTS));
}

static NemoComparison *
scan (void)
{
    g_autoptr(GFile) a = g_file_new_for_path (left);
    g_autoptr(GFile) b = g_file_new_for_path (right);
    NemoComparison *plan = nemo_comparison_new (a, b, &options);
    g_autoptr(GError) error = NULL;
    nemo_comparison_scan (plan, cancel, &error);
    g_assert_no_error (error);
    return plan;
}

static NemoCompareItem *
get (NemoComparison *plan, const char *path)
{
    NemoCompareItem *item = g_hash_table_lookup (plan->by_path, path);
    g_assert_nonnull (item);
    return item;
}

static void
execute (NemoComparison *plan)
{
    g_autoptr(GError) error = NULL;
    gboolean ok = nemo_sync_execute (plan, NULL, cancel, &error);
    g_assert_no_error (error);
    g_assert_true (ok);
}

static void
test_compare (void)
{
    g_autoptr(NemoComparison) empty = scan ();
    g_assert_cmpuint (empty->items->len, ==, 0);
    put (left, "same", "abc", 12);
    put (right, "same", "abc", 12);
    put (left, "changed", "abc", 12);
    put (right, "changed", "def", 12);
    put (left, "longer", "abc#", 12);
    put (right, "longer", "abc", 12);
    put (left, "later", "x", 20);
    put (right, "later", "y", 30);
    put (left, "folder/child", "a", 20);
    put (right, "folder", "b", 20);
    put (left, ".hidden", "c", 30);
    put (left, "deep/more/test.tmp", "x", 12);
    put (right, "node_modules/file", "a", 20);
    g_autofree char *link = g_build_filename (left, "loop", NULL);
    g_assert_cmpint (symlink (left, link), ==, 0);
    options.exclude = "*.tmp; node_modules/";
    g_autoptr(NemoComparison) fast = scan ();
    g_assert_cmpint (get (fast, "same")->status, ==, COMPARE_LIKELY);
    g_assert_cmpint (get (fast, "changed")->status, ==, COMPARE_LIKELY);
    g_assert_cmpint (get (fast, "longer")->status, ==, COMPARE_DIFFERENT);
    g_assert_cmpint (get (fast, "later")->status, ==, COMPARE_RIGHT_NEWER);
    g_assert_cmpint (get (fast, "folder")->status, ==, COMPARE_TYPE);
    g_assert_cmpint (get (fast, "loop")->status, ==, COMPARE_UNCHECKED);
    g_assert_null (g_hash_table_lookup (fast->by_path, ".hidden"));
    g_assert_null (g_hash_table_lookup (fast->by_path, "deep/more/test.tmp"));
    g_assert_null (g_hash_table_lookup (fast->by_path, "node_modules"));
    options.exact = options.hidden = TRUE;
    g_autoptr(NemoComparison) exact = scan ();
    g_assert_cmpint (get (exact, "same")->status, ==, COMPARE_EQUAL);
    g_assert_cmpint (get (exact, "changed")->status, ==, COMPARE_DIFFERENT);
    g_assert_cmpint (get (exact, ".hidden")->status, ==, COMPARE_LEFT_ONLY);
    options.recursive = FALSE;
    options.exact = options.size = options.date = FALSE;
    g_autoptr(NemoComparison) shallow = scan ();
    g_assert_null (g_hash_table_lookup (shallow->by_path, "deep"));
    g_assert_cmpint (get (shallow, "later")->status, ==, COMPARE_LIKELY);
    g_assert_cmpint (get (shallow, "longer")->status, ==, COMPARE_LIKELY);
}

static void
test_sync (void)
{
    options.sync = TRUE;
    options.direction = BOTH_WAYS;
    options.exclude = "*.bak";
    const char *file = "- Ä Ω\n$() [ä] ' \"";
    put (left, file, "unicode", 20);
    put (left, "#name", "hash", 20);
    put (left, ";name", "semi", 20);
    put (left, "nested/deeper/new", "new", 19);
    put (left, "nested/deeper/skip", "skip", 10);
    put (left, "nested/no.bak", "skip", 10);
    put (left, ".hidden", "skip", 10);
    put (right, "reverse", "yes", 20);
    put (left, "changed", "abc", 12);
    put (right, "changed", "def", 12);
    put (left, "both", "abc", 12);
    put (right, "both", "def", 12);
    put (left, "old", "old", 10);
    put (right, "old", "new", 40);
    g_autofree char *dir = g_build_filename (left, "empty", NULL);
    g_mkdir (dir, 0700);
    g_autoptr(NemoComparison) plan = scan ();
    g_assert_cmpint (get (plan, "old")->action, ==, SYNC_TO_LEFT);
    g_assert_cmpint (get (plan, "changed")->action, ==, SYNC_CONFLICT);
    get (plan, "changed")->action = SYNC_TO_RIGHT;
    get (plan, "changed")->selected = TRUE;
    get (plan, "both")->action = SYNC_KEEP_BOTH;
    get (plan, "both")->selected = TRUE;
    get (plan, "nested/deeper/skip")->selected = FALSE;
    execute (plan);
    check (right, file, "unicode");
    check (right, "#name", "hash");
    check (right, ";name", "semi");
    check (right, "nested/deeper/new", "new");
    check (right, "nested/deeper/skip", NULL);
    check (right, "nested/no.bak", NULL);
    check (right, ".hidden", NULL);
    check (left, "reverse", "yes");
    check (left, "old", "new");
    check (right, "changed", "abc");
    check (right, "both.left", "abc");
    check (left, "both.right", "def");
    check (left, "both", "abc");
    check (right, "both", "def");
    g_autofree char *empty = g_build_filename (right, "empty", NULL);
    g_assert_true (g_file_test (empty, G_FILE_TEST_IS_DIR));
}

static void
test_deletion (void)
{
    options.sync = options.remove = TRUE;
    options.exclude = "*.tmp";
    put (right, "remove", "target", 30);
    put (right, "skip", "skip", 30);
    put (right, "skip.tmp", "excluded", 30);
    put (left, "newer", "old", 10);
    put (right, "newer", "new", 30);
    g_autoptr(NemoComparison) plan = scan ();
    g_assert_cmpint (get (plan, "newer")->action, ==, SYNC_CONFLICT);
    get (plan, "skip")->selected = FALSE;
    execute (plan);
    check (right, "remove", NULL);
    check (right, "skip", "skip");
    check (right, "skip.tmp", "excluded");
    check (right, "newer", "new");
    g_autofree char *link = g_build_filename (left, "symlink", NULL);
    symlink (right, link);
    g_autoptr(NemoComparison) incomplete = scan ();
    g_assert_true (incomplete->incomplete);
    g_assert_cmpint (get (incomplete, "skip")->action, ==, SYNC_SKIP);
    get (incomplete, "skip")->action = SYNC_DELETE;
    get (incomplete, "skip")->selected = TRUE;
    g_assert_false (nemo_sync_execute (incomplete, NULL, cancel, NULL));
    check (right, "skip", "skip");
}

static void
test_changed (void)
{
    options.sync = TRUE;
    put (left, "a", "first", 10);
    g_autoptr(NemoComparison) plan = scan ();
    put (left, "a", "later", 10);
    g_autoptr(GError) error = NULL;
    g_assert_false (nemo_sync_execute (plan, NULL, cancel, &error));
    g_assert_error (error, G_IO_ERROR, G_IO_ERROR_BUSY);
    check (right, "a", NULL);
    g_autoptr(NemoComparison) next = scan ();
    g_autofree char *lost = g_build_filename (root, "disconnected", NULL);
    g_rename (right, lost);
    g_mkdir (right, 0700);
    g_assert_false (nemo_sync_execute (next, NULL, cancel, NULL));
    check (right, "a", NULL);
}

static void
test_roots (void)
{
    options.sync = TRUE;
    g_autofree char *nested = g_build_filename (left, "nested", NULL);
    g_autofree char *link = g_build_filename (right, "link", NULL);
    g_mkdir (nested, 0700);
    symlink (left, link);
    const char *paths[] = { left, nested, link };
    for (guint i = 0; i < G_N_ELEMENTS (paths); i++) {
        g_autoptr(GFile) l = g_file_new_for_path (left);
        g_autoptr(GFile) r = g_file_new_for_path (paths[i]);
        g_autoptr(NemoComparison) plan = nemo_comparison_new (l, r, &options);
        g_assert_false (nemo_comparison_scan (plan, cancel, NULL));
    }
}

static void
test_missing (void)
{
    if (!g_test_subprocess ()) {
        g_test_trap_subprocess (NULL, 5 * G_TIME_SPAN_SECOND, 0);
        g_test_trap_assert_passed ();
        return;
    }
    g_setenv ("PATH", root, TRUE);
    put (left, "file", "ok", 10);
    options.exact = TRUE;
    g_autoptr(NemoComparison) compare = scan ();
    g_assert_cmpint (get (compare, "file")->status, ==, COMPARE_LEFT_ONLY);
    options.sync = TRUE;
    g_autoptr(NemoComparison) plan = scan ();
    g_autoptr(GError) error = NULL;
    g_assert_false (nemo_sync_execute (plan, NULL, cancel, &error));
    g_assert_error (error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND);
}

static void
test_permissions (void)
{
    options.sync = TRUE;
    put (left, "forbidden", "contents", 20);
    g_autofree char *file = g_build_filename (left, "forbidden", NULL);
    g_chmod (file, 0000);
    g_autoptr(NemoComparison) unreadable = scan ();
    g_assert_cmpint (get (unreadable, "forbidden")->status, ==, COMPARE_UNCHECKED);
    g_chmod (file, 0600);
    g_chmod (right, 0500);
    g_autoptr(NemoComparison) plan = scan ();
    g_autoptr(GError) error = NULL;
    g_assert_false (nemo_sync_execute (plan, NULL, cancel, &error));
    g_assert_nonnull (error);
    g_chmod (right, 0700);
    check (right, "forbidden", NULL);
}

static gpointer
cancel_transfer (gpointer data)
{
    /* Wait for the receiver to create its temporary file. This distinguishes
     * an interrupted transfer from cancellation during the dry run. */
    for (int i = 0; i < 5000; i++) {
        g_autoptr(GDir) dir = g_dir_open (right, 0, NULL);
        if (g_dir_read_name (dir)) break;
        g_usleep (1000);
    }
    g_cancellable_cancel (cancel);
    return NULL;
}

static void
test_cancel (void)
{
    options.sync = TRUE;
    g_autofree char *big = g_build_filename (left, "big", NULL);
    put (left, "big", "x", 20);
    g_assert_cmpint (truncate (big, 128 * 1024 * 1024), ==, 0);
    g_autoptr(NemoComparison) plan = scan ();
    GThread *thread = g_thread_new ("cancel", cancel_transfer, NULL);
    g_autoptr(GError) error = NULL;
    g_assert_false (nemo_sync_execute (plan, NULL, cancel, &error));
    g_thread_join (thread);
    g_assert_error (error, G_IO_ERROR, G_IO_ERROR_CANCELLED);
    check (right, "big", NULL);
}

static void
test_reverse (void)
{
    options.sync = options.exact = TRUE;
    options.direction = RIGHT_TO_LEFT;
    g_autofree char *text = g_strnfill (200000, 'a');
    put (left, "late", text, 10);
    text[180000] = 'b';
    put (right, "late", text, 30);
    put (left, "local", "local", 12);
    g_autoptr(NemoComparison) plan = scan ();
    g_assert_cmpint (get (plan, "late")->action, ==, SYNC_TO_LEFT);
    execute (plan);
    check (left, "late", text);
    check (right, "local", NULL);
    g_autofree char *file = g_build_filename (left, "late", NULL);
    GStatBuf st;
    g_assert_cmpint (g_stat (file, &st), ==, 0);
    g_assert_cmpint (st.st_mtime, ==, 30);
}

static void
test_many (void)
{
    for (int i = 0; i < 3000; i++) {
        g_autofree char *name = g_strdup_printf ("dir/file-%05d", i);
        put (left, name, "test", i);
    }
    g_autoptr(NemoComparison) plan = scan ();
    g_assert_cmpuint (plan->items->len, ==, 3001);
}

static void
cleanup (const char *path)
{
    if (!g_file_test (path, G_FILE_TEST_IS_SYMLINK) && g_file_test (path, G_FILE_TEST_IS_DIR)) {
        g_autoptr(GDir) dir = g_dir_open (path, 0, NULL);
        const char *name;
        while ((name = g_dir_read_name (dir))) {
            g_autofree char *child = g_build_filename (path, name, NULL);
            cleanup (child);
        }
        g_rmdir (path);
    } else g_unlink (path);
}

static void
run_test (gconstpointer data)
{
    options = (NemoCompareOptions) { .recursive = TRUE, .size = TRUE, .date = TRUE,
                                     .missing = TRUE, .newer = TRUE, .times = TRUE };
    cancel = g_cancellable_new ();
    root = g_dir_make_tmp ("nemo-compare-XXXXXX", NULL);
    g_assert_nonnull (root);
    left = g_build_filename (root, "left", NULL);
    right = g_build_filename (root, "right", NULL);
    g_mkdir (left, 0700);
    g_mkdir (right, 0700);
    void (*test) (void) = (void (*) (void)) data;
    test ();
    cleanup (root);
    g_free (left);
    g_free (right);
    g_free (root);
    g_object_unref (cancel);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_data_func ("/compare/metadata", test_compare, run_test);
    g_test_add_data_func ("/compare/missing", test_missing, run_test);
    g_test_add_data_func ("/compare/roots", test_roots, run_test);
    g_test_add_data_func ("/compare/many", test_many, run_test);
    g_autofree char *rsync = g_find_program_in_path ("rsync");
    if (rsync) {
        g_test_add_data_func ("/compare/sync", test_sync, run_test);
        g_test_add_data_func ("/compare/reverse", test_reverse, run_test);
        g_test_add_data_func ("/compare/deletion", test_deletion, run_test);
        g_test_add_data_func ("/compare/changed", test_changed, run_test);
        if (getuid () != 0) g_test_add_data_func ("/compare/permissions", test_permissions, run_test);
        g_test_add_data_func ("/compare/cancel", test_cancel, run_test);
    }
    return g_test_run ();
}
