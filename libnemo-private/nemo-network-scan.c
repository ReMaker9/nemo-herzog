/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-network.h"
#include "nemo-global-preferences.h"
#include <arpa/inet.h>
#include <net/if.h>
#include <stdio.h>
#include <string.h>

#define MAX_PARALLEL 16
#define PROBE_TIMEOUT_MS 180
#define SEARCH_SECONDS 15

static GCancellable *active;
static GPtrArray *candidates;
static char *last_network;
static gint64 last_scan;

static const struct { guint16 port; const char *scheme; } ports[] = {
    { 445, "smb" }, { 22, "sftp" }, { 21, "ftp" }, { 990, "ftpis" }, { 2049, "nfs" }
};

gboolean
nemo_network_range_init (NemoNetworkRange *range, const char *address, guint prefix)
{
    struct in_addr ip;
    if (prefix < 24 || prefix > 30 || inet_pton (AF_INET, address, &ip) != 1) return FALSE;
    guint32 host = ntohl (ip.s_addr);
    if ((host >> 24) != 10 && (host >> 20) != 0xac1 && (host >> 16) != 0xc0a8) return FALSE;
    guint32 mask = G_MAXUINT32 << (32 - prefix);
    if ((host & ~mask) == 0 || (host & ~mask) == ~mask) return FALSE;
    range->address = host;
    range->mask = mask;
    return TRUE;
}

void
nemo_network_range_free (NemoNetworkRange *range)
{
    g_free (range->id);
    g_free (range->label);
    g_free (range->interface);
    g_free (range);
}

static char *
address_string (guint32 host)
{
    struct in_addr addr = { htonl (host) };
    char text[INET_ADDRSTRLEN];
    return g_strdup (inet_ntop (AF_INET, &addr, text, sizeof text));
}

/* A private prefix or an interface name alone cannot identify a trusted LAN.
 * Require an active physical NetworkManager profile and a link fingerprint.
 * On wired networks use an already known gateway neighbour, never solicit one. */
static char *
gateway_mac (const char *iface, const char *gateway)
{
    g_autofree char *arp = NULL;
    if (!gateway || !g_file_get_contents ("/proc/net/arp", &arp, NULL, NULL)) return NULL;
    g_auto(GStrv) lines = g_strsplit (arp, "\n", -1);
    for (int i = 1; lines[i]; i++) {
        char ip[64], mac[32], device[64];
        guint flags;
        if (sscanf (lines[i], "%63s %*s %x %31s %*s %63s", ip, &flags, mac, device) == 4 &&
            (flags & 2) && g_str_equal (ip, gateway) && g_str_equal (iface, device) &&
            !g_str_equal (mac, "00:00:00:00:00:00")) return g_strdup (mac);
    }
    return NULL;
}

#define NM "org.freedesktop.NetworkManager"

static GVariant *
properties (GVariant *objects, const char *path, const char *interface)
{
    if (!path) return NULL;
    g_autoptr(GVariant) object = g_variant_lookup_value (objects, path, G_VARIANT_TYPE ("a{sa{sv}}"));
    return object ? g_variant_lookup_value (object, interface, G_VARIANT_TYPE_VARDICT) : NULL;
}

static GPtrArray *
local_ranges (GCancellable *cancel)
{
    GPtrArray *ranges = g_ptr_array_new_with_free_func ((GDestroyNotify) nemo_network_range_free);
    g_autoptr(GDBusConnection) bus = g_bus_get_sync (G_BUS_TYPE_SYSTEM, cancel, NULL);
    if (!bus) return ranges;
    g_autoptr(GVariant) reply = g_dbus_connection_call_sync (bus, NM, "/org/freedesktop",
        "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", NULL,
        G_VARIANT_TYPE ("(a{oa{sa{sv}}})"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 2000, cancel, NULL);
    if (!reply) return ranges;
    g_autoptr(GVariant) objects = g_variant_get_child_value (reply, 0);
    GVariantIter iter;
    const char *path;
    g_variant_iter_init (&iter, objects);
    while (g_variant_iter_next (&iter, "{&o*}", &path, NULL)) {
        g_autoptr(GVariant) device = properties (objects, path, NM ".Device");
        const char *iface, *connection, *config, *uuid, *address, *ap, *fingerprint = NULL;
        guint32 type, state, prefix;
        if (!device || !g_variant_lookup (device, "DeviceType", "u", &type) || (type != 1 && type != 2) ||
            !g_variant_lookup (device, "State", "u", &state) || state != 100 ||
            !g_variant_lookup (device, "Interface", "&s", &iface) || !if_nametoindex (iface) ||
            !g_variant_lookup (device, "ActiveConnection", "&o", &connection) ||
            !g_variant_lookup (device, "Ip4Config", "&o", &config)) continue;
        g_autofree char *physical = g_build_filename ("/sys/class/net", iface, "device", NULL);
        if (!g_file_test (physical, G_FILE_TEST_EXISTS)) continue;

        g_autoptr(GVariant) profile = properties (objects, connection, NM ".Connection.Active");
        g_autoptr(GVariant) ipv4 = properties (objects, config, NM ".IP4Config");
        if (!profile || !ipv4 || !g_variant_lookup (profile, "Uuid", "&s", &uuid)) continue;
        g_autofree char *link = NULL;
        if (type == 2) {
            g_autoptr(GVariant) wifi = properties (objects, path, NM ".Device.Wireless");
            if (!wifi || !g_variant_lookup (wifi, "ActiveAccessPoint", "&o", &ap)) continue;
            g_autoptr(GVariant) point = properties (objects, ap, NM ".AccessPoint");
            if (!point || !g_variant_lookup (point, "HwAddress", "&s", &fingerprint)) continue;
            link = g_strdup (fingerprint);
        } else {
            const char *gateway;
            if (g_variant_lookup (ipv4, "Gateway", "&s", &gateway)) link = gateway_mac (iface, gateway);
        }
        if (!link || !*link) continue;
        g_autoptr(GVariant) addresses = g_variant_lookup_value (ipv4, "AddressData", G_VARIANT_TYPE ("aa{sv}"));
        if (!addresses || !g_variant_n_children (addresses)) continue;
        g_autoptr(GVariant) first = g_variant_get_child_value (addresses, 0);
        if (!g_variant_lookup (first, "address", "&s", &address) ||
            !g_variant_lookup (first, "prefix", "u", &prefix)) continue;
        NemoNetworkRange range = { 0 };
        if (!nemo_network_range_init (&range, address, prefix)) continue;
        g_autofree char *network = address_string (range.address & range.mask);
        g_autofree char *key = g_strdup_printf ("%s/%s/%s/%s/%u", iface, uuid, link, network, prefix);
        range.id = g_compute_checksum_for_string (G_CHECKSUM_SHA256, key, -1);
        range.label = g_strdup_printf ("%s · %s/%u", iface, network, prefix);
        range.interface = g_strdup (iface);
        NemoNetworkRange *result = g_new (NemoNetworkRange, 1);
        *result = range;
        g_ptr_array_add (ranges, result);
    }
    return ranges;
}

static void
ranges_worker (GTask *task, gpointer source, gpointer data, GCancellable *cancel)
{
    g_task_return_pointer (task, local_ranges (cancel), (GDestroyNotify) g_ptr_array_unref);
}

void
nemo_network_ranges_async (GCancellable *cancel, GAsyncReadyCallback ready, gpointer data)
{
    g_autoptr(GTask) task = g_task_new (NULL, cancel, ready, data);
    g_task_run_in_thread (task, ranges_worker);
}

static GSocket *
connect_local (NemoNetworkRange *range, guint32 target, guint16 port, GCancellable *cancel)
{
    g_autoptr(GSocket) socket = g_socket_new (G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_STREAM,
                                             G_SOCKET_PROTOCOL_TCP, NULL);
    if (!socket || !g_socket_set_option (socket, SOL_SOCKET, SO_DONTROUTE, TRUE, NULL)) return NULL;
#ifdef SO_BINDTODEVICE
    if (setsockopt (g_socket_get_fd (socket), SOL_SOCKET, SO_BINDTODEVICE,
                    range->interface, strlen (range->interface) + 1) != 0) return NULL;
#else
    return NULL;
#endif
    guint32 src = htonl (range->address), dst = htonl (target);
    g_autoptr(GInetAddress) local = g_inet_address_new_from_bytes ((guint8 *) &src, G_SOCKET_FAMILY_IPV4);
    g_autoptr(GInetAddress) peer = g_inet_address_new_from_bytes ((guint8 *) &dst, G_SOCKET_FAMILY_IPV4);
    g_autoptr(GSocketAddress) from = g_inet_socket_address_new (local, 0);
    g_autoptr(GSocketAddress) to = g_inet_socket_address_new (peer, port);
    if (!g_socket_bind (socket, from, FALSE, NULL)) return NULL;
    g_socket_set_blocking (socket, FALSE);
    g_autoptr(GError) error = NULL;
    if (!g_socket_connect (socket, to, cancel, &error) &&
        !g_error_matches (error, G_IO_ERROR, G_IO_ERROR_PENDING)) return NULL;
    return g_steal_pointer (&socket);
}

/* Nonblocking TCP handshakes only. No protocol data, credentials or DNS queries. */
static void
probe_range (GTask *task, gpointer source, gpointer data, GCancellable *cancel)
{
    const char *id = data;
    g_autoptr(GPtrArray) ranges = local_ranges (cancel);
    NemoNetworkRange *range = NULL;
    for (guint i = 0; i < ranges->len; i++) {
        NemoNetworkRange *candidate = g_ptr_array_index (ranges, i);
        if (g_str_equal (id, candidate->id)) range = candidate;
    }
    if (!range) {
        g_task_return_new_error (task, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED, "Network changed");
        return;
    }
    GPtrArray *results = g_ptr_array_new_with_free_func (g_free);
    gint64 deadline = g_get_monotonic_time () + SEARCH_SECONDS * G_TIME_SPAN_SECOND;
    guint32 first = range->address & range->mask;
    guint32 last = first | ~range->mask;
    const guint total = (last - first - 1) * G_N_ELEMENTS (ports);
    GPollFD fds[MAX_PARALLEL + 1];
    gboolean poll_cancel = g_cancellable_make_pollfd (cancel, &fds[MAX_PARALLEL]);
    for (guint n = 0; n < total && !g_cancellable_is_cancelled (cancel) &&
         g_get_monotonic_time () < deadline; n += MAX_PARALLEL) {
        GSocket *sockets[MAX_PARALLEL] = { NULL };
        for (guint j = 0; j < MAX_PARALLEL; j++) {
            guint32 addr = first + 1 + (n + j) / G_N_ELEMENTS (ports);
            guint port = (n + j) % G_N_ELEMENTS (ports);
            if (addr < last && addr != range->address && !g_cancellable_is_cancelled (cancel))
                sockets[j] = connect_local (range, addr, ports[port].port, cancel);
            fds[j] = (GPollFD) { sockets[j] ? g_socket_get_fd (sockets[j]) : -1, G_IO_OUT, 0 };
        }
        gint64 until = g_get_monotonic_time () + PROBE_TIMEOUT_MS * 1000;
        int ms = PROBE_TIMEOUT_MS;
        while (ms > 0 && !g_cancellable_is_cancelled (cancel) &&
               g_poll (fds, MAX_PARALLEL + poll_cancel, ms) > 0) {
            gboolean pending = FALSE;
            for (guint j = 0; j < MAX_PARALLEL; j++) {
                if (fds[j].fd < 0) continue;
                if (!fds[j].revents) { pending = TRUE; continue; }
                if (g_socket_check_connect_result (sockets[j], NULL)) {
                    g_autofree char *ip = address_string (first + 1 + (n + j) / G_N_ELEMENTS (ports));
                    const char *scheme = ports[(n + j) % G_N_ELEMENTS (ports)].scheme;
                    g_ptr_array_add (results, g_strdup_printf ("%s://%s/", scheme, ip));
                }
                fds[j].fd = -1;
            }
            if (!pending) break;
            ms = (until - g_get_monotonic_time ()) / 1000;
        }
        for (guint j = 0; j < MAX_PARALLEL; j++) g_clear_object (&sockets[j]);
    }
    if (poll_cancel) g_cancellable_release_fd (cancel);
    g_task_return_pointer (task, results, (GDestroyNotify) g_ptr_array_unref);
}

void
nemo_network_clear_candidates (void)
{
    g_clear_pointer (&candidates, g_ptr_array_unref);
    g_clear_pointer (&last_network, g_free);
}

void
nemo_network_add_candidates (void)
{
    for (guint i = 0; candidates && i < candidates->len; i++)
        nemo_network_add_service (g_ptr_array_index (candidates, i), NULL, "network-workgroup", NETWORK_PROBE);
}

static void
scan_done (GObject *source, GAsyncResult *result, gpointer data)
{
    if (g_task_get_cancellable (G_TASK (result)) != active) return;
    g_clear_object (&active);
    nemo_network_clear_candidates ();
    candidates = g_task_propagate_pointer (G_TASK (result), NULL);
    if (candidates) {
        last_network = g_strdup (g_task_get_task_data (G_TASK (result)));
        last_scan = g_get_monotonic_time ();
    }
    nemo_network_rebuild ();
}

static void
start_scan (const char *id)
{
    active = g_cancellable_new ();
    g_autoptr(GTask) task = g_task_new (NULL, active, scan_done, NULL);
    g_task_set_task_data (task, g_strdup (id), g_free);
    g_task_run_in_thread (task, probe_range);
    nemo_network_changed ();
}

void
nemo_network_scan (NemoNetworkRange *range)
{
    nemo_network_scan_cancel ();
    start_scan (range->id);
}

static void
trusted_ready (GObject *source, GAsyncResult *result, gpointer data)
{
    if (g_task_get_cancellable (G_TASK (result)) != active) return;
    g_clear_object (&active);
    g_autoptr(GPtrArray) ranges = g_task_propagate_pointer (G_TASK (result), NULL);
    g_auto(GStrv) trusted = g_settings_get_strv (nemo_preferences, "network-trusted");
    for (guint i = 0; ranges && i < ranges->len; i++) {
        NemoNetworkRange *range = g_ptr_array_index (ranges, i);
        g_autofree char *prefix = g_strconcat (range->id, "|", NULL);
        for (int j = 0; trusted[j]; j++) {
            if (g_str_has_prefix (trusted[j], prefix)) {
                /* Revalidate the link even on Back. Only an explicit refresh
                 * should repeat a recently completed search on the same LAN. */
                if (!GPOINTER_TO_INT (data) && g_strcmp0 (last_network, range->id) == 0 &&
                    g_get_monotonic_time () - last_scan < 60 * G_TIME_SPAN_SECOND) {
                    nemo_network_changed ();
                    return;
                }
                start_scan (range->id);
                return;
            }
        }
    }
    nemo_network_clear_candidates ();
    nemo_network_rebuild ();
}

void
nemo_network_scan_trusted (gboolean refresh)
{
    if (active || !g_settings_get_boolean (nemo_preferences, "network-extended") ||
        !g_settings_get_boolean (nemo_preferences, "network-discovery")) return;
    active = g_cancellable_new ();
    nemo_network_ranges_async (active, trusted_ready, GINT_TO_POINTER (refresh));
}

void
nemo_network_scan_cancel (void)
{
    if (active) g_cancellable_cancel (active);
    g_clear_object (&active);
}

gboolean
nemo_network_scanning (void)
{
    return active != NULL;
}
