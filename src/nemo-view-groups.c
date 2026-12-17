/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include <libnemo-private/nemo-network.h>
#include "nemo-view-groups.h"
#include <glib/gi18n.h>
#include <libnemo-private/nemo-global-preferences.h>
#include <libnemo-private/nemo-metadata.h>
#include <libnemo-private/nemo-file-private.h>
#include "nemo-desktop-window.h"

static const GtkRadioActionEntry modes[] = {
    { "GroupNone", NULL, N_("None"), NULL, NULL, NEMO_GROUP_NONE },
    { "GroupModified", NULL, N_("Modification date"), NULL, NULL, NEMO_GROUP_MODIFIED },
    { "GroupCreated", NULL, N_("Creation date"), NULL, NULL, NEMO_GROUP_CREATED },
    { "GroupType", NULL, N_("File type"), NULL, NULL, NEMO_GROUP_TYPE },
    { "GroupSize", NULL, N_("File size"), NULL, NULL, NEMO_GROUP_SIZE },
    { "GroupInitial", NULL, N_("First letter"), NULL, NULL, NEMO_GROUP_INITIAL },
    { "GroupExtension", NULL, N_("File extension"), NULL, NULL, NEMO_GROUP_EXTENSION }
};

static void regroup (NemoView *view, NemoViewGroups *next);

static void
group_free (gpointer data)
{
    NemoFileGroup *group = data;
    nemo_group_key_clear (&group->key);
    g_free (group->sort_key);
    g_free (group);
}

static void
groups_free (NemoViewGroups *groups)
{
    if (!groups) return;
    g_clear_handle_id (&groups->day_timer, g_source_remove);
    g_hash_table_destroy (groups->files);
    g_hash_table_destroy (groups->collapsed);
    g_hash_table_destroy (groups->dirty);
    g_hash_table_destroy (groups->by_key);
    g_sequence_free (groups->ordered);
    g_free (groups);
}

void
nemo_view_groups_clear (NemoView *view)
{
    g_clear_pointer (&view->groups, groups_free);
}

int
nemo_view_groups_compare (gconstpointer a, gconstpointer b, gpointer data)
{
    const NemoFileGroup *left = a, *right = b;
    NemoViewGroups *groups = data;

    if (left == right || !left || !right) return 0;
    int result = left->key.rank - right->key.rank;
    if (result == 0) result = strcmp (left->sort_key, right->sort_key);
    if (result == 0) result = strcmp (left->key.key, right->key.key);
    return groups->reversed ? -result : result;
}

static NemoGroupKey
file_key (NemoViewGroups *groups, NemoFile *file)
{
    gboolean folder = nemo_file_is_directory (file);
    switch (groups->mode) {
    case NEMO_GROUP_MODIFIED:
    case NEMO_GROUP_CREATED: {
        time_t stamp;
        NemoDateType type = groups->mode == NEMO_GROUP_CREATED ? NEMO_DATE_TYPE_CREATED : NEMO_DATE_TYPE_MODIFIED;
        g_autoptr(GDateTime) date = NULL;
        if (nemo_file_get_date (file, type, &stamp) && stamp != 0) {
            date = g_date_time_new_from_unix_local (stamp);
        }
        return nemo_group_date (&groups->calendar, date);
    }
    case NEMO_GROUP_TYPE: {
        if (nemo_directory_is_applications (file->details->directory) && file->details->description) {
            return (NemoGroupKey) { 0, nemo_file_get_description (file), nemo_file_get_type_as_string (file) };
        }
        if (nemo_directory_is_network (file->details->directory)) {
            NemoNetworkDevice *device = g_hash_table_lookup (nemo_network_devices (), file->details->name);
            if (device) {
                const char *label = nemo_network_kind (device);
                return (NemoGroupKey) { 0, g_strdelimit (g_strdup (label), " ", '-'), g_strdup (_(label)) };
            }
        }
        g_autofree char *mime = nemo_file_get_mime_type (file);
        return nemo_group_type (folder, mime);
    }
    case NEMO_GROUP_SIZE:
        return nemo_group_size (folder, folder ? -1 : file->details->size);
    default: {
        g_autofree char *name = nemo_file_get_display_name (file);
        return nemo_group_name (groups->mode, name, folder);
    }
    }
}

static NemoFileGroup *
group_for_file (NemoViewGroups *groups, NemoFile *file)
{
    NemoGroupKey key = file_key (groups, file);
    NemoFileGroup *group = g_hash_table_lookup (groups->by_key, key.key);
    if (group) {
        nemo_group_key_clear (&key);
        return group;
    }
    group = g_new0 (NemoFileGroup, 1);
    group->key = key;
    group->sort_key = g_utf8_collate_key_for_filename (key.label, -1);
    group->collapsed = g_hash_table_contains (groups->collapsed, key.key);
    g_hash_table_insert (groups->by_key, key.key, group);
    group->position = g_sequence_insert_sorted (groups->ordered, group, nemo_view_groups_compare, groups);
    return group;
}

/* Only the real files in expanded groups enter the native selection models. */
NemoGroupEvent
nemo_view_groups_track (NemoView *view, NemoFile *file, NemoGroupEvent event)
{
    NemoViewGroups *groups = view->groups;
    NemoFileGroup *old = g_hash_table_lookup (groups->files, file);
    NemoFileGroup *next = event == NEMO_GROUP_REMOVE ? NULL : group_for_file (groups, file);
    gboolean was_visible = old && !old->collapsed;
    gboolean visible = next && !next->collapsed;

    if (old != next) {
        if (old) {
            old->count--;
            g_hash_table_add (groups->dirty, old);
        }
        if (next) {
            next->count++;
            g_hash_table_add (groups->dirty, next);
            g_hash_table_replace (groups->files, nemo_file_ref (file), next);
        } else {
            g_hash_table_remove (groups->files, file);
        }
    }
    if (visible) return was_visible ? NEMO_GROUP_CHANGE : NEMO_GROUP_ADD;
    return was_visible ? NEMO_GROUP_REMOVE : NEMO_GROUP_SKIP;
}

static void
update_groups (NemoView *view, gboolean resort)
{
    NemoViewGroups *groups = view->groups;
    GHashTableIter iter;
    gpointer key;

    /* The list model must release its header row before the group goes away. */
    NEMO_VIEW_GET_CLASS (view)->groups_changed (view, resort);
    g_hash_table_iter_init (&iter, groups->dirty);
    while (g_hash_table_iter_next (&iter, &key, NULL)) {
        NemoFileGroup *group = key;
        g_hash_table_iter_remove (&iter);
        if (group->count == 0) {
            if (groups->focus == group) groups->focus = NULL;
            g_hash_table_remove (groups->by_key, group->key.key);
            g_sequence_remove (group->position);
        }
    }
}

void
nemo_view_groups_flush (NemoView *view)
{
    if (view->groups && g_hash_table_size (view->groups->dirty)) {
        update_groups (view, FALSE);
    }
}

static gboolean
check_day (gpointer data)
{
    NemoView *view = data;
    NemoViewGroups *groups = view->groups;
    g_autoptr(GDateTime) now = g_date_time_new_now_local ();
    int today = groups->calendar.today;
    nemo_group_calendar_init (&groups->calendar, now, nemo_group_week_start ());
    if (today != groups->calendar.today) {
        g_autoptr(GList) files = g_hash_table_get_keys (groups->files);
        NemoViewClass *klass = NEMO_VIEW_GET_CLASS (view);
        groups->hiding = TRUE;
        for (GList *l = files; l; l = l->next) {
            NemoGroupEvent event = nemo_view_groups_track (view, l->data, NEMO_GROUP_CHANGE);
            if (event == NEMO_GROUP_ADD) klass->add_file (view, l->data, nemo_view_get_model (view));
            if (event == NEMO_GROUP_REMOVE) klass->remove_file (view, l->data, nemo_view_get_model (view));
        }
        groups->hiding = FALSE;
        update_groups (view, TRUE);
    }
    return G_SOURCE_CONTINUE;
}

static NemoViewGroups *
groups_new (NemoView *view, NemoGroupMode mode, gboolean reversed)
{
    if (mode == NEMO_GROUP_NONE) return NULL;
    NemoViewGroups *groups = g_new0 (NemoViewGroups, 1);
    groups->mode = mode;
    groups->reversed = reversed;
    groups->show_count = g_settings_get_boolean (nemo_preferences, NEMO_PREFERENCES_GROUP_SHOW_COUNT);
    groups->by_key = g_hash_table_new (g_str_hash, g_str_equal);
    groups->ordered = g_sequence_new (group_free);
    groups->dirty = g_hash_table_new (g_direct_hash, g_direct_equal);
    groups->collapsed = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
    groups->files = g_hash_table_new_full (g_direct_hash, g_direct_equal, (GDestroyNotify) nemo_file_unref, NULL);
    if (mode == NEMO_GROUP_MODIFIED || mode == NEMO_GROUP_CREATED) {
        g_autoptr(GDateTime) now = g_date_time_new_now_local ();
        nemo_group_calendar_init (&groups->calendar, now, nemo_group_week_start ());
        groups->day_timer = g_timeout_add_seconds (30, check_day, view);
    }
    return groups;
}

/* Virtual folders and the local GIO backend cannot store GVfs metadata. */
static char *
fallback_key (NemoView *view)
{
    NemoFile *file = nemo_view_get_directory_as_file (view);
    if (G_OBJECT_TYPE (g_vfs_get_default ()) != G_OBJECT_TYPE (g_vfs_get_local ()) && nemo_file_is_local (file) &&
        !nemo_directory_is_nemo_recent (nemo_view_get_model (view))) {
        return NULL;
    }
    g_autofree char *uri = nemo_file_get_uri (file);
    return g_compute_checksum_for_string (G_CHECKSUM_SHA256, uri, -1);
}

static void
save_groups (NemoView *view)
{
    if (!g_settings_get_boolean (nemo_preferences, NEMO_PREFERENCES_GROUP_REMEMBER)) return;
    NemoViewGroups *groups = view->groups;
    GVariantBuilder keys;
    g_variant_builder_init (&keys, G_VARIANT_TYPE_STRING_ARRAY);
    if (groups && g_settings_get_boolean (nemo_preferences, NEMO_PREFERENCES_GROUP_REMEMBER_STATE)) {
        GHashTableIter iter;
        gpointer key;
        g_hash_table_iter_init (&iter, groups->collapsed);
        while (g_hash_table_iter_next (&iter, &key, NULL)) {
            g_variant_builder_add (&keys, "s", (char *) key);
        }
    }
    g_autoptr(GVariant) state = g_variant_ref_sink (g_variant_new ("(sbas)",
        nemo_group_mode_name (groups ? groups->mode : NEMO_GROUP_NONE), groups && groups->reversed, &keys));
    g_autofree char *key = fallback_key (view);
    if (key) {
        g_autoptr(GVariant) data = g_settings_get_value (nemo_preferences, NEMO_PREFERENCES_GROUP_LOCATIONS);
        GVariantDict dict;
        g_variant_dict_init (&dict, data);
        g_variant_dict_insert_value (&dict, key, state);
        g_settings_set_value (nemo_preferences, NEMO_PREFERENCES_GROUP_LOCATIONS, g_variant_dict_end (&dict));
    } else {
        g_autofree char *text = g_variant_print (state, FALSE);
        nemo_file_set_metadata (nemo_view_get_directory_as_file (view), NEMO_METADATA_KEY_GROUPING, NULL, text);
    }
}

static GVariant *
load_state (NemoView *view)
{
    if (!g_settings_get_boolean (nemo_preferences, NEMO_PREFERENCES_GROUP_REMEMBER)) return NULL;
    g_autofree char *key = fallback_key (view);
    if (key) {
        g_autoptr(GVariant) data = g_settings_get_value (nemo_preferences, NEMO_PREFERENCES_GROUP_LOCATIONS);
        return g_variant_lookup_value (data, key, G_VARIANT_TYPE ("(sbas)"));
    }
    g_autofree char *text = nemo_file_get_metadata (nemo_view_get_directory_as_file (view),
                                                    NEMO_METADATA_KEY_GROUPING, NULL);
    return text ? g_variant_parse (G_VARIANT_TYPE ("(sbas)"), text, NULL, NULL, NULL) : NULL;
}

static void
sync_menu (NemoView *view)
{
    GtkActionGroup *actions = view->group_actions;
    if (!actions) return;
    NemoViewGroups *groups = view->groups;
    view->syncing_groups = TRUE;
    gtk_action_set_label (gtk_action_group_get_action (actions, "GroupType"),
                          nemo_directory_is_applications (nemo_view_get_model (view))
                          ? _("Program category") : _("File type"));
    gtk_radio_action_set_current_value (GTK_RADIO_ACTION (gtk_action_group_get_action (actions, "GroupNone")),
                                        groups ? groups->mode : NEMO_GROUP_NONE);
    GtkAction *reverse = gtk_action_group_get_action (actions, "GroupReverse");
    gtk_toggle_action_set_active (GTK_TOGGLE_ACTION (reverse), groups && groups->reversed);
    gtk_action_set_sensitive (reverse, groups != NULL);
    gtk_action_set_sensitive (gtk_action_group_get_action (actions, "GroupExpand"), groups != NULL);
    gtk_action_set_sensitive (gtk_action_group_get_action (actions, "GroupCollapse"), groups != NULL);
    view->syncing_groups = FALSE;
}

void
nemo_view_groups_load (NemoView *view)
{
    if (!NEMO_VIEW_GET_CLASS (view)->groups_changed || NEMO_IS_DESKTOP_WINDOW (nemo_view_get_nemo_window (view))) return;
    /* A view switch keeps the live state even when remembering it is disabled. */
    NemoView *previous = nemo_view_get_nemo_window_slot (view)->content_view;
    if (previous && previous != view && nemo_view_get_model (previous) == nemo_view_get_model (view)) {
        NemoViewGroups *old = previous->groups;
        if (old) {
            view->groups = groups_new (view, old->mode, old->reversed);
            GHashTableIter iter;
            gpointer key;
            g_hash_table_iter_init (&iter, old->collapsed);
            while (g_hash_table_iter_next (&iter, &key, NULL)) {
                g_hash_table_add (view->groups->collapsed, g_strdup (key));
            }
        }
        sync_menu (view);
        return;
    }

    g_autofree char *default_mode = g_settings_get_string (nemo_preferences, NEMO_PREFERENCES_GROUP_DEFAULT);
    g_autoptr(GVariant) state = load_state (view);
    const char *mode = nemo_directory_is_applications (nemo_view_get_model (view)) ? "type" : default_mode;
    gboolean reversed = FALSE;
    g_auto(GStrv) collapsed = NULL;
    if (state) g_variant_get (state, "(&sb^as)", &mode, &reversed, &collapsed);
    if (nemo_directory_is_network (nemo_view_get_model (view)))
        mode = g_settings_get_boolean (nemo_preferences, "network-group-devices") ? "type" : "none";
    view->groups = groups_new (view, nemo_group_mode_parse (mode), reversed);
    if (view->groups && collapsed && g_settings_get_boolean (nemo_preferences, NEMO_PREFERENCES_GROUP_REMEMBER_STATE)) {
        for (int i = 0; collapsed[i]; i++) {
            g_hash_table_add (view->groups->collapsed, g_strdup (collapsed[i]));
        }
    }
    sync_menu (view);
}

static void
regroup (NemoView *view, NemoViewGroups *next)
{
    NemoViewGroups *old = view->groups;
    NemoViewClass *klass = NEMO_VIEW_GET_CLASS (view);
    GtkAdjustment *scroll = gtk_scrolled_window_get_vadjustment (GTK_SCROLLED_WINDOW (view));
    g_autofree char *anchor = gtk_adjustment_get_value (scroll) > gtk_adjustment_get_lower (scroll)
                            ? nemo_view_get_first_visible_file (view) : NULL;
    g_autoptr(GList) files = old ? g_hash_table_get_keys (old->files) : klass->group_files (view);
    view->groups = next;
    if (next) {
        for (GList *l = files; l; l = l->next) {
            nemo_view_groups_track (view, l->data, NEMO_GROUP_ADD);
        }
    }
    klass->groups_changed (view, TRUE);
    if (old) {
        for (GList *l = files; l; l = l->next) {
            NemoFileGroup *group = g_hash_table_lookup (old->files, l->data);
            if (group->collapsed) klass->add_file (view, l->data, nemo_view_get_model (view));
        }
    }
    if (next) g_hash_table_remove_all (next->dirty);
    groups_free (old);
    if (anchor) {
        nemo_view_scroll_to_file (view, anchor);
    } else {
        gtk_adjustment_set_value (scroll, gtk_adjustment_get_lower (scroll));
    }
    sync_menu (view);
    save_groups (view);
}

static void
mode_changed (GtkRadioAction *action, GtkRadioAction *current, NemoView *view)
{
    if (view->syncing_groups || !nemo_view_get_model (view)) return;
    NemoGroupMode mode = gtk_radio_action_get_current_value (current);
    if (mode == (view->groups ? view->groups->mode : NEMO_GROUP_NONE)) return;
    regroup (view, groups_new (view, mode, view->groups && view->groups->reversed));
    if (nemo_directory_is_network (nemo_view_get_model (view)))
        g_settings_set_boolean (nemo_preferences, "network-group-devices", mode == NEMO_GROUP_TYPE);
}

static void
reverse_groups (GtkToggleAction *action, NemoView *view)
{
    NemoViewGroups *groups = view->groups;
    if (!groups || view->syncing_groups) return;
    groups->reversed = gtk_toggle_action_get_active (action);
    g_sequence_sort (groups->ordered, nemo_view_groups_compare, groups);
    NEMO_VIEW_GET_CLASS (view)->groups_changed (view, TRUE);
    save_groups (view);
}

static void
set_collapsed (NemoView *view, NemoFileGroup *target, gboolean collapsed)
{
    NemoViewGroups *groups = view->groups;
    NemoViewClass *klass = NEMO_VIEW_GET_CLASS (view);
    if (!groups) return;
    GHashTableIter iter;
    gpointer file, value;
    groups->hiding = collapsed;
    g_hash_table_iter_init (&iter, groups->files);
    while (g_hash_table_iter_next (&iter, &file, &value)) {
        NemoFileGroup *group = value;
        if ((target && group != target) || group->collapsed == collapsed) continue;
        if (collapsed) klass->remove_file (view, file, nemo_view_get_model (view));
        else klass->add_file (view, file, nemo_view_get_model (view));
    }
    groups->hiding = FALSE;
    if (!target && !collapsed) g_hash_table_remove_all (groups->collapsed);
    g_hash_table_iter_init (&iter, groups->by_key);
    while (g_hash_table_iter_next (&iter, NULL, &value)) {
        NemoFileGroup *group = value;
        if ((target && target != group) || group->collapsed == collapsed) continue;
        group->collapsed = collapsed;
        if (collapsed) g_hash_table_add (groups->collapsed, g_strdup (group->key.key));
        else g_hash_table_remove (groups->collapsed, group->key.key);
        g_hash_table_add (groups->dirty, group);
    }
    nemo_view_groups_flush (view);
    nemo_view_notify_selection_changed (view);
    save_groups (view);
}

void
nemo_view_groups_toggle (NemoView *view, NemoFileGroup *group)
{
    view->groups->focus = group;
    set_collapsed (view, group, !group->collapsed);
}

static void
toggle_all (GtkAction *action, NemoView *view)
{
    set_collapsed (view, NULL, g_str_equal (gtk_action_get_name (action), "GroupCollapse"));
}

static void
counts_changed (GSettings *settings, const char *key, NemoView *view)
{
    if (view->groups) {
        view->groups->show_count = g_settings_get_boolean (settings, key);
        gtk_widget_queue_draw (GTK_WIDGET (view));
    }
}

static void
network_grouping_changed (NemoView *view)
{
    if (!nemo_directory_is_network (nemo_view_get_model (view))) return;
    gboolean enabled = g_settings_get_boolean (nemo_preferences, "network-group-devices");
    if (enabled != (view->groups && view->groups->mode == NEMO_GROUP_TYPE))
        regroup (view, groups_new (view, enabled ? NEMO_GROUP_TYPE : NEMO_GROUP_NONE, FALSE));
}

void
nemo_view_groups_add_menu (NemoView *view, GtkActionGroup *actions)
{
    static const GtkActionEntry items[] = {
        { "GroupBy", NULL, N_("Group by"), NULL, NULL, NULL },
        { "GroupExpand", NULL, N_("Expand all groups"), NULL, NULL, G_CALLBACK (toggle_all) },
        { "GroupCollapse", NULL, N_("Collapse all groups"), NULL, NULL, G_CALLBACK (toggle_all) }
    };
    static const GtkToggleActionEntry reverse[] = {
        { "GroupReverse", NULL, N_("Reverse group order"), NULL, NULL, G_CALLBACK (reverse_groups), FALSE }
    };
    view->group_actions = actions;
    gtk_action_group_add_actions (actions, items, G_N_ELEMENTS (items), view);
    gtk_action_group_add_toggle_actions (actions, reverse, 1, view);
    gtk_action_group_add_radio_actions (actions, modes, G_N_ELEMENTS (modes), 0, G_CALLBACK (mode_changed), view);
    gtk_action_set_visible (gtk_action_group_get_action (actions, "GroupBy"),
                            NEMO_VIEW_GET_CLASS (view)->groups_changed &&
                            !NEMO_IS_DESKTOP_WINDOW (nemo_view_get_nemo_window (view)));
    sync_menu (view);
    g_signal_handlers_disconnect_by_func (nemo_preferences, counts_changed, view);
    g_signal_handlers_disconnect_by_func (nemo_preferences, network_grouping_changed, view);
    g_signal_connect_object (nemo_preferences, "changed::network-group-devices",
                             G_CALLBACK (network_grouping_changed), view, G_CONNECT_SWAPPED);
    g_signal_connect_object (nemo_preferences, "changed::" NEMO_PREFERENCES_GROUP_SHOW_COUNT,
                             G_CALLBACK (counts_changed), view, 0);
}

void
nemo_view_groups_bind_preferences (GtkBuilder *builder)
{
    GtkComboBoxText *combo = GTK_COMBO_BOX_TEXT (gtk_builder_get_object (builder, "group_default"));
    for (guint i = 0; i < G_N_ELEMENTS (modes); i++) {
        gtk_combo_box_text_append (combo, nemo_group_mode_name (i), _(modes[i].label));
    }
    g_settings_bind (nemo_preferences, NEMO_PREFERENCES_GROUP_DEFAULT, combo, "active-id", G_SETTINGS_BIND_DEFAULT);
    g_settings_bind (nemo_preferences, NEMO_PREFERENCES_GROUP_REMEMBER,
                     gtk_builder_get_object (builder, "group_remember"), "active", G_SETTINGS_BIND_DEFAULT);
    g_settings_bind (nemo_preferences, NEMO_PREFERENCES_GROUP_SHOW_COUNT,
                     gtk_builder_get_object (builder, "group_count"), "active", G_SETTINGS_BIND_DEFAULT);
    g_settings_bind (nemo_preferences, NEMO_PREFERENCES_GROUP_REMEMBER_STATE,
                     gtk_builder_get_object (builder, "group_state"), "active", G_SETTINGS_BIND_DEFAULT);
}

gboolean
nemo_view_groups_key (GtkWidget *widget, GdkEventKey *event, NemoView *view)
{
    NemoViewGroups *groups = view->groups;
    if (!groups || event->is_modifier) return FALSE;
    guint modifiers = event->state & gtk_accelerator_get_default_mod_mask ();
    guint key = event->keyval;
    if (modifiers == (GDK_CONTROL_MASK | GDK_SHIFT_MASK) &&
        (key == GDK_KEY_Up || key == GDK_KEY_Down)) {
        NemoFileGroup *first = NULL, *prev = NULL, *next = NULL;
        for (GSequenceIter *i = g_sequence_get_begin_iter (groups->ordered);
             !g_sequence_iter_is_end (i); i = g_sequence_iter_next (i)) {
            NemoFileGroup *group = g_sequence_get (i);
            if (!group->count) continue;
            if (!first) first = group;
            if (key == GDK_KEY_Up && group == groups->focus) next = prev;
            if (key == GDK_KEY_Down && prev == groups->focus) next = group;
            prev = group;
        }
        groups->focus = next ? next : (key == GDK_KEY_Up ? prev : first);
        if (groups->focus) NEMO_VIEW_GET_CLASS (view)->reveal_group (view);
        gtk_widget_queue_draw (widget);
        return TRUE;
    }
    if (groups->focus && !modifiers) {
        if (key == GDK_KEY_space || key == GDK_KEY_Return || key == GDK_KEY_KP_Enter) {
            nemo_view_groups_toggle (view, groups->focus);
            return TRUE;
        }
        if (key == GDK_KEY_Left || key == GDK_KEY_Right) {
            set_collapsed (view, groups->focus, key == GDK_KEY_Left);
            return TRUE;
        }
        groups->focus = NULL;
        gtk_widget_queue_draw (widget);
    }
    return FALSE;
}

int
nemo_view_groups_height (GtkWidget *widget)
{
    g_autoptr(PangoLayout) layout = gtk_widget_create_pango_layout (widget, "Ag");
    int height;
    pango_layout_get_pixel_size (layout, NULL, &height);
    return height + 12;
}

void
nemo_view_groups_draw (NemoView *view, GtkWidget *widget, cairo_t *cr, NemoFileGroup *group,
                       int x, int y, int width, int height)
{
    GtkStyleContext *style = gtk_widget_get_style_context (widget);
    GdkRGBA color;
    gtk_style_context_get_color (style, GTK_STATE_FLAG_NORMAL, &color);
    g_autofree char *text = view->groups->show_count
        ? g_strdup_printf ("%s (%u)", group->key.label, group->count) : g_strdup (group->key.label);
    g_autoptr(PangoLayout) layout = gtk_widget_create_pango_layout (widget, text);
    PangoAttrList *attrs = pango_attr_list_new ();
    pango_attr_list_insert (attrs, pango_attr_weight_new (PANGO_WEIGHT_SEMIBOLD));
    pango_layout_set_attributes (layout, attrs);
    pango_attr_list_unref (attrs);
    pango_layout_set_ellipsize (layout, PANGO_ELLIPSIZE_END);
    pango_layout_set_width (layout, MAX (1, width - 44) * PANGO_SCALE);
    int w, h;
    pango_layout_get_pixel_size (layout, &w, &h);
    cairo_save (cr);
    cairo_rectangle (cr, x, y, width, height);
    cairo_clip (cr);
    gdk_cairo_set_source_rgba (cr, &color);
    double mid = y + height * .5;
    cairo_move_to (cr, x + 26, y + (height - h) / 2);
    pango_cairo_show_layout (cr, layout);
    cairo_save (cr);
    cairo_translate (cr, x + 13, mid);
    if (!group->collapsed) cairo_rotate (cr, G_PI_2);
    double r = MIN (height, h) * .23;
    cairo_move_to (cr, -r, -r);
    cairo_line_to (cr, r, 0);
    cairo_line_to (cr, -r, r);
    cairo_close_path (cr);
    cairo_fill (cr);
    cairo_restore (cr);
    color.alpha *= .25;
    gdk_cairo_set_source_rgba (cr, &color);
    cairo_rectangle (cr, x + w + 36, (int) mid, MAX (0, width - w - 46), 1);
    cairo_fill (cr);
    if (view->groups->focus == group && gtk_widget_has_focus (widget)) {
        gtk_render_focus (style, cr, x + 2, y + 1, width - 4, height - 2);
    }
    cairo_restore (cr);
}
