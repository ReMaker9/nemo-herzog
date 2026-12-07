/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-network.h"
#include "nemo-global-preferences.h"

struct _NemoNetwork {
    GObject parent;
    NemoNetworkReport report;
    gint64 checked;
    gboolean checking;
    gboolean recheck;
    NemoNetworkStatus browser;
    guint users;
    guint debounce;
    guint timeout;
    GCancellable *browse;
    GFileMonitor *monitor;
    gboolean failed;
    GVolumeMonitor *volumes;
    GDBusConnection *bus;
    gint64 seen;
    GPtrArray *entries;
    gboolean rescan;
};

static void browse (NemoNetwork *self);

G_DEFINE_TYPE (NemoNetwork, nemo_network, G_TYPE_OBJECT)

static void
nemo_network_class_init (NemoNetworkClass *klass)
{
    g_signal_new ("add-bookmarks", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);
    g_signal_new ("devices-changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);
    g_signal_new ("support-changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void
nemo_network_init (NemoNetwork *self)
{
}

/* The cache is shared by all windows. No worker runs between checks. */
NemoNetwork *
nemo_network_get (void)
{
    static NemoNetwork *network;
    if (network == NULL) network = g_object_new (NEMO_TYPE_NETWORK, NULL);
    return network;
}

const NemoNetworkReport *
nemo_network_report (void)
{
    return &nemo_network_get ()->report;
}

void
nemo_network_evaluate (NemoNetworkReport *report, const char * const *schemes,
                       gboolean online, gboolean classic, gboolean wsd, gboolean helper,
                       gboolean dns_sd, NemoNetworkStatus avahi)
{
    static const char * const protocols[] = {
        NULL, "network", "smb", "smb", "wsdd", "dns-sd",
        "ftp", "ftps", "sftp", "dav", "davs", "nfs"
    };
    NemoNetworkStatus *state = report->state;
    state[NET_CONNECTION] = online ? NET_AVAILABLE : NET_UNREACHABLE;
    for (int i = NET_BROWSER; i < NET_N_FEATURES; i++) {
        state[i] = g_strv_contains (schemes, protocols[i]) ? NET_AVAILABLE : NET_UNSUPPORTED;
    }
    if (!classic && state[NET_SMB] == NET_AVAILABLE) state[NET_CLASSIC] = NET_DISABLED;
    if (!wsd) state[NET_WSD] = NET_DISABLED;
    else if (state[NET_WSD] == NET_AVAILABLE && !helper) state[NET_WSD] = NET_MISSING;
    if (!dns_sd) state[NET_DNS_SD] = NET_DISABLED;
    else if (state[NET_DNS_SD] == NET_AVAILABLE) state[NET_DNS_SD] = avahi;
}

guint
nemo_network_warnings (const NemoNetworkReport *report)
{
    guint flags = 0;
    if (report->state[NET_CONNECTION] != NET_AVAILABLE) return 0;
    for (int i = NET_BROWSER; i <= NET_DNS_SD; i++) {
        NemoNetworkStatus state = report->state[i];
        if (i != NET_CLASSIC && state != NET_AVAILABLE && state != NET_DISABLED && state != NET_UNKNOWN)
            flags |= state << (3 * i);
    }
    return flags;
}

static GSettings *
display_settings (const char *schema_id, const char *key)
{
    GSettingsSchemaSource *source = g_settings_schema_source_get_default ();
    g_autoptr(GSettingsSchema) schema = g_settings_schema_source_lookup (source, schema_id, TRUE);
    if (!schema || !g_settings_schema_has_key (schema, key)) return NULL;
    return g_settings_new_full (schema, NULL, NULL);
}

static gboolean
display_enabled (const char *schema_id, const char *key)
{
    g_autoptr(GSettings) settings = display_settings (schema_id, key);
    if (!settings) return TRUE;
    g_autofree char *mode = g_settings_get_string (settings, key);
    return !g_str_equal (mode, "disabled");
}

gboolean
nemo_network_classic_writable (void)
{
    g_autoptr(GSettings) settings = display_settings ("org.gnome.system.smb", "display-mode");
    return settings && g_settings_is_writable (settings, "display-mode");
}

static NemoNetworkStatus
avahi_status (GCancellable *cancel)
{
    g_autoptr(GDBusConnection) bus = g_bus_get_sync (G_BUS_TYPE_SYSTEM, cancel, NULL);
    if (!bus) return NET_UNKNOWN;

    /* GetState also works with D-Bus activation. An unowned name is not a failure. */
    g_autoptr(GError) error = NULL;
    g_autoptr(GVariant) reply = g_dbus_connection_call_sync (bus, "org.freedesktop.Avahi",
        "/", "org.freedesktop.Avahi.Server", "GetState", NULL, G_VARIANT_TYPE ("(i)"),
        G_DBUS_CALL_FLAGS_NONE, 1500, cancel, &error);
    if (reply) {
        gint state;
        g_variant_get (reply, "(i)", &state);
        return state == 2 ? NET_AVAILABLE : NET_LIMITED;
    }
    if (g_error_matches (error, G_DBUS_ERROR, G_DBUS_ERROR_SERVICE_UNKNOWN)) {
        g_autofree char *daemon = g_find_program_in_path ("avahi-daemon");
        if (daemon) return NET_UNREACHABLE;
        for (const char * const *dir = g_get_system_data_dirs (); *dir; dir++) {
            g_autofree char *service = g_build_filename (*dir, "dbus-1", "system-services",
                                                         "org.freedesktop.Avahi.service", NULL);
            if (g_file_test (service, G_FILE_TEST_IS_REGULAR)) return NET_UNREACHABLE;
        }
        return NET_MISSING;
    }
    return NET_UNREACHABLE;
}

static void
check_support (GTask *task, gpointer source, gpointer data, GCancellable *cancel)
{
    const char * const *schemes = g_vfs_get_supported_uri_schemes (g_vfs_get_default ());
    gboolean online = g_network_monitor_get_network_available (g_network_monitor_get_default ());
    gboolean dns = display_enabled ("org.gnome.system.dns_sd", "display-local");
    gboolean wsd = display_enabled ("org.gnome.system.wsdd", "display-mode");
    g_autofree char *helper = g_find_program_in_path ("wsdd");
    NemoNetworkReport *report = g_new0 (NemoNetworkReport, 1);
    nemo_network_evaluate (report, schemes, online,
                           display_enabled ("org.gnome.system.smb", "display-mode"),
                           wsd, helper != NULL, dns, dns ? avahi_status (cancel) : NET_UNKNOWN);
    if (online && report->state[NET_WSD] == NET_AVAILABLE && g_settings_get_boolean (nemo_preferences, "network-discovery")) {
        g_autoptr(GFile) location = g_file_new_for_uri ("wsdd:///");
        g_autoptr(GFileInfo) root = g_file_query_info (location, "standard::type", 0, cancel, NULL);
        if (!root) report->state[NET_WSD] = NET_UNREACHABLE;
    }
    g_task_return_pointer (task, report, g_free);
}

static void
support_ready (GObject *source, GAsyncResult *result, gpointer data)
{
    NemoNetwork *self = NEMO_NETWORK (source);
    g_autofree NemoNetworkReport *report = g_task_propagate_pointer (G_TASK (result), NULL);
    self->checking = FALSE;
    if (self->recheck) {
        self->recheck = FALSE;
        nemo_network_check (TRUE);
        return;
    }
    if (report) {
        gboolean restored = (self->report.state[NET_WSD] == NET_MISSING && report->state[NET_WSD] == NET_AVAILABLE) ||
                            (self->report.state[NET_DNS_SD] == NET_MISSING && report->state[NET_DNS_SD] == NET_AVAILABLE);
        self->browser = report->state[NET_BROWSER];
        if (self->failed && self->browser == NET_AVAILABLE)
            report->state[NET_BROWSER] = NET_UNREACHABLE;
        self->report = *report;
        self->checked = g_get_monotonic_time ();
        g_signal_emit_by_name (self, "support-changed");
        if (restored && self->users && g_settings_get_boolean (nemo_preferences, "network-discovery")) browse (self);
    }
}

void
nemo_network_check (gboolean refresh)
{
    NemoNetwork *self = nemo_network_get ();
    if (self->checking || (!refresh && self->checked &&
        g_get_monotonic_time () - self->checked < 60 * G_TIME_SPAN_SECOND)) return;

    self->checking = TRUE;
    g_autoptr(GTask) task = g_task_new (self, NULL, support_ready, NULL);
    g_task_run_in_thread (task, check_support);
}

static const char *
network_icon (GFileInfo *info)
{
    GIcon *icon = g_file_info_get_icon (info);
    if (G_IS_THEMED_ICON (icon)) {
        const char * const *names = g_themed_icon_get_names (G_THEMED_ICON (icon));
        if (names && names[0]) return names[0];
    }
    return "network-workgroup";
}

void
nemo_network_rebuild (void)
{
    NemoNetwork *self = nemo_network_get ();
    GHashTable *devices = nemo_network_devices ();
    GHashTableIter iter;
    gpointer key, value;
    /* Keep unconfirmed announcements briefly. Replace the complete service
     * list for each device when a new snapshot arrives. */
    g_autoptr(GHashTable) previous = g_hash_table_new (g_str_hash, g_str_equal);
    g_hash_table_iter_init (&iter, devices);
    while (g_hash_table_iter_next (&iter, &key, &value)) {
        NemoNetworkDevice *device = value;
        if (device->source == NETWORK_ADVERTISED && self->entries && !device->stale) {
            g_hash_table_iter_steal (&iter);
            g_hash_table_insert (previous, key, value);
        } else {
            g_hash_table_iter_remove (&iter);
        }
    }
    g_hash_table_remove_all (nemo_network_folders ());
    for (guint i = 0; self->entries && i < self->entries->len; i++) {
        GFileInfo *info = g_ptr_array_index (self->entries, i);
        const char *target = g_file_info_get_attribute_string (info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI);
        if (!target || g_str_equal (target, "smb:///") || g_str_equal (target, "wsdd:///") ||
            g_str_equal (target, "dns-sd://local/")) {
            const char *name = g_file_info_get_name (info);
            if (name) g_hash_table_replace (nemo_network_folders (), g_strdup (name), g_object_ref (info));
            continue;
        }
        NemoNetworkDevice *device = nemo_network_add_service (target, g_file_info_get_display_name (info),
                                                               network_icon (info), NETWORK_ADVERTISED);
        if (device) {
            device->seen = self->seen;
            device->stale = self->failed;
        }
    }
    nemo_network_add_candidates ();
    GVolumeMonitor *volumes = g_volume_monitor_get ();
    GList *mounts = g_volume_monitor_get_mounts (volumes);
    for (GList *l = mounts; l; l = l->next) {
        g_autoptr(GFile) root = g_mount_get_root (l->data);
        if (g_file_is_native (root)) continue;
        g_autofree char *uri = g_file_get_uri (root);
        g_autofree char *name = g_mount_get_name (l->data);
        nemo_network_add_service (uri, name, "folder-remote", NETWORK_MOUNTED);
    }
    g_list_free_full (mounts, g_object_unref);
    g_object_unref (volumes);
    if (g_settings_get_boolean (nemo_preferences, "network-show-saved"))
        g_signal_emit_by_name (self, "add-bookmarks");

    g_hash_table_iter_init (&iter, previous);
    while (g_hash_table_iter_next (&iter, &key, &value)) {
        NemoNetworkDevice *device = value;
        device->stale = TRUE;
        if (!g_hash_table_contains (devices, key)) {
            g_hash_table_insert (devices, key, value);
        } else {
            nemo_network_device_free (device);
        }
    }
    nemo_network_changed ();
}

static gboolean
refresh_later (gpointer data)
{
    NemoNetwork *self = data;
    self->debounce = 0;
    if (self->users && g_settings_get_boolean (nemo_preferences, "network-discovery")) browse (self);
    return G_SOURCE_REMOVE;
}

static void
announcements_changed (NemoNetwork *self)
{
    if (!self->users || self->debounce) return;
    self->debounce = g_timeout_add (650, refresh_later, self);
}

gboolean
nemo_network_set_classic_browsing (gboolean enabled)
{
    NemoNetwork *self = nemo_network_get ();
    g_autoptr(GSettings) settings = display_settings ("org.gnome.system.smb", "display-mode");
    if (!settings || !g_settings_set_string (settings, "display-mode", enabled ? "merged" : "disabled"))
        return FALSE;

    /* An in-flight check may already have read the old display mode. */
    if (self->checking) self->recheck = TRUE;
    else nemo_network_check (TRUE);
    announcements_changed (self);
    return TRUE;
}

static void
enumerate_network (GTask *task, gpointer source, gpointer data, GCancellable *cancel)
{
    g_autoptr(GFile) root = g_file_new_for_uri (NEMO_NETWORK_URI);
    g_autoptr(GError) error = NULL;
    g_autoptr(GFileEnumerator) files = g_file_enumerate_children (root,
        "standard::*,access::*,mountable::*",
        G_FILE_QUERY_INFO_NONE, cancel, &error);
    if (!files) {
        g_task_return_error (task, g_steal_pointer (&error));
        return;
    }
    GPtrArray *items = g_ptr_array_new_with_free_func (g_object_unref);
    GFileInfo *info;
    while ((info = g_file_enumerator_next_file (files, cancel, &error))) {
        g_ptr_array_add (items, info);
    }
    if (error) {
        g_ptr_array_unref (items);
        g_task_return_error (task, g_steal_pointer (&error));
        return;
    }
    if (GPOINTER_TO_INT (data)) {
        GFileMonitor *monitor = g_file_monitor_directory (root, 0, cancel, NULL);
        if (monitor) g_object_set_data_full (G_OBJECT (task), "monitor", monitor, g_object_unref);
    }
    g_task_return_pointer (task, items, (GDestroyNotify) g_ptr_array_unref);
}

static void
browse_result (NemoNetwork *self, gboolean failed)
{
    self->failed = failed;
    if (self->browser == NET_AVAILABLE) {
        self->report.state[NET_BROWSER] = failed ? NET_UNREACHABLE : NET_AVAILABLE;
        g_signal_emit_by_name (self, "support-changed");
    }
    nemo_network_rebuild ();
}

static void
browse_ready (GObject *source, GAsyncResult *result, gpointer data)
{
    NemoNetwork *self = NEMO_NETWORK (source);
    GTask *task = G_TASK (result);
    if (g_task_get_cancellable (task) != self->browse) return;
    g_clear_handle_id (&self->timeout, g_source_remove);
    g_clear_object (&self->browse);
    if (!self->monitor) {
        self->monitor = g_object_steal_data (G_OBJECT (task), "monitor");
        if (self->monitor)
            g_signal_connect_swapped (self->monitor, "changed", G_CALLBACK (announcements_changed), self);
    }
    GPtrArray *items = g_task_propagate_pointer (task, NULL);
    if (items) {
        g_clear_pointer (&self->entries, g_ptr_array_unref);
        self->entries = items;
        self->seen = g_get_real_time () / G_USEC_PER_SEC;
    }
    browse_result (self, items == NULL);
    if (self->rescan) announcements_changed (self);
    self->rescan = FALSE;
}

static void
stop_browsing (NemoNetwork *self)
{
    g_clear_handle_id (&self->timeout, g_source_remove);
    g_clear_handle_id (&self->debounce, g_source_remove);
    if (self->browse) g_cancellable_cancel (self->browse);
    g_clear_object (&self->browse);
    self->rescan = FALSE;
}

static gboolean
browse_timeout (gpointer data)
{
    NemoNetwork *self = data;
    self->timeout = 0;
    stop_browsing (self);
    browse_result (self, TRUE);
    return G_SOURCE_REMOVE;
}

static void
browse (NemoNetwork *self)
{
    if (!self->users) return;
    if (self->browse) {
        self->rescan = TRUE;
        return;
    }
    self->browse = g_cancellable_new ();
    self->timeout = g_timeout_add_seconds (10, browse_timeout, self);
    g_autoptr(GTask) task = g_task_new (self, self->browse, browse_ready, NULL);
    gboolean watch = g_settings_get_boolean (nemo_preferences, "network-discovery");
    g_task_set_task_data (task, GINT_TO_POINTER (watch && !self->monitor), NULL);
    g_task_run_in_thread (task, enumerate_network);
    g_signal_emit_by_name (self, "devices-changed");
}

void
nemo_network_cancel (void)
{
    stop_browsing (nemo_network_get ());
    nemo_network_scan_cancel ();
    nemo_network_changed ();
}

gboolean
nemo_network_busy (void)
{
    return nemo_network_get ()->browse || nemo_network_scanning ();
}

gboolean
nemo_network_failed (void)
{
    return nemo_network_get ()->failed;
}

void
nemo_network_refresh (void)
{
    NemoNetwork *self = nemo_network_get ();
    if (!self->users) return;
    nemo_network_check (TRUE);
    if (!self->browse) browse (self);
    nemo_network_scan_trusted (TRUE);
}

static void
connection_changed (NemoNetwork *self)
{
    nemo_network_cancel ();
    g_clear_object (&self->monitor);
    g_clear_pointer (&self->entries, g_ptr_array_unref);
    self->failed = FALSE;
    nemo_network_clear_candidates ();
    nemo_network_forget ();
    if (self->users) {
        nemo_network_rebuild ();
        nemo_network_check (TRUE);
        announcements_changed (self);
    }
}

/* Access point changes can leave the IP routing table unchanged. Invalidate
 * trust and cached rows even when GNetworkMonitor sees no new route. */
static void
link_changed (GDBusConnection *bus, const char *sender, const char *path, const char *interface,
              const char *signal, GVariant *parameters, gpointer data)
{
    g_autoptr(GVariant) changes = g_variant_get_child_value (parameters, 1);
    const char *keys[] = { "ActiveAccessPoint", "ActiveConnection", "Ip4Config" };
    for (guint i = 0; i < G_N_ELEMENTS (keys); i++) {
        g_autoptr(GVariant) value = g_variant_lookup_value (changes, keys[i], NULL);
        if (value) {
            connection_changed (data);
            break;
        }
    }
}

static void
watch_links (GObject *source, GAsyncResult *result, gpointer data)
{
    NemoNetwork *self = data;
    self->bus = g_bus_get_finish (result, NULL);
    if (self->bus) {
        g_dbus_connection_signal_subscribe (self->bus, "org.freedesktop.NetworkManager",
            "org.freedesktop.DBus.Properties", "PropertiesChanged", NULL,
            "org.freedesktop.NetworkManager.Device", G_DBUS_SIGNAL_FLAGS_MATCH_ARG0_NAMESPACE,
            link_changed, self, NULL);
    }
}

static void
preferences_changed (GSettings *settings, const char *key, NemoNetwork *self)
{
    if (g_str_equal (key, "network-discovery")) connection_changed (self);
    else if (g_str_equal (key, "network-extended") || g_str_equal (key, "network-trusted")) {
        nemo_network_scan_cancel ();
        nemo_network_clear_candidates ();
        nemo_network_rebuild ();
    } else if (g_str_has_prefix (key, "network-")) nemo_network_rebuild ();
}

static void
mounts_changed (NemoNetwork *self)
{
    if (self->users || g_hash_table_size (nemo_network_devices ()))
        nemo_network_rebuild ();
}

void
nemo_network_acquire (void)
{
    NemoNetwork *self = nemo_network_get ();
    if (self->users++ != 0) return;
    static gboolean initialized;
    if (!initialized) {
        initialized = TRUE;
        g_bus_get (G_BUS_TYPE_SYSTEM, NULL, watch_links, self);
        self->volumes = g_volume_monitor_get ();
        g_signal_connect_swapped (self->volumes, "mount-added", G_CALLBACK (mounts_changed), self);
        g_signal_connect_swapped (self->volumes, "mount-removed", G_CALLBACK (mounts_changed), self);
        g_signal_connect_swapped (self->volumes, "mount-changed", G_CALLBACK (mounts_changed), self);
        g_signal_connect_swapped (g_network_monitor_get_default (), "network-changed",
                                  G_CALLBACK (connection_changed), self);
        g_signal_connect (nemo_preferences, "changed", G_CALLBACK (preferences_changed), self);
    }
    nemo_network_rebuild ();
    if (g_settings_get_boolean (nemo_preferences, "network-discovery")) browse (self);
    nemo_network_scan_trusted (FALSE);
}

void
nemo_network_release (void)
{
    NemoNetwork *self = nemo_network_get ();
    g_return_if_fail (self->users > 0);
    if (--self->users) return;
    nemo_network_cancel ();
    g_clear_object (&self->monitor);
}
