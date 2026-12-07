/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <gio/gio.h>

#define NEMO_TYPE_NETWORK (nemo_network_get_type ())
G_DECLARE_FINAL_TYPE (NemoNetwork, nemo_network, NEMO, NETWORK, GObject)

typedef enum {
    NET_CONNECTION, NET_BROWSER, NET_SMB, NET_CLASSIC, NET_WSD, NET_DNS_SD,
    NET_FTP, NET_FTPS, NET_SFTP, NET_DAV, NET_DAVS, NET_NFS, NET_N_FEATURES
} NemoNetworkFeature;

typedef enum {
    NET_UNKNOWN, NET_AVAILABLE, NET_LIMITED, NET_MISSING, NET_DISABLED,
    NET_UNREACHABLE, NET_UNSUPPORTED
} NemoNetworkStatus;

typedef struct {
    NemoNetworkStatus state[NET_N_FEATURES];
} NemoNetworkReport;

NemoNetwork *nemo_network_get (void);
void nemo_network_check (gboolean refresh);
gboolean nemo_network_classic_writable (void);
gboolean nemo_network_set_classic_browsing (gboolean enabled);
const NemoNetworkReport *nemo_network_report (void);
guint nemo_network_warnings (const NemoNetworkReport *report);
void nemo_network_evaluate (NemoNetworkReport *report, const char * const *schemes,
                            gboolean online, gboolean classic, gboolean wsd, gboolean helper,
                            gboolean dns_sd, NemoNetworkStatus avahi);


#define NEMO_NETWORK_URI "network:///"

typedef enum {
    NETWORK_SAVED, NETWORK_PROBE, NETWORK_ADVERTISED, NETWORK_MOUNTED
} NemoNetworkSource;

typedef struct {
    char *uri;
    char *label;
    NemoNetworkSource source;
} NemoNetworkService;

typedef struct {
    char *id;
    char *name;
    char *host;
    char *ip;
    char *icon;
    GPtrArray *services;
    NemoNetworkSource source;
    gint64 seen;
    gboolean stale;
    gboolean failed;
} NemoNetworkDevice;

void nemo_network_device_free (gpointer data);
GHashTable *nemo_network_devices (void);
GHashTable *nemo_network_folders (void);
NemoNetworkDevice *nemo_network_lookup (const char *uri);
NemoNetworkDevice *nemo_network_add_service (const char *uri, const char *name, const char *icon,
                                             NemoNetworkSource source);
const char *nemo_network_status (NemoNetworkDevice *device);
const char *nemo_network_kind (NemoNetworkDevice *device);
char *nemo_network_attribute (NemoNetworkDevice *device, const char *column);
char *nemo_network_description (NemoNetworkDevice *device);
gboolean nemo_network_is_location (GFile *location);
GFileInfo *nemo_network_file_info (GFile *directory, const char *name);
GList *nemo_network_file_list (GFile *directory);
void nemo_network_acquire (void);
void nemo_network_release (void);
void nemo_network_refresh (void);
void nemo_network_cancel (void);
void nemo_network_changed (void);
void nemo_network_connection_error (GFile *location, const GError *error);
gboolean nemo_network_busy (void);
gboolean nemo_network_failed (void);
void nemo_network_forget (void);


typedef struct {
    char *id;
    char *label;
    char *interface;
    guint32 address;
    guint32 mask;
} NemoNetworkRange;

gboolean nemo_network_range_init (NemoNetworkRange *range, const char *address, guint prefix);
void nemo_network_range_free (NemoNetworkRange *range);
void nemo_network_ranges_async (GCancellable *cancel, GAsyncReadyCallback ready, gpointer data);
void nemo_network_scan (NemoNetworkRange *range);
void nemo_network_scan_cancel (void);
gboolean nemo_network_scanning (void);
void nemo_network_scan_trusted (gboolean refresh);
void nemo_network_rebuild (void);
void nemo_network_add_candidates (void);
void nemo_network_clear_candidates (void);
