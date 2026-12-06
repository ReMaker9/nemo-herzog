/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-network-ui.h"
#include "nemo-bookmark-list.h"
#include "nemo-connect-server-dialog.h"
#include "nemo-file-management-properties.h"
#include <libnemo-private/nemo-network.h>
#include <libnemo-private/nemo-file-operations.h>
#include <glib/gi18n.h>

static void
network_action (GtkAction *action, NemoView *view)
{
    GtkWindow *parent = GTK_WINDOW (nemo_view_get_nemo_window (view));
    const char *name = gtk_action_get_name (action);
    if (g_str_equal (name, "NetworkRefresh") || g_str_equal (name, "NetworkUpdateDevice")) {
        nemo_network_refresh ();
    } else if (g_str_equal (name, "NetworkExtended")) {
        nemo_network_extended_dialog (parent);
    } else if (g_str_equal (name, "NetworkSupport")) {
        nemo_network_show_support (parent);
    } else if (g_str_equal (name, "NetworkSettings")) {
        nemo_file_management_properties_dialog_show (parent, "network");
    } else if (g_str_equal (name, "NetworkConnect")) {
        gtk_widget_show (nemo_connect_server_dialog_new (NEMO_WINDOW (parent)));
    }
}

static void
disconnect_mount (GtkWindow *parent, GFile *location)
{
    g_autoptr(GVolumeMonitor) monitor = g_volume_monitor_get ();
    GList *mounts = g_volume_monitor_get_mounts (monitor);
    for (GList *l = mounts; l; l = l->next) {
        g_autoptr(GFile) root = g_mount_get_root (l->data);
        if (g_file_equal (root, location) && g_mount_can_unmount (l->data)) {
            nemo_file_operations_unmount_mount (parent, l->data, FALSE, TRUE);
            break;
        }
    }
    g_list_free_full (mounts, g_object_unref);
}

static void
device_action (GtkAction *action, NemoView *view)
{
    GList *files = nemo_view_get_selection (view);
    if (!files) return;
    g_autofree char *uri = nemo_file_get_uri (files->data);
    g_autofree char *target = nemo_file_get_activation_uri (files->data);
    nemo_file_list_free (files);
    NemoNetworkDevice *device = nemo_network_lookup (uri);
    if (!device) return;

    const char *name = gtk_action_get_name (action);
    GtkClipboard *clipboard = gtk_widget_get_clipboard (GTK_WIDGET (view), GDK_SELECTION_CLIPBOARD);
    if (g_str_equal (name, "NetworkCopyName")) {
        gtk_clipboard_set_text (clipboard, device->name, -1);
    } else if (g_str_equal (name, "NetworkCopyIP")) {
        if (device->ip) gtk_clipboard_set_text (clipboard, device->ip, -1);
    } else if (g_str_equal (name, "NetworkCopyAddress")) {
        if (target && !g_str_has_prefix (target, NEMO_NETWORK_URI)) {
            gtk_clipboard_set_text (clipboard, target, -1);
        } else {
            g_autoptr(GString) addresses = g_string_new (NULL);
            for (guint i = 0; i < device->services->len; i++) {
                NemoNetworkService *s = g_ptr_array_index (device->services, i);
                if (i) g_string_append_c (addresses, '\n');
                g_string_append (addresses, s->uri);
            }
            gtk_clipboard_set_text (clipboard, addresses->str, -1);
        }
    } else if (g_str_equal (name, "NetworkVia")) {
        g_autofree char *path = g_strconcat (NEMO_NETWORK_URI, device->id, NULL);
        g_autoptr(GFile) location = g_file_new_for_uri (path);
        nemo_window_slot_open_location (nemo_view_get_nemo_window_slot (view), location, 0);
    } else if (g_str_equal (name, "NetworkBookmark")) {
        NemoBookmarkList *list = nemo_bookmark_list_get_default ();
        gboolean all = !target || g_str_has_prefix (target, NEMO_NETWORK_URI);
        for (guint i = 0; i < device->services->len; i++) {
            NemoNetworkService *s = g_ptr_array_index (device->services, i);
            if (!all && !g_str_equal (s->uri, target)) continue;
            g_autoptr(GFile) location = g_file_new_for_uri (s->uri);
            g_autofree char *label = g_strdup_printf ("%s · %s", device->name, s->label);
            NemoBookmark *bookmark = nemo_bookmark_new (location, label, "folder-remote-symbolic", NULL);
            if (!nemo_bookmark_list_contains (list, bookmark)) nemo_bookmark_list_append (list, bookmark);
            g_object_unref (bookmark);
        }
    } else if (g_str_equal (name, "NetworkDisconnect") && target) {
        g_autoptr(GFile) location = g_file_new_for_uri (target);
        disconnect_mount (GTK_WINDOW (nemo_view_get_nemo_window (view)), location);
    }
}

static const GtkActionEntry actions[] = {
    { "NetworkRefresh", "view-refresh-symbolic", N_("Refresh Network"), NULL, NULL, G_CALLBACK (network_action) },
    { "NetworkExtended", NULL, N_("Extended Search"), NULL, NULL, G_CALLBACK (network_action) },
    { "NetworkConnect", NULL, N_("Connect to Server…"), NULL, NULL, G_CALLBACK (network_action) },
    { "NetworkSupport", NULL, N_("Check Network Support"), NULL, NULL, G_CALLBACK (network_action) },
    { "NetworkSettings", NULL, N_("Network Settings"), NULL, NULL, G_CALLBACK (network_action) },
    { "NetworkUpdateDevice", NULL, N_("Refresh Device"), NULL, NULL, G_CALLBACK (network_action) },
    { "NetworkVia", NULL, N_("Connect Via…"), NULL, NULL, G_CALLBACK (device_action) },
    { "NetworkBookmark", NULL, N_("Add to Bookmarks"), NULL, NULL, G_CALLBACK (device_action) },
    { "NetworkCopyIP", NULL, N_("Copy IP Address"), NULL, NULL, G_CALLBACK (device_action) },
    { "NetworkCopyName", NULL, N_("Copy Device Name"), NULL, NULL, G_CALLBACK (device_action) },
    { "NetworkCopyAddress", NULL, N_("Copy Network Address"), NULL, NULL, G_CALLBACK (device_action) },
    { "NetworkDisconnect", NULL, N_("Disconnect"), NULL, NULL, G_CALLBACK (device_action) }
};

void
nemo_network_add_actions (NemoView *view, GtkActionGroup *group)
{
    gtk_action_group_add_actions (group, actions, G_N_ELEMENTS (actions), view);
    for (guint i = 0; i < G_N_ELEMENTS (actions); i++)
        gtk_action_set_visible (gtk_action_group_get_action (group, actions[i].name), FALSE);
}

void
nemo_network_update_actions (NemoView *view, GtkActionGroup *group, GList *selection)
{
    gboolean was_network = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (group), "network-actions"));
    g_autofree char *location = nemo_view_get_uri (view);
    gboolean network = location && g_str_has_prefix (location, NEMO_NETWORK_URI);
    if (!network && !was_network) return;
    g_object_set_data (G_OBJECT (group), "network-actions", GINT_TO_POINTER (network));
    g_autofree char *uri = network && selection && !selection->next ? nemo_file_get_uri (selection->data) : NULL;
    NemoNetworkDevice *device = nemo_network_lookup (uri);
    gboolean root = network && g_str_equal (location, NEMO_NETWORK_URI);
    g_autofree char *target = device ? nemo_file_get_activation_uri (selection->data) : NULL;
    gboolean mounted = FALSE;
    for (guint i = 0; device && i < device->services->len; i++) {
        NemoNetworkService *s = g_ptr_array_index (device->services, i);
        if (s->source == NETWORK_MOUNTED && g_strcmp0 (target, s->uri) == 0) mounted = TRUE;
    }
    for (guint i = 0; i < G_N_ELEMENTS (actions); i++) {
        const char *name = actions[i].name;
        gboolean visible = actions[i].callback == G_CALLBACK (network_action) ? network : device != NULL;
        if (g_str_equal (name, "NetworkRefresh") || g_str_equal (name, "NetworkExtended")) visible = root;
        if (g_str_equal (name, "NetworkUpdateDevice")) visible = root && device;
        if (g_str_equal (name, "NetworkCopyIP")) visible = device && device->ip;
        if (g_str_equal (name, "NetworkVia")) visible = root && device;
        if (g_str_equal (name, "NetworkDisconnect")) visible = mounted;
        GtkAction *action = gtk_action_group_get_action (group, name);
        gtk_action_set_visible (action, visible);
        if (g_str_equal (name, "NetworkBookmark"))
            gtk_action_set_label (action, root && device && device->services->len > 1
                                  ? _("Bookmark All Services") : _("Add to Bookmarks"));
    }
}
