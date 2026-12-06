/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-network.h"
#include "nemo-global-preferences.h"
#include "nemo-directory-private.h"
#include <glib/gi18n.h>
#include <string.h>

static GHashTable *devices;
static guint update_id;

static void
free_service (gpointer data)
{
    NemoNetworkService *service = data;
    g_free (service->uri);
    g_free (service->label);
    g_free (service);
}

void
nemo_network_device_free (gpointer data)
{
    NemoNetworkDevice *device = data;
    g_free (device->id);
    g_free (device->name);
    g_free (device->host);
    g_free (device->ip);
    g_free (device->icon);
    g_ptr_array_unref (device->services);
    g_free (device);
}

GHashTable *
nemo_network_devices (void)
{
    if (!devices) devices = g_hash_table_new_full (g_str_hash, g_str_equal, NULL, nemo_network_device_free);
    return devices;
}

/* Keep GVfs navigation folders (for example a separate Windows Network)
 * intact. They are not individual devices and have no service counts. */
GHashTable *
nemo_network_folders (void)
{
    static GHashTable *folders;
    if (!folders) folders = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_object_unref);
    return folders;
}

NemoNetworkDevice *
nemo_network_lookup (const char *uri)
{
    if (!uri || !g_str_has_prefix (uri, NEMO_NETWORK_URI "device-")) return NULL;
    g_autofree char *id = g_strdup (uri + strlen (NEMO_NETWORK_URI));
    id[strcspn (id, "/")] = 0;
    return g_hash_table_lookup (nemo_network_devices (), id);
}

static const char *
protocol_name (const char *scheme)
{
    static const struct { const char *scheme; const char *label; } protocols[] = {
        { "smb", "SMB" }, { "ftp", "FTP" }, { "ftps", "FTPS" }, { "ftpis", "FTPS" },
        { "sftp", "SFTP" }, { "ssh", "SFTP" }, { "nfs", "NFS" }, { "afp", "AFP" },
        { "dav", "WebDAV" }, { "davs", "WebDAVS" }, { "dav+sd", "WebDAV" },
        { "davs+sd", "WebDAVS" }, { "dns-sd", "DNS-SD" }, { "wsdd", "WS-Discovery" }
    };
    for (guint i = 0; i < G_N_ELEMENTS (protocols); i++) {
        if (g_strcmp0 (scheme, protocols[i].scheme) == 0) return protocols[i].label;
    }
    return NULL;
}

NemoNetworkDevice *
nemo_network_add_service (const char *uri, const char *name, const char *icon, NemoNetworkSource source)
{
    if (!uri || g_str_has_prefix (uri, "file:")) return NULL;
    g_autoptr(GUri) parsed = g_uri_parse (uri, G_URI_FLAGS_ENCODED | G_URI_FLAGS_HAS_PASSWORD |
                                        G_URI_FLAGS_HAS_AUTH_PARAMS, NULL);
    if (!parsed || g_uri_get_password (parsed) || g_uri_get_auth_params (parsed) ||
        g_uri_get_query (parsed) || g_uri_get_fragment (parsed)) return NULL;
    const char *protocol = protocol_name (g_uri_get_scheme (parsed));
    const char *host = g_uri_get_host (parsed);
    if (!protocol || !host || (source == NETWORK_ADVERTISED && g_uri_get_userinfo (parsed))) return NULL;

    /* An SSH announcement alone says nothing about the SFTP subsystem. */
    if (source == NETWORK_ADVERTISED && g_str_equal (g_uri_get_scheme (parsed), "ssh"))
        source = NETWORK_PROBE;

    /* Never infer a permanent identity from a numeric address. Do not group
     * service directories or distinct announcements just by their display name. */
    gboolean numeric = g_hostname_is_ip_address (host);
    g_autofree char *key = g_ascii_strdown (host, -1);
    if (!*host || g_str_equal (host, "local") || g_str_has_suffix (g_uri_get_scheme (parsed), "+sd")) {
        g_free (key);
        key = g_strdup (uri);
    } else if (numeric) {
        g_free (key);
        key = g_strdup_printf ("%s/%s", host, name ? name : host);
    }
    g_autofree char *hash = g_compute_checksum_for_string (G_CHECKSUM_SHA256, key, -1);
    g_autofree char *id = g_strconcat ("device-", hash, NULL);
    NemoNetworkDevice *device = g_hash_table_lookup (nemo_network_devices (), id);
    /* A saved bookmark or a mount can use a different friendly name for
     * exactly the same numeric endpoint. Compare its full URI, never just IP. */
    if (numeric && !device && source != NETWORK_ADVERTISED) {
        GHashTableIter iter;
        gpointer value;
        g_hash_table_iter_init (&iter, devices);
        while (!device && g_hash_table_iter_next (&iter, NULL, &value)) {
            NemoNetworkDevice *other = value;
            if (g_strcmp0 (other->ip, host)) continue;
            for (guint i = 0; i < other->services->len; i++) {
                NemoNetworkService *s = g_ptr_array_index (other->services, i);
                if (g_str_equal (s->uri, uri)) device = other;
            }
        }
    }
    if (!device) {
        device = g_new0 (NemoNetworkDevice, 1);
        device->id = g_steal_pointer (&id);
        device->host = g_strdup (host);
        if (numeric) device->ip = g_strdup (host);
        device->name = g_strdup (name && *name ? name : host);
        device->icon = g_strdup (icon ? icon : "network-workgroup");
        device->services = g_ptr_array_new_with_free_func (free_service);
        g_hash_table_insert (devices, device->id, device);
    }
    if (source != NETWORK_SAVED) {
        device->seen = g_get_real_time () / G_USEC_PER_SEC;
        device->stale = FALSE;
        device->failed = FALSE;
    }
    device->source = MAX (device->source, source);
    for (guint i = 0; i < device->services->len; i++) {
        NemoNetworkService *s = g_ptr_array_index (device->services, i);
        if (g_str_equal (s->uri, uri)) {
            if (s->source == NETWORK_PROBE && source > NETWORK_PROBE) {
                g_free (s->label);
                s->label = g_strdup (protocol);
            }
            s->source = MAX (s->source, source);
            return device;
        }
    }
    NemoNetworkService *service = g_new0 (NemoNetworkService, 1);
    service->uri = g_strdup (uri);
    service->source = source;
    service->label = source == NETWORK_PROBE ? g_strdup_printf (_("%s (possible)"), protocol)
                                            : g_strdup (protocol);
    g_ptr_array_add (device->services, service);
    return device;
}

const char *
nemo_network_status (NemoNetworkDevice *device)
{
    if (device->source == NETWORK_MOUNTED) return _("Connected");
    if (device->failed) return _("Unreachable");
    if (device->stale) return _("Last seen");
    if (device->source == NETWORK_ADVERTISED) return _("Available");
    return _("Unknown status");
}

const char *
nemo_network_kind (NemoNetworkDevice *device)
{
    if (device->source == NETWORK_SAVED) return N_("Saved connections");
    if (g_str_has_prefix (device->icon, "computer")) return N_("Computers");
    if (g_str_has_prefix (device->icon, "drive-harddisk")) return N_("Network storage");
    if (g_str_has_prefix (device->icon, "network-server")) return N_("Servers");
    return N_("Other network devices");
}

char *
nemo_network_attribute (NemoNetworkDevice *device, const char *column)
{
    if (g_str_equal (column, "network_host")) return g_strdup (device->ip ? "" : device->host);
    if (g_str_equal (column, "network_ip")) return g_strdup (device->ip ? device->ip : "—");
    if (g_str_equal (column, "network_state")) return g_strdup (nemo_network_status (device));
    if (g_str_equal (column, "network_seen") && device->seen) {
        g_autoptr(GDateTime) time = g_date_time_new_from_unix_local (device->seen);
        return g_date_time_format (time, "%x %R");
    }
    if (g_str_equal (column, "network_services")) {
        GString *services = g_string_new (NULL);
        for (guint i = 0; i < device->services->len; i++) {
            NemoNetworkService *s = g_ptr_array_index (device->services, i);
            if (i) g_string_append (services, " · ");
            g_string_append (services, s->label);
        }
        return g_string_free (services, FALSE);
    }
    return NULL;
}

char *
nemo_network_description (NemoNetworkDevice *device)
{
    GString *text = g_string_new (device->name);
    if (*device->host && !device->ip && g_strcmp0 (device->host, device->name))
        g_string_append_printf (text, " · %s", device->host);
    if (device->ip && g_settings_get_boolean (nemo_preferences, "network-show-ip") &&
        g_strcmp0 (device->ip, device->name))
        g_string_append_printf (text, " · %s", device->ip);
    if (g_settings_get_boolean (nemo_preferences, "network-show-services")) {
        for (guint i = 0; i < device->services->len; i++) {
            NemoNetworkService *s = g_ptr_array_index (device->services, i);
            g_string_append_printf (text, " · %s", s->label);
        }
    }
    g_string_append_printf (text, " · %s", nemo_network_status (device));
    if (device->stale && device->seen) {
        g_autoptr(GDateTime) date = g_date_time_new_from_unix_local (device->seen);
        g_autofree char *time = g_date_time_format (date, "%x %R");
        g_string_append_printf (text, " %s", time);
    }
    return g_string_free (text, FALSE);
}

gboolean
nemo_network_is_location (GFile *location)
{
    if (!location || !g_file_has_uri_scheme (location, "network")) return FALSE;
    if (!g_file_has_parent (location, NULL)) return TRUE;
    g_autofree char *name = g_file_get_basename (location);
    return name && g_str_has_prefix (name, "device-");
}

static GFileInfo *
entry (const char *id, const char *title, const char *icon, const char *target)
{
    GFileInfo *info = g_file_info_new ();
    g_autoptr(GIcon) image = g_themed_icon_new_with_default_fallbacks (icon);
    g_file_info_set_name (info, id);
    g_file_info_set_display_name (info, title);
    g_file_info_set_file_type (info, G_FILE_TYPE_DIRECTORY);
    g_file_info_set_content_type (info, "inode/directory");
    g_file_info_set_icon (info, image);
    if (target) g_file_info_set_attribute_string (info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI, target);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_WRITE, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_RENAME, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_DELETE, FALSE);
    g_file_info_set_attribute_boolean (info, G_FILE_ATTRIBUTE_ACCESS_CAN_TRASH, FALSE);
    return info;
}

GFileInfo *
nemo_network_file_info (GFile *directory, const char *name)
{
    if (!g_file_has_parent (directory, NULL)) {
        if (!name) return entry ("/", _("Network"), "network-workgroup", NULL);
        NemoNetworkDevice *device = g_hash_table_lookup (nemo_network_devices (), name);
        if (!device) {
            GFileInfo *folder = g_hash_table_lookup (nemo_network_folders (), name);
            return folder ? g_file_info_dup (folder) : NULL;
        }
        NemoNetworkService *only = device->services->len == 1 ? g_ptr_array_index (device->services, 0) : NULL;
        GFileInfo *info = entry (name, device->name, device->icon, only ? only->uri : NULL);
        if (device->seen) g_file_info_set_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_MODIFIED, device->seen);
        if (device->stale || device->source == NETWORK_MOUNTED || device->failed) {
            const char *symbol = device->failed ? "network-error-symbolic" :
                                 device->stale ? "network-offline-symbolic" : "emblem-ok-symbolic";
            g_autoptr(GIcon) badge = g_themed_icon_new (symbol);
            g_autoptr(GEmblem) emblem = g_emblem_new (badge);
            g_autoptr(GIcon) image = g_emblemed_icon_new (g_file_info_get_icon (info), emblem);
            g_file_info_set_icon (info, image);
        }
        return info;
    }
    g_autofree char *id = g_file_get_basename (directory);
    NemoNetworkDevice *device = g_hash_table_lookup (nemo_network_devices (), id);
    if (!device) return NULL;
    if (!name) return entry (id, device->name, device->icon, NULL);
    for (guint i = 0; i < device->services->len; i++) {
        NemoNetworkService *s = g_ptr_array_index (device->services, i);
        g_autofree char *hash = g_compute_checksum_for_string (G_CHECKSUM_SHA256, s->uri, -1);
        if (g_str_equal (hash, name)) {
            g_autofree char *title = g_strdup_printf ("%s · %s", s->label, s->uri);
            return entry (hash, title, "folder-remote", s->uri);
        }
    }
    return NULL;
}

GList *
nemo_network_file_list (GFile *directory)
{
    GList *infos = NULL;
    if (!g_file_has_parent (directory, NULL)) {
        GHashTableIter iter;
        gpointer id;
        g_hash_table_iter_init (&iter, nemo_network_devices ());
        while (g_hash_table_iter_next (&iter, &id, NULL))
            infos = g_list_prepend (infos, nemo_network_file_info (directory, id));
        g_hash_table_iter_init (&iter, nemo_network_folders ());
        gpointer info;
        while (g_hash_table_iter_next (&iter, NULL, &info))
            infos = g_list_prepend (infos, g_file_info_dup (info));
    } else {
        g_autofree char *id = g_file_get_basename (directory);
        NemoNetworkDevice *device = g_hash_table_lookup (nemo_network_devices (), id);
        for (guint i = 0; device && i < device->services->len; i++) {
            NemoNetworkService *s = g_ptr_array_index (device->services, i);
            g_autofree char *hash = g_compute_checksum_for_string (G_CHECKSUM_SHA256, s->uri, -1);
            infos = g_list_prepend (infos, nemo_network_file_info (directory, hash));
        }
    }
    return infos;
}

static void
notify_directory (const char *uri)
{
    g_autoptr(GFile) location = g_file_new_for_uri (uri);
    NemoDirectory *dir = nemo_directory_get_existing (location);
    if (dir) {
        if (nemo_directory_is_file_list_monitored (dir)) nemo_directory_force_reload_internal (dir, 0);
        nemo_directory_unref (dir);
    }
}

static gboolean
publish_changes (gpointer unused)
{
    update_id = 0;
    notify_directory (NEMO_NETWORK_URI);
    GHashTableIter iter;
    gpointer id;
    g_hash_table_iter_init (&iter, nemo_network_devices ());
    while (g_hash_table_iter_next (&iter, &id, NULL)) {
        g_autofree char *uri = g_strconcat (NEMO_NETWORK_URI, id, NULL);
        notify_directory (uri);
    }
    g_signal_emit_by_name (nemo_network_get (), "devices-changed");
    return G_SOURCE_REMOVE;
}

void
nemo_network_changed (void)
{
    if (!update_id) update_id = g_timeout_add (100, publish_changes, NULL);
}

void
nemo_network_forget (void)
{
    g_hash_table_remove_all (nemo_network_folders ());
    GHashTable *table = nemo_network_devices ();
    GList *ids = g_hash_table_get_keys (table);
    for (GList *l = ids; l; l = l->next) {
        g_autofree char *uri = g_strconcat (NEMO_NETWORK_URI, l->data, NULL);
        g_hash_table_remove (table, l->data);
        notify_directory (uri);
    }
    g_list_free (ids);
    nemo_network_changed ();
}

/* A connection failure is a transient hint. A new announcement clears it.
 * Never mark a multi-service device offline because one protocol failed. */
void
nemo_network_connection_error (GFile *location, const GError *error)
{
    if (!devices || (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_HOST_UNREACHABLE) &&
        !g_error_matches (error, G_IO_ERROR, G_IO_ERROR_NETWORK_UNREACHABLE) &&
        !g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CONNECTION_REFUSED) &&
        !g_error_matches (error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT))) return;
    GHashTableIter iter;
    gpointer value;
    g_hash_table_iter_init (&iter, devices);
    while (g_hash_table_iter_next (&iter, NULL, &value)) {
        NemoNetworkDevice *device = value;
        if (device->services->len != 1 || device->source == NETWORK_MOUNTED) continue;
        NemoNetworkService *service = g_ptr_array_index (device->services, 0);
        g_autoptr(GFile) target = g_file_new_for_uri (service->uri);
        if (g_file_equal (target, location)) {
            device->failed = TRUE;
            nemo_network_changed ();
        }
    }
}
