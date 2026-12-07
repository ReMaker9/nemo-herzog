/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <libnemo-private/nemo-network.h>

static const char * const schemes[] = {
    "network", "smb", "dns-sd", "wsdd", "ftp", "ftps", "sftp", "dav", "davs", "nfs", NULL
};

static void
test_support (void)
{
    NemoNetworkReport report;
    nemo_network_evaluate (&report, schemes, TRUE, FALSE, TRUE, TRUE, TRUE, NET_AVAILABLE);
    g_assert_cmpint (report.state[NET_CLASSIC], ==, NET_DISABLED);
    g_assert_cmpint (report.state[NET_SMB], ==, NET_AVAILABLE);
    g_assert_cmpuint (nemo_network_warnings (&report), ==, 0);
    nemo_network_evaluate (&report, schemes, TRUE, TRUE, TRUE, FALSE, TRUE, NET_AVAILABLE);
    g_assert_cmpint (report.state[NET_CLASSIC], ==, NET_AVAILABLE);
    g_assert_cmpint (report.state[NET_WSD], ==, NET_MISSING);
    g_assert_cmpuint (nemo_network_warnings (&report), !=, 0);
    nemo_network_evaluate (&report, schemes, TRUE, FALSE, FALSE, FALSE, FALSE, NET_MISSING);
    g_assert_cmpuint (nemo_network_warnings (&report), ==, 0);
    g_assert_cmpint (report.state[NET_DNS_SD], ==, NET_DISABLED);
}

static void
test_outages (void)
{
    NemoNetworkReport report;
    const NemoNetworkStatus outages[] = { NET_MISSING, NET_UNREACHABLE };
    for (guint i = 0; i < G_N_ELEMENTS (outages); i++) {
        NemoNetworkStatus state = outages[i];
        nemo_network_evaluate (&report, schemes, TRUE, TRUE, TRUE, TRUE, TRUE, state);
        g_assert_cmpint (report.state[NET_DNS_SD], ==, state);
        g_assert_cmpuint (nemo_network_warnings (&report), !=, 0);
    }
    nemo_network_evaluate (&report, schemes + 2, TRUE, FALSE, TRUE, TRUE, TRUE, NET_AVAILABLE);
    g_assert_cmpint (report.state[NET_CLASSIC], ==, NET_UNSUPPORTED);
    g_assert_cmpint (report.state[NET_BROWSER], ==, NET_UNSUPPORTED);
    g_assert_cmpint (report.state[NET_SMB], ==, NET_UNSUPPORTED);
    nemo_network_evaluate (&report, schemes, FALSE, TRUE, TRUE, FALSE, TRUE, NET_UNKNOWN);
    g_assert_cmpint (report.state[NET_CONNECTION], ==, NET_UNREACHABLE);
    g_assert_cmpuint (nemo_network_warnings (&report), ==, 0);
}

static void
test_services (void)
{
    g_assert_null (nemo_network_add_service ("file:///etc", "Invalid", NULL, NETWORK_ADVERTISED));
    g_assert_null (nemo_network_add_service ("ftp://a:secret@nas/", "Invalid", NULL, NETWORK_SAVED));
    NemoNetworkDevice *one = nemo_network_add_service ("smb://nas.local/", "Office", NULL, NETWORK_ADVERTISED);
    g_assert_nonnull (one);
    g_assert_true (one == nemo_network_add_service ("ftp://nas.local/", "Storage", NULL, NETWORK_ADVERTISED));
    nemo_network_add_service ("smb://nas.local/", "Office", NULL, NETWORK_ADVERTISED);
    g_assert_cmpuint (one->services->len, ==, 2);
    g_assert_true (one != nemo_network_add_service ("smb://other.local/", "Office", NULL, NETWORK_ADVERTISED));
    NemoNetworkDevice *guess = nemo_network_add_service ("sftp://192.168.0.10/", "Test", NULL, NETWORK_PROBE);
    g_assert_cmpint (guess->source, ==, NETWORK_PROBE);
    g_assert_true (guess != nemo_network_add_service ("smb://192.168.0.10/", "Other", NULL, NETWORK_ADVERTISED));
    g_assert_cmpuint (g_hash_table_size (nemo_network_devices ()), ==, 4);

    NemoNetworkDevice *ssh = nemo_network_add_service ("ssh://server.local/", "Server", NULL, NETWORK_ADVERTISED);
    g_assert_nonnull (ssh);
    NemoNetworkService *service = g_ptr_array_index (ssh->services, 0);
    g_assert_cmpint (service->source, ==, NETWORK_PROBE);
    g_assert_null (nemo_network_add_service ("http://server.local/", "Server", NULL, NETWORK_ADVERTISED));
    g_hash_table_remove_all (nemo_network_devices ());
}

static void
test_ranges (void)
{
    NemoNetworkRange range = { 0 };
    g_assert_true (nemo_network_range_init (&range, "192.168.55.4", 24));
    g_assert_true (nemo_network_range_init (&range, "172.31.1.5", 30));
    g_assert_true (nemo_network_range_init (&range, "10.0.0.1", 25));
    g_assert_false (nemo_network_range_init (&range, "10.0.0.1", 8));
    g_assert_false (nemo_network_range_init (&range, "172.32.1.1", 24));
    g_assert_false (nemo_network_range_init (&range, "192.168.1.255", 24));
    g_assert_false (nemo_network_range_init (&range, "192.168.1.0", 24));
    g_assert_false (nemo_network_range_init (&range, "127.0.0.1", 24));
    g_assert_false (nemo_network_range_init (&range, "203.0.113.1", 24));
    g_assert_false (nemo_network_range_init (&range, "::1", 24));
}

static void
test_status_and_targets (void)
{
    g_assert_cmpuint (g_hash_table_size (nemo_network_devices ()), ==, 0);
    NemoNetworkDevice *saved = nemo_network_add_service ("smb://nas.local/", "NAS", NULL, NETWORK_SAVED);
    g_assert_cmpint (saved->source, ==, NETWORK_SAVED);
    g_assert_cmpint (saved->seen, ==, 0);
    g_autoptr(GFile) root = g_file_new_for_uri (NEMO_NETWORK_URI);
    g_autoptr(GFileInfo) single = nemo_network_file_info (root, saved->id);
    g_assert_cmpstr (g_file_info_get_attribute_string (single, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI), ==, "smb://nas.local/");
    g_assert_false (g_file_info_get_attribute_boolean (single, G_FILE_ATTRIBUTE_ACCESS_CAN_DELETE));
    g_autoptr(GFile) location = g_file_new_for_uri ("smb://nas.local/");
    g_autoptr(GError) error = g_error_new_literal (G_IO_ERROR, G_IO_ERROR_TIMED_OUT, "timeout");
    nemo_network_connection_error (location, error);
    g_assert_true (saved->failed);
    nemo_network_add_service ("smb://nas.local/", "NAS", NULL, NETWORK_ADVERTISED);
    g_assert_false (saved->failed);
    nemo_network_add_service ("sftp://nas.local/", "NAS", NULL, NETWORK_ADVERTISED);
    nemo_network_connection_error (location, error);
    g_assert_false (saved->failed);
    g_autoptr(GFileInfo) multi = nemo_network_file_info (root, saved->id);
    g_assert_false (g_file_info_has_attribute (multi, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI));
    g_autoptr(GFile) device = g_file_get_child (root, saved->id);
    GList *services = nemo_network_file_list (device);
    g_assert_cmpuint (g_list_length (services), ==, 2);
    g_list_free_full (services, g_object_unref);
    nemo_network_add_service ("smb://nas.local/", "NAS", NULL, NETWORK_MOUNTED);
    g_assert_cmpint (saved->source, ==, NETWORK_MOUNTED);
    g_assert_cmpuint (saved->services->len, ==, 2);
    g_hash_table_remove_all (nemo_network_devices ());
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/network/support", test_support);
    g_test_add_func ("/network/outages", test_outages);
    g_test_add_func ("/network/services", test_services);
    g_test_add_func ("/network/ranges", test_ranges);
    g_test_add_func ("/network/status-and-targets", test_status_and_targets);
    return g_test_run ();
}
