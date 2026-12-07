/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-network-ui.h"
#include "nemo-bookmark-list.h"
#include <libnemo-private/nemo-global-preferences.h>
#include <libnemo-private/nemo-network.h>
#include <glib/gi18n.h>

static const char * const features[] = {
    N_("Network connection"), N_("Network browsing"), N_("Windows file sharing"),
    N_("Classic Windows browsing"), N_("Windows device discovery"), N_("Local service discovery"),
    N_("FTP connections"), N_("FTPS connections"), N_("SFTP connections"),
    N_("WebDAV"), N_("Secure WebDAV"), N_("NFS connections")
};

static const char * const states[] = {
    N_("Unknown status"), N_("Available"), N_("Limited"), N_("Not installed"),
    N_("Disabled"), N_("Unreachable"), N_("Not supported")
};

static const char *
explanation (int feature, NemoNetworkStatus state)
{
    if (state == NET_AVAILABLE) return NULL;
    if (state == NET_UNKNOWN)
        return _("The check could not be completed. Check your desktop session and try again.");
    if (feature == NET_CONNECTION)
        return _("No network connection was reported. Check your cable or Wi-Fi. Local connections may still work.");
    if (feature == NET_CLASSIC && state == NET_DISABLED)
        return _("You can still open shares by address. Enabling browsing lists SMB devices under Network without enabling SMB1.");
    if (state == NET_DISABLED)
        return _("Automatic display is disabled in the desktop settings. Use a known address or review your discovery settings.");
    if (state == NET_UNSUPPORTED)
        return _("This connection method is unavailable in GIO. Check the corresponding GVfs backend in your software manager.");
    if (feature == NET_WSD)
        return state == NET_MISSING
            ? _("The wsdd helper was not found. Some Windows computers may be missing. Install wsdd or enter a known share address.")
            : _("Windows discovery did not respond. Check the GVfs WSDD backend and wsdd, or enter a known share address.");
    if (feature == NET_DNS_SD)
        return state == NET_MISSING
            ? _("Avahi was not found. Install the Avahi service to discover local file services using mDNS and DNS-SD.")
            : _("Local service announcements may be missing. Check whether Avahi is available on the system bus.");
    return _("Check the GVfs network service and try again.");
}

static GtkWidget *
wrap_label (const char *text, int width)
{
    GtkWidget *label = gtk_label_new (text);
    gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
    gtk_label_set_max_width_chars (GTK_LABEL (label), width);
    gtk_label_set_xalign (GTK_LABEL (label), 0);
    return label;
}

/* Only locally defined package identifiers may reach the system installer. */
static const char *
missing_package (const NemoNetworkReport *report)
{
    if (report->state[NET_WSD] == NET_MISSING) return "wsdd";
    if (report->state[NET_DNS_SD] == NET_MISSING) return "avahi-daemon";
    return NULL;
}

static void
classic_clicked (GtkWidget *button, GtkWindow *parent)
{
    gboolean enable = nemo_network_report ()->state[NET_CLASSIC] == NET_DISABLED;
    if (nemo_network_set_classic_browsing (enable)) {
        gtk_widget_set_sensitive (button, FALSE);
        return;
    }

    GtkWidget *message = gtk_message_dialog_new (parent, GTK_DIALOG_DESTROY_WITH_PARENT,
        GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, _("Could not change the Windows browsing setting for your account."));
    g_signal_connect (message, "response", G_CALLBACK (gtk_widget_destroy), NULL);
    gtk_widget_show (message);
}

static void
render_report (NemoNetwork *network, GtkWidget *dialog)
{
    GtkGrid *grid = g_object_get_data (G_OBJECT (dialog), "grid");
    const NemoNetworkReport *report = nemo_network_report ();
    gboolean issues_only = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (dialog), "issues"));
    gtk_container_foreach (GTK_CONTAINER (grid), (GtkCallback) gtk_widget_destroy, NULL);
    int row = 0;
    for (int i = 0; i < NET_N_FEATURES; i++) {
        NemoNetworkStatus status = report->state[i];
        if (issues_only && status == NET_AVAILABLE) continue;
        const char *icon = status == NET_AVAILABLE ? "emblem-ok-symbolic" :
                           status == NET_DISABLED || status == NET_UNKNOWN
                           ? "dialog-information-symbolic" : "dialog-warning-symbolic";
        gtk_grid_attach (grid, gtk_image_new_from_icon_name (icon, GTK_ICON_SIZE_MENU), 0, row, 1, 1);
        GtkWidget *label = wrap_label (_(features[i]), 32);
        gtk_widget_set_hexpand (label, TRUE);
        gtk_grid_attach (grid, label, 1, row, 1, 1);
        gtk_grid_attach (grid, wrap_label (_(states[status]), 24), 2, row, 1, 1);
        if (i == NET_CLASSIC && (status == NET_DISABLED || status == NET_AVAILABLE) &&
            nemo_network_classic_writable ()) {
            GtkWidget *button = gtk_button_new_with_label (status == NET_DISABLED ? _("Enable") : _("Disable"));
            gtk_widget_set_tooltip_text (button, _("This desktop setting applies to all applications using GVfs in your account."));
            g_signal_connect (button, "clicked", G_CALLBACK (classic_clicked), dialog);
            gtk_grid_attach (grid, button, 3, row, 1, 1);
        }
        row++;
        const char *text = explanation (i, status);
        if (text) {
            label = wrap_label (text, 62);
            gtk_style_context_add_class (gtk_widget_get_style_context (label), "dim-label");
            gtk_grid_attach (grid, label, 1, row++, 3, 1);
        }
    }
    if (row == 0) gtk_grid_attach (grid, wrap_label (_("All checks passed."), 60), 0, 0, 3, 1);
    gtk_widget_show_all (GTK_WIDGET (grid));
    gtk_widget_set_visible (gtk_dialog_get_widget_for_response (GTK_DIALOG (dialog), 2),
                            missing_package (report) != NULL);
}

static gboolean
recheck_installation (gpointer data)
{
    if (!missing_package (nemo_network_report ())) return G_SOURCE_REMOVE;
    nemo_network_check (TRUE);
    return G_SOURCE_REMOVE;
}

static gboolean
installer_returned (GtkWidget *window, GdkEventFocus *event, gpointer data)
{
    g_signal_handlers_disconnect_by_func (window, installer_returned, NULL);
    nemo_network_check (TRUE);
    return GDK_EVENT_PROPAGATE;
}

gboolean
nemo_offer_component (GtkWindow *parent, const char *package, const char *reason, const char *fallback)
{
    g_autoptr(GAppInfo) installer = g_app_info_get_default_for_uri_scheme ("apt");
    GtkWidget *prompt = gtk_message_dialog_new (parent, GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, _("Install the system component “%s”?"), package);
    gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (prompt), "%s\n\n%s",
        reason, installer
        ? _("Your software manager will ask for confirmation. Use only trusted system repositories. If the component is still unavailable after installation, check again or sign out and back in.")
        : fallback ? fallback : _("Find this component in your system software manager, install it from a trusted repository and check again."));
    gtk_dialog_add_button (GTK_DIALOG (prompt), _("_Cancel"), GTK_RESPONSE_CANCEL);
    if (installer) gtk_dialog_add_button (GTK_DIALOG (prompt), _("Open Software Manager"), GTK_RESPONSE_ACCEPT);
    gtk_dialog_set_default_response (GTK_DIALOG (prompt), GTK_RESPONSE_CANCEL);
    int response = gtk_dialog_run (GTK_DIALOG (prompt));
    gtk_widget_destroy (prompt);
    if (response != GTK_RESPONSE_ACCEPT || !installer) return FALSE;

    g_autofree char *uri = g_strconcat ("apt:", package, NULL);
    GList uris = { uri, NULL, NULL };
    g_autoptr(GError) error = NULL;
    if (!g_app_info_launch_uris (installer, &uris, NULL, &error)) {
        GtkWidget *msg = gtk_message_dialog_new (parent, GTK_DIALOG_DESTROY_WITH_PARENT,
            GTK_MESSAGE_INFO, GTK_BUTTONS_CLOSE, _("Install “%s” in your system software manager and check again."), package);
        gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (msg), "%s", error->message);
        g_signal_connect (msg, "response", G_CALLBACK (gtk_widget_destroy), NULL);
        gtk_widget_show (msg);
        return FALSE;
    }
    return TRUE;
}

static void
install_component (GtkWindow *parent)
{
    const NemoNetworkReport *report = nemo_network_report ();
    const char *package = missing_package (report);
    if (!package) return;

    int feature = report->state[NET_WSD] == NET_MISSING ? NET_WSD : NET_DNS_SD;
    if (!nemo_offer_component (parent, package, explanation (feature, NET_MISSING), NULL)) return;
    /* URI handlers have no completion signal. Only recheck after an explicit hand-off. */
    g_signal_connect (parent, "focus-in-event", G_CALLBACK (installer_returned), NULL);
    g_timeout_add_seconds (10, recheck_installation, NULL);
    g_timeout_add_seconds (40, recheck_installation, NULL);
    g_timeout_add_seconds (100, recheck_installation, NULL);
}

static void
support_response (GtkDialog *dialog, int response, gpointer data)
{
    if (response == 1) {
        nemo_network_check (TRUE);
    } else if (response == 2) {
        install_component (GTK_WINDOW (dialog));
    } else {
        gtk_widget_destroy (GTK_WIDGET (dialog));
    }
}

static void
show_report (GtkWindow *parent, gboolean issues)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons (_("Network Support"), parent,
        GTK_DIALOG_DESTROY_WITH_PARENT, _("Check Again"), 1, _("Install Component…"), 2,
        _("_Close"), GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_default_size (GTK_WINDOW (dialog), 640, 590);
    GtkWidget *title = gtk_label_new (NULL);
    g_autofree char *heading = g_markup_printf_escaped ("<b>%s</b>", _("Network Support"));
    gtk_label_set_markup (GTK_LABEL (title), heading);
    gtk_label_set_xalign (GTK_LABEL (title), 0);
    gtk_widget_set_margin_start (title, 16);
    gtk_widget_set_margin_top (title, 12);
    gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))), title, FALSE, FALSE, 0);
    GtkWidget *scroll = gtk_scrolled_window_new (NULL, NULL);
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *grid = gtk_grid_new ();
    gtk_grid_set_row_spacing (GTK_GRID (grid), 9);
    gtk_grid_set_column_spacing (GTK_GRID (grid), 14);
    gtk_container_set_border_width (GTK_CONTAINER (grid), 16);
    gtk_container_add (GTK_CONTAINER (scroll), grid);
    gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))), scroll, TRUE, TRUE, 0);
    g_object_set_data (G_OBJECT (dialog), "grid", grid);
    g_object_set_data (G_OBJECT (dialog), "issues", GINT_TO_POINTER (issues));
    g_signal_connect (dialog, "response", G_CALLBACK (support_response), NULL);
    g_signal_connect_object (nemo_network_get (), "support-changed", G_CALLBACK (render_report), dialog, 0);
    gtk_widget_show_all (dialog);
    render_report (nemo_network_get (), dialog);
    nemo_network_check (FALSE);
}

void
nemo_network_show_support (GtkWindow *parent)
{
    show_report (parent, FALSE);
}

static void
support_clicked (GtkWidget *button, gpointer data)
{
    show_report (GTK_WINDOW (gtk_widget_get_toplevel (button)), GPOINTER_TO_INT (data));
}

static guint dismissed;

static void
update_notice (GtkWidget *bar)
{
    const NemoNetworkReport *report = nemo_network_report ();
    guint warnings = nemo_network_warnings (report);
    if (warnings != dismissed) dismissed = 0;
    gtk_widget_set_visible (bar, warnings && warnings != dismissed &&
        g_settings_get_boolean (nemo_preferences, "network-notices") &&
        g_settings_get_boolean (nemo_preferences, "network-discovery"));
    GtkWidget *button = g_object_get_data (G_OBJECT (bar), "install");
    gtk_widget_set_visible (button, missing_package (report) != NULL);
}

static void
notice_response (GtkInfoBar *bar, int response, gpointer data)
{
    GtkWindow *parent = GTK_WINDOW (gtk_widget_get_toplevel (GTK_WIDGET (bar)));
    if (response == 1) nemo_network_show_support (parent);
    else if (response == 2) install_component (parent);
    else {
        dismissed = nemo_network_warnings (nemo_network_report ());
        gtk_widget_hide (GTK_WIDGET (bar));
    }
}

static void
set_trust (const char *id, const char *label)
{
    g_auto(GStrv) old = g_settings_get_strv (nemo_preferences, "network-trusted");
    g_autoptr(GPtrArray) entries = g_ptr_array_new ();
    g_autofree char *entry = label ? g_strdup_printf ("%s|%s", id, label) : NULL;
    for (int i = 0; old[i]; i++) {
        if (!g_str_has_prefix (old[i], id)) g_ptr_array_add (entries, old[i]);
    }
    if (entry) g_ptr_array_add (entries, entry);
    g_ptr_array_add (entries, NULL);
    g_settings_set_strv (nemo_preferences, "network-trusted",
                          (const char * const *) entries->pdata);
}

static void
forget_clicked (GtkWidget *button, GtkWidget *row)
{
    set_trust (g_object_get_data (G_OBJECT (row), "id"), NULL);
    gtk_widget_destroy (row);
}

static void
manage_trust (GtkWidget *button, gpointer data)
{
    GtkWindow *parent = GTK_WINDOW (gtk_widget_get_toplevel (button));
    GtkWidget *dialog = gtk_dialog_new_with_buttons (_("Trusted Networks"), parent,
        GTK_DIALOG_DESTROY_WITH_PARENT, _("_Close"), GTK_RESPONSE_CLOSE, NULL);
    GtkWidget *box = gtk_dialog_get_content_area (GTK_DIALOG (dialog));
    gtk_container_set_border_width (GTK_CONTAINER (box), 16);
    gtk_box_set_spacing (GTK_BOX (box), 10);
    g_auto(GStrv) saved = g_settings_get_strv (nemo_preferences, "network-trusted");
    gtk_container_add (GTK_CONTAINER (box), wrap_label (
        _("Use Extended Search in Network to remember a trusted connection. Removing it stops automatic checks."), 50));
    for (int i = 0; saved[i]; i++) {
        g_auto(GStrv) parts = g_strsplit (saved[i], "|", 2);
        if (!parts[1]) continue;
        GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
        g_object_set_data_full (G_OBJECT (row), "id", g_strdup (parts[0]), g_free);
        gtk_box_pack_start (GTK_BOX (row), gtk_label_new (parts[1]), TRUE, TRUE, 0);
        GtkWidget *remove = gtk_button_new_with_label (_("Forget"));
        g_signal_connect (remove, "clicked", G_CALLBACK (forget_clicked), row);
        gtk_container_add (GTK_CONTAINER (row), remove);
        gtk_container_add (GTK_CONTAINER (box), row);
    }
    g_signal_connect (dialog, "response", G_CALLBACK (gtk_widget_destroy), NULL);
    gtk_widget_show_all (dialog);
}

static void
ranges_ready (GObject *source, GAsyncResult *result, gpointer data)
{
    g_autoptr(GtkWidget) dialog = data;
    g_autoptr(GPtrArray) ranges = g_task_propagate_pointer (G_TASK (result), NULL);
    if (!ranges) return;
    GtkWidget *combo = g_object_get_data (G_OBJECT (dialog), "combo");
    GtkWidget *hint = g_object_get_data (G_OBJECT (dialog), "hint");
    for (guint i = 0; i < ranges->len; i++) {
        NemoNetworkRange *range = g_ptr_array_index (ranges, i);
        gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (combo), range->label);
    }
    gtk_label_set_text (GTK_LABEL (hint), ranges->len ? _("Choose your trusted local network.") :
        _("No suitable network found. A physical Wi-Fi or Ethernet connection with a small private IPv4 subnet and a recognizable network is required."));
    gtk_widget_set_visible (combo, ranges->len > 0);
    g_object_set_data_full (G_OBJECT (dialog), "ranges", g_steal_pointer (&ranges), (GDestroyNotify) g_ptr_array_unref);
}

static void
range_selected (GtkComboBox *combo, GtkDialog *dialog)
{
    gtk_dialog_set_response_sensitive (dialog, GTK_RESPONSE_ACCEPT, gtk_combo_box_get_active (combo) >= 0);
}

static void
search_response (GtkDialog *dialog, gint response, gpointer data)
{
    GCancellable *cancel = g_object_get_data (G_OBJECT (dialog), "cancel");
    g_cancellable_cancel (cancel);
    if (response == GTK_RESPONSE_ACCEPT) {
        GPtrArray *ranges = g_object_get_data (G_OBJECT (dialog), "ranges");
        GtkComboBox *combo = g_object_get_data (G_OBJECT (dialog), "combo");
        int index = gtk_combo_box_get_active (combo);
        if (ranges && index >= 0 && index < ranges->len) {
            NemoNetworkRange *range = g_ptr_array_index (ranges, index);
            GtkToggleButton *remember = g_object_get_data (G_OBJECT (dialog), "remember");
            if (gtk_toggle_button_get_active (remember)) {
                set_trust (range->id, range->label);
                g_settings_set_boolean (nemo_preferences, "network-extended", TRUE);
            }
            nemo_network_scan (range);
        }
    }
    gtk_widget_destroy (GTK_WIDGET (dialog));
}

void
nemo_network_extended_dialog (GtkWindow *parent)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons (_("Extended Search"), parent,
        GTK_DIALOG_DESTROY_WITH_PARENT | GTK_DIALOG_MODAL, _("_Cancel"), GTK_RESPONSE_CANCEL,
        _("Search This Network"), GTK_RESPONSE_ACCEPT, NULL);
    GtkWidget *box = gtk_dialog_get_content_area (GTK_DIALOG (dialog));
    gtk_container_set_border_width (GTK_CONTAINER (box), 16);
    gtk_box_set_spacing (GTK_BOX (box), 12);
    gtk_container_add (GTK_CONTAINER (box), wrap_label (
        _("Find devices that do not announce their file services. Nemo briefly checks common file service ports without signing in. Only search networks you own or explicitly trust."), 52));
    GtkWidget *hint = wrap_label (_("Checking local connections…"), 52);
    GtkWidget *combo = gtk_combo_box_text_new ();
    GtkWidget *remember = gtk_check_button_new_with_label (_("Remember this network and search it automatically"));
    gtk_container_add (GTK_CONTAINER (box), hint);
    gtk_container_add (GTK_CONTAINER (box), combo);
    gtk_container_add (GTK_CONTAINER (box), remember);
    GCancellable *cancel = g_cancellable_new ();
    g_object_set_data_full (G_OBJECT (dialog), "cancel", cancel, g_object_unref);
    g_object_set_data (G_OBJECT (dialog), "combo", combo);
    g_object_set_data (G_OBJECT (dialog), "hint", hint);
    g_object_set_data (G_OBJECT (dialog), "remember", remember);
    g_signal_connect (combo, "changed", G_CALLBACK (range_selected), dialog);
    g_signal_connect (dialog, "response", G_CALLBACK (search_response), NULL);
    g_signal_connect_swapped (dialog, "destroy", G_CALLBACK (g_cancellable_cancel), cancel);
    gtk_dialog_set_response_sensitive (GTK_DIALOG (dialog), GTK_RESPONSE_ACCEPT, FALSE);
    gtk_widget_show_all (dialog);
    nemo_network_ranges_async (cancel, ranges_ready, g_object_ref (dialog));
}

static void
extended_clicked (GtkWidget *button, gpointer data)
{
    nemo_network_extended_dialog (GTK_WINDOW (gtk_widget_get_toplevel (button)));
}

static void
refresh_clicked (GtkWidget *button, gpointer data)
{
    if (nemo_network_busy ()) nemo_network_cancel ();
    else nemo_network_refresh ();
}

static void
button_text (GtkWidget *button, const char *text, const char *icon)
{
    GtkLabel *label = g_object_get_data (G_OBJECT (button), "caption");
    GtkImage *image = g_object_get_data (G_OBJECT (button), "symbol");
    gtk_label_set_text (label, text);
    gtk_image_set_from_icon_name (image, icon, GTK_ICON_SIZE_MENU);
    gtk_widget_set_tooltip_text (button, text);
    atk_object_set_name (gtk_widget_get_accessible (button), text);
}

static void compact_layout (GtkWidget *box, GtkAllocation *size, GtkWidget *button);

static GtkWidget *
compact_button (GtkWidget *box, const char *text, const char *icon)
{
    GtkWidget *button = gtk_button_new ();
    GtkWidget *content = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget *caption = gtk_label_new (NULL);
    GtkWidget *symbol = gtk_image_new ();
    if (!GTK_IS_INFO_BAR (box)) gtk_label_set_ellipsize (GTK_LABEL (caption), PANGO_ELLIPSIZE_END);
    gtk_widget_set_halign (content, GTK_ALIGN_CENTER);
    gtk_container_add (GTK_CONTAINER (button), content);
    gtk_container_add (GTK_CONTAINER (content), symbol);
    gtk_container_add (GTK_CONTAINER (content), caption);
    g_object_set_data (G_OBJECT (button), "caption", caption);
    g_object_set_data (G_OBJECT (button), "symbol", symbol);
    button_text (button, text, icon);
    g_signal_connect_object (box, "size-allocate", G_CALLBACK (compact_layout), button, 0);
    return button;
}

static gboolean
resize_buttons (gpointer widget)
{
    gtk_widget_queue_resize (widget);
    return G_SOURCE_REMOVE;
}

static void
compact_layout (GtkWidget *box, GtkAllocation *size, GtkWidget *button)
{
    GtkWidget *caption = g_object_get_data (G_OBJECT (button), "caption");
    GtkWidget *symbol = g_object_get_data (G_OBJECT (button), "symbol");
    gboolean compact = size->width < 650;
    if (gtk_widget_get_visible (caption) == !compact && gtk_widget_get_visible (symbol) == compact) return;
    gtk_widget_set_visible (caption, !compact);
    gtk_widget_set_visible (symbol, compact);
    /* GTK ignores resize requests from inside size-allocate. */
    g_idle_add_full (G_PRIORITY_HIGH_IDLE, resize_buttons, g_object_ref (button), g_object_unref);
}

static void
update_toolbar (GtkWidget *toolbar)
{
    GtkLabel *label = g_object_get_data (G_OBJECT (toolbar), "status");
    GtkWidget *button = g_object_get_data (G_OBJECT (toolbar), "refresh");
    gboolean busy = nemo_network_busy ();
    button_text (button, busy ? _("Cancel") : _("Search Again"),
                 busy ? "process-stop-symbolic" : "view-refresh-symbolic");
    guint count = 0, services = 0;
    GHashTableIter iter;
    gpointer value;
    g_hash_table_iter_init (&iter, nemo_network_devices ());
    while (g_hash_table_iter_next (&iter, NULL, &value)) {
        NemoNetworkDevice *device = value;
        if (device->source == NETWORK_SAVED || device->stale || device->failed) continue;
        count++;
        for (guint i = 0; i < device->services->len; i++) {
            NemoNetworkService *s = g_ptr_array_index (device->services, i);
            if (s->source >= NETWORK_ADVERTISED) services++;
        }
    }
    g_autofree char *devices = g_strdup_printf (ngettext ("%u device", "%u devices", count), count);
    g_autofree char *methods = g_strdup_printf (ngettext ("%u file service", "%u file services", services), services);
    g_autofree char *summary = g_strconcat (devices, " · ", methods, NULL);
    const char *text = summary;
    if (busy) text = _("Searching for network devices…");
    else if (!count && !g_settings_get_boolean (nemo_preferences, "network-discovery")) text = _("Automatic discovery is off");
    else if (nemo_network_report ()->state[NET_CONNECTION] == NET_UNREACHABLE) text = _("No network connection");
    else if (nemo_network_failed ()) text = _("Network browsing is unavailable");
    else if (!count) text = _("No devices found");
    gtk_label_set_text (label, text);
    gtk_widget_set_tooltip_text (GTK_WIDGET (label), text);
}

static void
toolbar_destroyed (GtkWidget *widget, gpointer data)
{
    nemo_network_release ();
}

static gboolean
bookmarks_idle (gpointer data)
{
    guint *pending = data;
    *pending = 0;
    nemo_network_rebuild ();
    return G_SOURCE_REMOVE;
}

static void
bookmarks_changed (void)
{
    static guint pending;
    if (!pending) pending = g_idle_add (bookmarks_idle, &pending);
}

static void
add_bookmarks (void)
{
    NemoBookmarkList *bookmarks = nemo_bookmark_list_get_default ();
    for (guint i = 0; i < nemo_bookmark_list_length (bookmarks); i++) {
        NemoBookmark *bookmark = nemo_bookmark_list_item_at (bookmarks, i);
        g_autofree char *uri = nemo_bookmark_get_uri (bookmark);
        nemo_network_add_service (uri, nemo_bookmark_get_name (bookmark), "folder-remote", NETWORK_SAVED);
    }
}

static void
toolbar_setup (GtkWidget *toolbar)
{
    GtkWidget *status = gtk_label_new (NULL);
    gtk_label_set_xalign (GTK_LABEL (status), 0);
    gtk_label_set_ellipsize (GTK_LABEL (status), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start (GTK_BOX (toolbar), status, TRUE, TRUE, 5);
    GtkWidget *refresh = compact_button (toolbar, _("Search Again"), "view-refresh-symbolic");
    GtkWidget *extended = compact_button (toolbar, _("Extended Search"), "system-search-symbolic");
    g_signal_connect (refresh, "clicked", G_CALLBACK (refresh_clicked), NULL);
    g_signal_connect (extended, "clicked", G_CALLBACK (extended_clicked), NULL);
    gtk_box_pack_start (GTK_BOX (toolbar), extended, FALSE, FALSE, 0);
    gtk_box_pack_start (GTK_BOX (toolbar), refresh, FALSE, FALSE, 0);
    g_object_set_data (G_OBJECT (toolbar), "status", status);
    g_object_set_data (G_OBJECT (toolbar), "refresh", refresh);
    g_signal_connect_object (nemo_network_get (), "devices-changed", G_CALLBACK (update_toolbar), toolbar, G_CONNECT_SWAPPED);
    g_signal_connect_object (nemo_network_get (), "support-changed", G_CALLBACK (update_toolbar), toolbar, G_CONNECT_SWAPPED);
    g_signal_connect (toolbar, "destroy", G_CALLBACK (toolbar_destroyed), NULL);
    static gboolean initialized;
    if (!initialized) {
        initialized = TRUE;
        g_signal_connect (nemo_network_get (), "add-bookmarks", G_CALLBACK (add_bookmarks), NULL);
        g_signal_connect (nemo_bookmark_list_get_default (), "changed", G_CALLBACK (bookmarks_changed), NULL);
    }
    nemo_network_acquire ();
    update_toolbar (toolbar);
}


static void
notice_layout (GtkWidget *bar, GtkAllocation *size, GtkLabel *label)
{
    const char *message = size->width < 650 ? _("Discovery is limited") :
        _("Network discovery is limited. Some computers and shared folders may be missing.");
    if (g_strcmp0 (gtk_label_get_text (label), message)) {
        gtk_label_set_text (label, message);
        g_idle_add_full (G_PRIORITY_HIGH_IDLE, resize_buttons, g_object_ref (label), g_object_unref);
    }
}

void
nemo_network_show_bar (NemoWindowSlot *slot)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *toolbar = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_container_set_border_width (GTK_CONTAINER (toolbar), 5);
    gtk_box_pack_start (GTK_BOX (box), toolbar, FALSE, FALSE, 0);
    GtkWidget *button = gtk_button_new_from_icon_name ("dialog-information-symbolic", GTK_ICON_SIZE_MENU);
    gtk_widget_set_tooltip_text (button, _("Check Network Support"));
    g_signal_connect (button, "clicked", G_CALLBACK (support_clicked), NULL);
    gtk_box_pack_end (GTK_BOX (toolbar), button, FALSE, FALSE, 0);

    toolbar_setup (toolbar);
    GtkWidget *bar = gtk_info_bar_new ();
    gtk_info_bar_set_message_type (GTK_INFO_BAR (bar), GTK_MESSAGE_INFO);
    gtk_info_bar_set_show_close_button (GTK_INFO_BAR (bar), TRUE);
    button = compact_button (bar, _("Show Details"), "dialog-information-symbolic");
    gtk_info_bar_add_action_widget (GTK_INFO_BAR (bar), button, 1);
    button = compact_button (bar, _("Installation Options…"), "system-software-install-symbolic");
    gtk_info_bar_add_action_widget (GTK_INFO_BAR (bar), button, 2);
    g_object_set_data (G_OBJECT (bar), "install", button);
    GtkWidget *label = wrap_label (_("Network discovery is limited. Some computers and shared folders may be missing."), 58);
    gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
    gtk_label_set_lines (GTK_LABEL (label), 3);
    g_signal_connect_object (bar, "size-allocate", G_CALLBACK (notice_layout), label, 0);
    gtk_widget_set_tooltip_text (label, gtk_label_get_text (GTK_LABEL (label)));
    gtk_container_add (GTK_CONTAINER (gtk_info_bar_get_content_area (GTK_INFO_BAR (bar))), label);
    gtk_box_pack_start (GTK_BOX (box), bar, FALSE, FALSE, 0);
    g_signal_connect (bar, "response", G_CALLBACK (notice_response), NULL);
    g_signal_connect_object (nemo_network_get (), "support-changed", G_CALLBACK (update_notice), bar, G_CONNECT_SWAPPED);
    g_signal_connect_object (nemo_preferences, "changed::network-notices", G_CALLBACK (update_notice), bar, G_CONNECT_SWAPPED);
    g_signal_connect_object (nemo_preferences, "changed::network-discovery",
                             G_CALLBACK (update_notice), bar, G_CONNECT_SWAPPED);
    nemo_window_slot_add_extra_location_widget (slot, box);
    gtk_widget_show_all (box);
    update_notice (bar);
    nemo_network_check (FALSE);
}

static void
preferences_heading (GtkWidget *box, const char *title)
{
    GtkWidget *heading = gtk_label_new (NULL);
    g_autofree char *markup = g_markup_printf_escaped ("<b>%s</b>", title);
    gtk_label_set_markup (GTK_LABEL (heading), markup);
    gtk_label_set_xalign (GTK_LABEL (heading), 0);
    gtk_widget_set_margin_top (heading, 6);
    gtk_box_pack_start (GTK_BOX (box), heading, FALSE, FALSE, 0);
}

void
nemo_network_add_preferences (GtkStack *stack)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width (GTK_CONTAINER (box), 16);
    static const struct { const char *key; const char *label; } options[] = {
        { "network-discovery", N_("Automatically discover network devices") },
        { "network-notices", N_("Show notices about missing components") },
        { "network-show-ip", N_("Show IP addresses") },
        { "network-show-services", N_("Show available file services") },
        { "network-group-devices", N_("Group devices by type") },
        { "network-sidebar", N_("Show discovered devices in the sidebar") },
        { "network-show-saved", N_("Show saved connections even when offline") },
        { "network-extended", N_("Enable extended search on trusted networks") }
    };
    for (guint i = 0; i < G_N_ELEMENTS (options); i++) {
        if (i == 0 || g_str_equal (options[i].key, "network-extended"))
            preferences_heading (box, i == 0 ? _("General") : _("Extended Search"));
        GtkWidget *toggle = gtk_check_button_new_with_label (_(options[i].label));
        g_settings_bind (nemo_preferences, options[i].key, toggle, "active", G_SETTINGS_BIND_DEFAULT);
        gtk_box_pack_start (GTK_BOX (box), toggle, FALSE, FALSE, 0);
    }
    GtkWidget *manage = gtk_button_new_with_label (_("Manage Trusted Networks…"));
    g_signal_connect (manage, "clicked", G_CALLBACK (manage_trust), NULL);
    gtk_box_pack_start (GTK_BOX (box), manage, FALSE, FALSE, 0);
    preferences_heading (box, _("Diagnostics"));
    GtkWidget *check = gtk_button_new_with_label (_("Check Network Support"));
    g_signal_connect (check, "clicked", G_CALLBACK (support_clicked), NULL);
    gtk_box_pack_start (GTK_BOX (box), check, FALSE, FALSE, 0);
    GtkWidget *missing = gtk_button_new_with_label (_("Show Missing Components"));
    g_signal_connect (missing, "clicked", G_CALLBACK (support_clicked), GINT_TO_POINTER (TRUE));
    gtk_box_pack_start (GTK_BOX (box), missing, FALSE, FALSE, 0);
    gtk_stack_add_titled (stack, box, "network", _("Network"));
    gtk_container_child_set (GTK_CONTAINER (stack), box, "icon-name", "network-workgroup-symbolic", NULL);
    gtk_widget_show_all (box);
}
