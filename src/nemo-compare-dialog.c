/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-compare-dialog.h"
#include "nemo-file-management-properties.h"
#include "nemo-network-ui.h"
#include "nemo-window-private.h"
#include <libnemo-private/nemo-global-preferences.h>
#include <libnemo-private/nemo-job-queue.h>
#include <glib/gi18n.h>

typedef struct {
    GtkWidget *box, *summary, *stop;
    NemoWindowSlot *slots[2];
    NemoComparison *result;
    GCancellable *cancel;
} CompareBar;

static const char * const directions[] = {
    N_("Left → Right"), N_("Right → Left"), N_("Both directions ↔")
};

static const struct { const char *key, *label; } settings[] = {
    { "compare-toolbar", N_("Show comparison tools in split view") },
    { "compare-recursive", N_("Include subfolders") },
    { "compare-date", N_("Compare modification dates") },
    { "compare-size", N_("Compare file sizes") },
    { "compare-exact", N_("Compare file contents exactly") },
    { "compare-hidden", N_("Include hidden files") },
    { "compare-differences", N_("Show differences only") },
    { "compare-highlight", N_("Highlight differences in list view") }
};

static GtkWidget *
add_label (GtkWidget *box, const char *text)
{
    GtkWidget *label = gtk_label_new (text);
    gtk_label_set_xalign (GTK_LABEL (label), 0);
    gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
    gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);
    return label;
}

static GtkWidget *
add_patterns (GtkWidget *box)
{
    add_label (box, _("Exclude patterns (separate with semicolons)"));
    GtkWidget *entry = gtk_entry_new ();
    gtk_entry_set_placeholder_text (GTK_ENTRY (entry), "*.tmp; *.bak; .git/; node_modules/");
    gtk_box_pack_start (GTK_BOX (box), entry, FALSE, FALSE, 0);
    return entry;
}

void
nemo_compare_add_preferences (GtkStack *stack)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width (GTK_CONTAINER (box), 16);
    for (guint i = 0; i < G_N_ELEMENTS (settings); i++) {
        GtkWidget *toggle = gtk_check_button_new_with_label (_(settings[i].label));
        g_settings_bind (nemo_preferences, settings[i].key, toggle, "active", G_SETTINGS_BIND_DEFAULT);
        gtk_box_pack_start (GTK_BOX (box), toggle, FALSE, FALSE, 0);
    }
    g_settings_bind (nemo_preferences, "compare-exclude", add_patterns (box), "text", G_SETTINGS_BIND_DEFAULT);
    add_label (box, _("Changes apply to the next comparison. Symbolic links are never followed."));
    gtk_stack_add_titled (stack, box, "compare", _("Comparison"));
    gtk_container_child_set (GTK_CONTAINER (stack), box, "icon-name", "view-dual-symbolic", NULL);
    gtk_widget_show_all (box);
}

static void
message (GtkWindow *parent, GtkMessageType type, const char *text)
{
    GtkWidget *dialog = gtk_message_dialog_new (parent, GTK_DIALOG_DESTROY_WITH_PARENT, type,
                                                GTK_BUTTONS_CLOSE, "%s", text);
    g_signal_connect (dialog, "response", G_CALLBACK (gtk_widget_destroy), NULL);
    gtk_widget_show (dialog);
}

static gboolean
rsync_available (GtkWindow *parent)
{
    g_autofree char *path = g_find_program_in_path ("rsync");
    if (path) return TRUE;
    const char *reason = _("Nemo uses rsync to copy missing or changed files between folders. "
                           "It is not installed. You can still compare folders.");
    GtkWidget *dialog = gtk_message_dialog_new (parent, GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        GTK_MESSAGE_INFO, GTK_BUTTONS_NONE, "%s", _("Synchronize Folders"));
    gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (dialog), "%s", reason);
    gtk_dialog_add_buttons (GTK_DIALOG (dialog), _("_Cancel"), GTK_RESPONSE_CANCEL,
                            _("Check Again"), 1, _("Install rsync…"), 2, NULL);
    while (!path) {
        int response = gtk_dialog_run (GTK_DIALOG (dialog));
        if (response != 1 && response != 2) break;
        if (response == 2) nemo_offer_component (GTK_WINDOW (dialog), "rsync", reason,
            _("Install rsync using your software manager. On Linux Mint you can also run “sudo apt install rsync”. Then click Check Again."));
        path = g_find_program_in_path ("rsync");
    }
    gtk_widget_destroy (dialog);
    return path != NULL;
}

static GtkWidget *
dialog_box (GtkWidget *dialog, GFile *left, GFile *right)
{
    GtkWidget *box = gtk_dialog_get_content_area (GTK_DIALOG (dialog));
    gtk_container_set_border_width (GTK_CONTAINER (box), 14);
    gtk_box_set_spacing (GTK_BOX (box), 8);
    for (int i = 0; i < 2; i++) {
        g_autofree char *name = g_file_get_parse_name (i ? right : left);
        g_autofree char *text = g_strdup_printf (i ? _("Right · %s") : _("Left · %s"), name);
        GtkWidget *label = add_label (box, text);
        gtk_label_set_line_wrap_mode (GTK_LABEL (label), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_max_width_chars (GTK_LABEL (label), 85);
        gtk_label_set_selectable (GTK_LABEL (label), TRUE);
    }
    return box;
}

static void
direction_changed (GtkComboBox *combo, GtkWidget *remove)
{
    gboolean both = gtk_combo_box_get_active (combo) == BOTH_WAYS;
    if (both) gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (remove), FALSE);
    gtk_widget_set_visible (remove, !both);
}

static gboolean
sync_options (GtkWindow *parent, GFile *left, GFile *right, NemoCompareOptions *options)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons (_("Synchronize Folders"), parent,
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, _("_Cancel"), GTK_RESPONSE_CANCEL,
        _("Preview Changes"), GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *box = dialog_box (dialog, left, right);
    GtkWidget *direction = gtk_combo_box_text_new ();
    for (guint i = 0; i < G_N_ELEMENTS (directions); i++)
        gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (direction), _(directions[i]));
    gtk_combo_box_set_active (GTK_COMBO_BOX (direction), LEFT_TO_RIGHT);
    gtk_box_pack_start (GTK_BOX (box), direction, FALSE, FALSE, 0);
    const char *labels[] = { _("Include subfolders"), _("Copy missing files"), _("Copy newer files"),
        _("Preserve modification times"), _("Compare file contents exactly"), _("Include hidden files"),
        _("Delete extra files at the destination"), _("Show only changes in the preview") };
    gboolean *values[] = { &options->recursive, &options->missing, &options->newer, &options->times,
                          &options->exact, &options->hidden, &options->remove, &options->differences };
    GtkWidget *buttons[G_N_ELEMENTS (labels)];
    for (guint i = 0; i < G_N_ELEMENTS (labels); i++) {
        buttons[i] = gtk_check_button_new_with_label (labels[i]);
        gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (buttons[i]), *values[i]);
        gtk_box_pack_start (GTK_BOX (box), buttons[i], FALSE, FALSE, 0);
    }
    g_signal_connect (direction, "changed", G_CALLBACK (direction_changed), buttons[6]);
    GtkWidget *entry = add_patterns (box);
    gtk_entry_set_text (GTK_ENTRY (entry), options->exclude);
    gtk_widget_show_all (dialog);
    gboolean accepted = gtk_dialog_run (GTK_DIALOG (dialog)) == GTK_RESPONSE_ACCEPT;
    if (accepted) {
        options->direction = gtk_combo_box_get_active (GTK_COMBO_BOX (direction));
        for (guint i = 0; i < G_N_ELEMENTS (labels); i++)
            *values[i] = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (buttons[i]));
        g_free (options->exclude);
        options->exclude = g_strdup (gtk_entry_get_text (GTK_ENTRY (entry)));
    }
    gtk_widget_destroy (dialog);
    return accepted;
}

static char *
comparison_summary (NemoComparison *plan)
{
    guint equal = 0, likely = 0, different = 0, left = 0, right = 0, conflicts = 0, unknown = 0;
    guint64 bytes = 0;
    for (guint i = 0; i < plan->items->len; i++) {
        NemoCompareItem *item = g_ptr_array_index (plan->items, i);
        if (item->action == SYNC_CONFLICT) conflicts++;
        if (item->status >= COMPARE_UNCHECKED) { unknown++; continue; }
        if (g_file_info_get_file_type (item->info[0] ? item->info[0] : item->info[1]) == G_FILE_TYPE_DIRECTORY) continue;
        switch (item->status) {
        case COMPARE_EQUAL: equal++; break;
        case COMPARE_LIKELY: likely++; break;
        case COMPARE_LEFT_ONLY: left++; break;
        case COMPARE_RIGHT_ONLY: right++; break;
        default: different++; break;
        }
        bytes += nemo_compare_volume (item);
    }
    g_autofree char *size = g_format_size (bytes);
    return g_strdup_printf (_("Identical %u · Probably identical %u · Different %u · Left only %u · Right only %u · Conflicts %u · Unchecked %u · Estimated %s"),
        equal, likely, different, left, right, conflicts, unknown, size);
}

enum { COL_ITEM, COL_CHECK, COL_ENABLED, COL_PATH, COL_LEFT, COL_RIGHT, COL_STATUS, COL_ACTION, N_COLUMNS };

typedef struct {
    NemoComparison *plan;
    GtkListStore *store;
    GtkWidget *dialog, *summary, *choices;
    GtkTreeSelection *selection;
    guint deletes;
} Preview;

static const char *
action_label (NemoCompareItem *item)
{
    switch (item->action) {
    case SYNC_TO_RIGHT: return item->info[1] ? _("→ Update right") : _("→ Copy right");
    case SYNC_TO_LEFT: return item->info[0] ? _("← Update left") : _("← Copy left");
    case SYNC_KEEP_BOTH: return _("↔ Keep both");
    case SYNC_DELETE: return item->info[0] ? _("Delete on left") : _("Delete on right");
    case SYNC_CONFLICT: return _("Conflict");
    default: return _("Skip");
    }
}

static void
update_preview (Preview *preview)
{
    guint copies = 0, updates = 0, conflicts = 0;
    guint64 bytes = 0;
    preview->deletes = 0;
    for (guint i = 0; i < preview->plan->items->len; i++) {
        NemoCompareItem *item = g_ptr_array_index (preview->plan->items, i);
        if (item->action == SYNC_CONFLICT) conflicts++;
        if (!item->selected) continue;
        if (item->action == SYNC_DELETE) preview->deletes++;
        else if (item->action == SYNC_KEEP_BOTH) copies += 2;
        else if (item->info[0] && item->info[1]) updates++;
        else copies++;
        bytes += nemo_compare_volume (item);
    }
    g_autofree char *size = g_format_size (bytes);
    g_autofree char *text = g_strdup_printf (_("Copy %u · Update %u · Delete %u · Unresolved conflicts %u · %s"),
                                              copies, updates, preview->deletes, conflicts, size);
    gtk_label_set_text (GTK_LABEL (preview->summary), text);
    gtk_dialog_set_response_sensitive (GTK_DIALOG (preview->dialog), GTK_RESPONSE_ACCEPT,
                                        !conflicts && (copies || updates || preview->deletes));
}

static void
toggle_row (GtkCellRendererToggle *cell, const char *path, Preview *preview)
{
    GtkTreeIter iter;
    GtkTreeModel *model = GTK_TREE_MODEL (preview->store);
    if (!gtk_tree_model_get_iter_from_string (model, &iter, path)) return;
    NemoCompareItem *item;
    gtk_tree_model_get (model, &iter, COL_ITEM, &item, -1);
    if (item->action == SYNC_SKIP || item->action == SYNC_CONFLICT) return;
    item->selected = !item->selected;
    gtk_list_store_set (preview->store, &iter, COL_CHECK, item->selected, -1);
    update_preview (preview);
}

static void
selection_changed (GtkTreeSelection *selection, Preview *preview)
{
    GtkTreeIter iter;
    GtkTreeModel *model;
    NemoCompareItem *item = NULL;
    if (gtk_tree_selection_get_selected (selection, &model, &iter))
        gtk_tree_model_get (model, &iter, COL_ITEM, &item, -1);
    gboolean conflict = item && item->conflict;
    gtk_widget_set_sensitive (preview->choices, conflict);
    GList *buttons = gtk_container_get_children (GTK_CONTAINER (preview->choices));
    for (GList *l = buttons; l; l = l->next)
        gtk_widget_set_sensitive (l->data, conflict && (item->status != COMPARE_TYPE || !l->next));
    g_list_free (buttons);
}

static void
resolve_conflict (GtkWidget *button, Preview *preview)
{
    GtkTreeIter iter;
    GtkTreeModel *model;
    if (!gtk_tree_selection_get_selected (preview->selection, &model, &iter)) return;
    NemoCompareItem *item;
    gtk_tree_model_get (model, &iter, COL_ITEM, &item, -1);
    item->action = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "choice"));
    item->selected = item->action != SYNC_SKIP;
    gtk_list_store_set (preview->store, &iter, COL_CHECK, item->selected, COL_ENABLED, item->selected,
                        COL_ACTION, action_label (item), -1);
    update_preview (preview);
}

static char *
describe_file (GFileInfo *info)
{
    if (!info) return g_strdup ("—");
    g_autoptr(GDateTime) modified = g_file_info_get_modification_date_time (info);
    g_autofree char *date = modified ? g_date_time_format (modified, "%x %T") : g_strdup ("—");
    g_autofree char *size = g_file_info_get_file_type (info) == G_FILE_TYPE_DIRECTORY
                          ? g_strdup (_("Folder")) : g_format_size (g_file_info_get_size (info));
    return g_strdup_printf ("%s\n%s", size, date);
}

static gboolean
confirm_deletions (Preview *preview)
{
    GtkWidget *prompt = gtk_message_dialog_new (GTK_WINDOW (preview->dialog),
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE,
        _("Permanently delete %u selected files?"), preview->deletes);
    gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (prompt), "%s",
        _("These files will not go to the Trash. This cannot be undone."));
    gtk_dialog_add_buttons (GTK_DIALOG (prompt), _("_Cancel"), GTK_RESPONSE_CANCEL,
                            _("Permanently Delete"), GTK_RESPONSE_ACCEPT, NULL);
    gtk_dialog_set_default_response (GTK_DIALOG (prompt), GTK_RESPONSE_CANCEL);
    int response = gtk_dialog_run (GTK_DIALOG (prompt));
    gtk_widget_destroy (prompt);
    return response == GTK_RESPONSE_ACCEPT;
}

static gboolean
show_preview (GtkWindow *parent, NemoComparison *plan)
{
    gboolean sync = plan->options.sync;
    Preview preview = { .plan = plan };
    GtkWidget *dialog = gtk_dialog_new_with_buttons (sync ? _("Synchronize Folders") : _("Comparison"),
        parent, GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        sync ? _("_Cancel") : _("_Close"), GTK_RESPONSE_CANCEL, NULL);
    preview.dialog = dialog;
    gtk_window_set_default_size (GTK_WINDOW (dialog), 920, 570);
    GtkWidget *box = dialog_box (dialog, plan->root[0], plan->root[1]);
    if (sync) {
        gtk_dialog_add_button (GTK_DIALOG (dialog), _("Synchronize Selected"), GTK_RESPONSE_ACCEPT);
        add_label (box, _(directions[plan->options.direction]));
        if (plan->incomplete) add_label (box, _("Some entries could not be checked. Deletion is disabled."));
    }

    GtkWidget *scroll = gtk_scrolled_window_new (NULL, NULL);
    gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scroll), GTK_SHADOW_IN);
    gtk_box_pack_start (GTK_BOX (box), scroll, TRUE, TRUE, 0);
    preview.store = gtk_list_store_new (N_COLUMNS, G_TYPE_POINTER, G_TYPE_BOOLEAN, G_TYPE_BOOLEAN,
        G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    GtkWidget *tree = gtk_tree_view_new_with_model (GTK_TREE_MODEL (preview.store));
    gtk_container_add (GTK_CONTAINER (scroll), tree);
    GtkTreeView *view = GTK_TREE_VIEW (tree);
    if (sync) {
        GtkCellRenderer *toggle = gtk_cell_renderer_toggle_new ();
        g_signal_connect (toggle, "toggled", G_CALLBACK (toggle_row), &preview);
        gtk_tree_view_insert_column_with_attributes (view, -1, "", toggle, "active", COL_CHECK,
                                                     "activatable", COL_ENABLED, "sensitive", COL_ENABLED, NULL);
    }
    const char *titles[] = { _("Relative path"), _("Left"), _("Right"), _("Comparison"), _("Action") };
    for (int col = COL_PATH; col <= (sync ? COL_ACTION : COL_STATUS); col++) {
        GtkCellRenderer *renderer = gtk_cell_renderer_text_new ();
        GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes (titles[col - COL_PATH],
                                                                             renderer, "text", col, NULL);
        gtk_tree_view_column_set_resizable (column, TRUE);
        gtk_tree_view_column_set_expand (column, col == COL_PATH);
        gtk_tree_view_append_column (view, column);
    }
    gtk_tree_view_set_search_column (view, COL_PATH);
    for (guint i = 0; i < plan->items->len; i++) {
        NemoCompareItem *item = g_ptr_array_index (plan->items, i);
        if (plan->options.differences && item->status <= COMPARE_LIKELY) continue;
        g_autofree char *path = g_filename_display_name (item->path);
        g_autofree char *left = describe_file (item->info[0]);
        g_autofree char *right = describe_file (item->info[1]);
        gtk_list_store_insert_with_values (preview.store, NULL, -1,
            COL_ITEM, item, COL_CHECK, item->selected, COL_ENABLED, item->selected,
            COL_PATH, path, COL_LEFT, left, COL_RIGHT, right, COL_STATUS, nemo_compare_status (item->status),
            COL_ACTION, action_label (item), -1);
    }
    gboolean conflicts = FALSE;
    for (guint i = 0; i < plan->items->len; i++) {
        NemoCompareItem *item = g_ptr_array_index (plan->items, i);
        if (item->conflict) { conflicts = TRUE; break; }
    }
    if (sync && conflicts) {
        preview.choices = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_box_pack_start (GTK_BOX (box), preview.choices, FALSE, FALSE, 0);
        const char *labels[] = { _("Use left version →"), _("← Use right version"), _("Keep both"), _("Skip") };
        NemoSyncAction actions[] = { SYNC_TO_RIGHT, SYNC_TO_LEFT, SYNC_KEEP_BOTH, SYNC_SKIP };
        for (guint i = 0; i < G_N_ELEMENTS (labels); i++) {
            GtkWidget *button = gtk_button_new_with_label (labels[i]);
            g_object_set_data (G_OBJECT (button), "choice", GINT_TO_POINTER (actions[i]));
            g_signal_connect (button, "clicked", G_CALLBACK (resolve_conflict), &preview);
            gtk_box_pack_start (GTK_BOX (preview.choices), button, FALSE, FALSE, 0);
        }
        preview.selection = gtk_tree_view_get_selection (view);
        g_signal_connect (preview.selection, "changed", G_CALLBACK (selection_changed), &preview);
        gtk_widget_set_sensitive (preview.choices, FALSE);
        add_label (box, _("Select a conflict to resolve it. Keep both creates .left and .right copies. Type conflicts can only be skipped."));
    }
    if (sync) {
        preview.summary = add_label (box, "");
        update_preview (&preview);
    } else {
        g_autofree char *summary = comparison_summary (plan);
        add_label (box, summary);
    }
    gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_CANCEL);
    gtk_widget_show_all (dialog);
    gboolean accepted = FALSE;
    while (gtk_dialog_run (GTK_DIALOG (dialog)) == GTK_RESPONSE_ACCEPT) {
        if (!preview.deletes || confirm_deletions (&preview)) {
            accepted = TRUE;
            break;
        }
    }
    if (preview.selection) g_signal_handlers_disconnect_by_data (preview.selection, &preview);
    gtk_widget_destroy (dialog);
    g_object_unref (preview.store);
    return accepted;
}

/* Keep transfer lifetime independent of the two tabs once the plan is approved. */
typedef struct {
    NemoComparison *plan;
    NemoProgressInfo *progress;
    GCancellable *cancel;
    GWeakRef window;
    GError *error;
} SyncJob;

static gboolean
sync_finished (gpointer data)
{
    SyncJob *job = data;
    NemoWindow *window = g_weak_ref_get (&job->window);
    nemo_progress_info_finish (job->progress);
    if (window) {
        for (GList *l = nemo_window_get_panes (window); l; l = l->next) {
            NemoWindowSlot *slot = NEMO_WINDOW_PANE (l->data)->active_slot;
            if (slot && slot->location && !slot->pending_location &&
                (g_file_equal (slot->location, job->plan->root[0]) ||
                 g_file_equal (slot->location, job->plan->root[1])))
                nemo_window_slot_queue_reload (slot, FALSE);
        }
        const char *text = job->error ? job->error->message : _("Synchronization completed.");
        if (g_error_matches (job->error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
            text = _("Synchronization was canceled.");
        g_autofree char *summary = g_strdup_printf (_("%s\nConfirmed operations completed: %u"), text, job->plan->completed);
        g_autofree char *notice = job->error ? g_strconcat (summary, "\n",
            _("Changes already made have not been undone. Compare the folders again."), NULL) : g_strdup (summary);
        message (GTK_WINDOW (window), job->error ? GTK_MESSAGE_WARNING : GTK_MESSAGE_INFO, notice);
    }
    g_clear_object (&window);
    g_weak_ref_clear (&job->window);
    g_clear_error (&job->error);
    g_object_unref (job->progress);
    g_object_unref (job->cancel);
    nemo_comparison_free (job->plan);
    g_free (job);
    g_application_release (g_application_get_default ());
    return G_SOURCE_REMOVE;
}

static gboolean
sync_worker (GIOSchedulerJob *scheduler, GCancellable *cancel, gpointer data)
{
    SyncJob *job = data;
    nemo_progress_info_start (job->progress);
    nemo_sync_execute (job->plan, job->progress, job->cancel, &job->error);
    g_idle_add (sync_finished, job);
    return FALSE;
}

static void
start_sync (NemoWindow *window, NemoComparison *plan)
{
    SyncJob *job = g_new0 (SyncJob, 1);
    job->plan = plan;
    g_weak_ref_init (&job->window, window);
    job->progress = nemo_progress_info_new ();
    job->cancel = nemo_progress_info_get_cancellable (job->progress);
    nemo_progress_info_take_initial_details (job->progress, g_strdup (_("Synchronize Folders")));
    g_application_hold (g_application_get_default ());
    NemoJobQueue *queue = nemo_job_queue_get ();
    nemo_job_queue_add_new_job (queue, sync_worker, job, job->cancel, job->progress, FALSE);
    g_object_set_data_full (G_OBJECT (job->progress), "sync-queue", queue, g_object_unref);
}

static void
end_comparison (CompareBar *bar, gboolean reload, NemoWindowSlot *leaving)
{
    if (bar->cancel) g_cancellable_cancel (bar->cancel);
    g_clear_object (&bar->cancel);
    for (int i = 0; i < 2; i++) {
        NemoWindowSlot *slot = g_steal_pointer (&bar->slots[i]);
        if (!slot) continue;
        g_signal_handlers_disconnect_by_data (slot, bar);
        slot->comparison = NULL;
        if (reload && bar->result && slot != leaving && slot->pane && slot->location &&
            !slot->pending_location && slot->content_view)
            nemo_view_load_location (slot->content_view, slot->location);
        g_object_unref (slot);
    }
    g_clear_pointer (&bar->result, nemo_comparison_free);
    gtk_label_set_text (GTK_LABEL (gtk_bin_get_child (GTK_BIN (bar->summary))), "");
    gtk_widget_hide (bar->summary);
    gtk_widget_set_sensitive (bar->stop, FALSE);
}

static void
location_changed (NemoWindowSlot *slot, const char *from, const char *to, CompareBar *bar)
{
    if (g_strcmp0 (from, to)) end_comparison (bar, TRUE, slot);
}

static void
scan_worker (GTask *task, gpointer source, gpointer data, GCancellable *cancel)
{
    GError *error = NULL;
    if (!nemo_comparison_scan (data, cancel, &error)) {
        nemo_comparison_free (data);
        g_task_return_error (task, error);
        return;
    }
    g_task_return_pointer (task, data, (GDestroyNotify) nemo_comparison_free);
}

static void
scan_ready (GObject *source, GAsyncResult *result, gpointer data)
{
    NemoWindow *window = NEMO_WINDOW (source);
    CompareBar *bar = g_object_get_data (source, "comparison");
    GTask *task = G_TASK (result);
    g_autoptr(GError) error = NULL;
    g_autoptr(NemoComparison) plan = g_task_propagate_pointer (task, &error);
    if (!bar || bar->cancel != g_task_get_cancellable (task)) return;
    g_clear_object (&bar->cancel);
    if (!plan || plan->options.sync) {
        end_comparison (bar, TRUE, NULL);
        if (error) message (GTK_WINDOW (window), GTK_MESSAGE_WARNING, error->message);
        else if (show_preview (GTK_WINDOW (window), plan))
            start_sync (window, g_steal_pointer (&plan));
        return;
    }
    bar->result = g_steal_pointer (&plan);
    g_autofree char *summary = comparison_summary (bar->result);
    gtk_label_set_text (GTK_LABEL (gtk_bin_get_child (GTK_BIN (bar->summary))), summary);
    gtk_widget_set_tooltip_text (bar->summary, summary);
    gtk_widget_set_sensitive (bar->summary, TRUE);
    for (int i = 0; i < 2; i++) {
        bar->slots[i]->comparison = bar->result;
        NemoWindowSlot *slot = bar->slots[i];
        if (slot->content_view && !slot->pending_location)
            nemo_view_load_location (slot->content_view, slot->location);
    }
    if (!gtk_widget_get_visible (bar->box)) show_preview (GTK_WINDOW (window), bar->result);
}

static void
show_details (GtkWidget *button, NemoWindow *window)
{
    CompareBar *bar = g_object_get_data (G_OBJECT (window), "comparison");
    if (bar && bar->result) show_preview (GTK_WINDOW (window), bar->result);
}

void
nemo_compare_action (GtkAction *action, NemoWindow *window)
{
    const char *name = gtk_action_get_name (action);
    CompareBar *bar = g_object_get_data (G_OBJECT (window), "comparison");
    if (!bar) return;
    if (g_str_equal (name, "CompareSettings")) {
        nemo_file_management_properties_dialog_show (GTK_WINDOW (window), "compare");
        return;
    }
    if (g_str_equal (name, "EndComparison")) {
        end_comparison (bar, TRUE, NULL);
        return;
    }
    NemoWindowSlot *left = nemo_window_get_active_slot (window);
    NemoWindowSlot *right = nemo_window_get_extra_slot (window);
    if (!left || !right || !left->location || !right->location) {
        message (GTK_WINDOW (window), GTK_MESSAGE_INFO,
                 _("Press F3 to open a second pane and compare two folders."));
        return;
    }
    if (left->pane != nemo_window_get_panes (window)->data) {
        NemoWindowSlot *tmp = left;
        left = right;
        right = tmp;
    }
    g_autoptr(GFile) left_root = g_object_ref (left->location);
    g_autoptr(GFile) right_root = g_object_ref (right->location);
    gboolean sync = g_str_equal (name, "SyncFolders");
    NemoCompareOptions options = {
        .recursive = g_settings_get_boolean (nemo_preferences, "compare-recursive"),
        .date = sync || g_settings_get_boolean (nemo_preferences, "compare-date"),
        .size = sync || g_settings_get_boolean (nemo_preferences, "compare-size"),
        .exact = g_settings_get_boolean (nemo_preferences, "compare-exact"),
        .hidden = g_settings_get_boolean (nemo_preferences, "compare-hidden"),
        .differences = g_settings_get_boolean (nemo_preferences, "compare-differences"),
        .exclude = g_settings_get_string (nemo_preferences, "compare-exclude"),
        .sync = sync, .missing = TRUE, .newer = TRUE, .times = TRUE,
        .direction = sync ? LEFT_TO_RIGHT : BOTH_WAYS
    };
    if (sync && (!rsync_available (GTK_WINDOW (window)) ||
        !sync_options (GTK_WINDOW (window), left_root, right_root, &options))) {
        g_free (options.exclude);
        return;
    }
    GList *panes = nemo_window_get_panes (window);
    if (!panes || !panes->next || NEMO_WINDOW_PANE (panes->data)->active_slot != left ||
        NEMO_WINDOW_PANE (panes->next->data)->active_slot != right ||
        !left->location || !right->location || !g_file_equal (left->location, left_root) ||
        !g_file_equal (right->location, right_root) || left->pending_location || right->pending_location) {
        g_free (options.exclude);
        message (GTK_WINDOW (window), GTK_MESSAGE_INFO,
                 _("The folders changed. Review a new preview before synchronizing."));
        return;
    }
    end_comparison (bar, TRUE, NULL);
    bar->slots[0] = g_object_ref (left);
    bar->slots[1] = g_object_ref (right);
    for (int i = 0; i < 2; i++)
        g_signal_connect (bar->slots[i], "location-changed", G_CALLBACK (location_changed), bar);
    bar->cancel = g_cancellable_new ();
    gtk_label_set_text (GTK_LABEL (gtk_bin_get_child (GTK_BIN (bar->summary))), _("Comparing folders…"));
    gtk_widget_set_sensitive (bar->summary, FALSE);
    gtk_widget_set_sensitive (bar->stop, TRUE);
    gtk_widget_show (bar->summary);
    NemoComparison *plan = nemo_comparison_new (left_root, right_root, &options);
    g_free (options.exclude);
    g_autoptr(GTask) task = g_task_new (window, bar->cancel, scan_ready, NULL);
    g_task_set_task_data (task, plan, NULL);
    g_task_run_in_thread (task, scan_worker);
}

void
nemo_compare_update (NemoWindow *window)
{
    CompareBar *bar = g_object_get_data (G_OBJECT (window), "comparison");
    if (!bar || gtk_widget_in_destruction (GTK_WIDGET (window))) return;
    GList *panes = nemo_window_get_panes (window);
    gboolean split = panes && panes->next;
    if (bar->slots[0] && (!split || NEMO_WINDOW_PANE (panes->data)->active_slot != bar->slots[0] ||
        NEMO_WINDOW_PANE (panes->next->data)->active_slot != bar->slots[1]))
        end_comparison (bar, TRUE, NULL);
    gtk_widget_set_visible (bar->box, split && g_settings_get_boolean (nemo_preferences, "compare-toolbar"));
}

static void
destroy_toolbar (GtkWidget *widget, NemoWindow *window)
{
    CompareBar *bar = g_object_steal_data (G_OBJECT (window), "comparison");
    end_comparison (bar, FALSE, NULL);
    g_free (bar);
}

static GtkWidget *
tool_button (NemoWindow *window, const char *name, gboolean label)
{
    GtkAction *action = gtk_action_group_get_action (nemo_window_get_main_action_group (window), name);
    GtkWidget *button = gtk_button_new_from_icon_name (gtk_action_get_stock_id (action), GTK_ICON_SIZE_MENU);
    if (label) {
        gtk_button_set_label (GTK_BUTTON (button), gtk_action_get_label (action));
        gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);
    }
    gtk_widget_set_tooltip_text (button, gtk_action_get_label (action));
    gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
    g_signal_connect_swapped (button, "clicked", G_CALLBACK (gtk_action_activate), action);
    return button;
}

GtkWidget *
nemo_compare_toolbar_new (NemoWindow *window)
{
    CompareBar *bar = g_new0 (CompareBar, 1);
    g_object_set_data (G_OBJECT (window), "comparison", bar);
    bar->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_container_set_border_width (GTK_CONTAINER (bar->box), 3);
    gtk_box_pack_start (GTK_BOX (bar->box), tool_button (window, "CompareFolders", TRUE), FALSE, FALSE, 0);
    gtk_box_pack_start (GTK_BOX (bar->box), tool_button (window, "SyncFolders", TRUE), FALSE, FALSE, 0);
    bar->summary = gtk_button_new_with_label ("");
    gtk_button_set_relief (GTK_BUTTON (bar->summary), GTK_RELIEF_NONE);
    gtk_label_set_max_width_chars (GTK_LABEL (gtk_bin_get_child (GTK_BIN (bar->summary))), 45);
    gtk_label_set_ellipsize (GTK_LABEL (gtk_bin_get_child (GTK_BIN (bar->summary))), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start (GTK_BOX (bar->box), bar->summary, TRUE, TRUE, 0);
    g_signal_connect (bar->summary, "clicked", G_CALLBACK (show_details), window);
    bar->stop = tool_button (window, "EndComparison", FALSE);
    gtk_box_pack_end (GTK_BOX (bar->box), bar->stop, FALSE, FALSE, 0);
    gtk_box_pack_end (GTK_BOX (bar->box), tool_button (window, "CompareSettings", FALSE), FALSE, FALSE, 0);
    g_signal_connect_object (nemo_preferences, "changed::compare-toolbar",
                             G_CALLBACK (nemo_compare_update), window, G_CONNECT_SWAPPED);
    g_signal_connect (bar->box, "destroy", G_CALLBACK (destroy_toolbar), window);
    gtk_widget_show_all (bar->box);
    gtk_widget_set_no_show_all (bar->box, TRUE);
    gtk_widget_hide (bar->box);
    gtk_widget_hide (bar->summary);
    gtk_widget_set_sensitive (bar->stop, FALSE);
    return bar->box;
}
