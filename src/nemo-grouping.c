/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <config.h>
#include "nemo-grouping.h"

#include <glib/gi18n.h>
#include <langinfo.h>
#include <string.h>

static const char * const mode_names[NEMO_GROUP_N_MODES] = {
    "none", "modified", "created", "type", "size", "initial", "extension"
};

const char *
nemo_group_mode_name (NemoGroupMode mode)
{
    return mode_names[mode];
}

NemoGroupMode
nemo_group_mode_parse (const char *name)
{
    for (int i = 0; i < NEMO_GROUP_N_MODES; i++) {
        if (g_strcmp0 (name, mode_names[i]) == 0) {
            return i;
        }
    }
    return NEMO_GROUP_NONE;
}

static NemoGroupKey
fixed_group (int rank, const char *label)
{
    return (NemoGroupKey) { rank, g_strdup_printf ("#%d", rank), g_strdup (g_dpgettext2 (GETTEXT_PACKAGE, "file group", label)) };
}

void
nemo_group_key_clear (NemoGroupKey *key)
{
    g_free (key->key);
    g_free (key->label);
}

int
nemo_group_week_start (void)
{
#ifdef __GLIBC__
    /* glibc numbers days relative to either a Sunday or a Monday. */
    guint first = (guchar) nl_langinfo (_NL_TIME_FIRST_WEEKDAY)[0];
    guint origin = GPOINTER_TO_UINT (nl_langinfo (_NL_TIME_WEEK_1STDAY));
    if (first >= 1 && first <= 7) {
        return origin == 19971130 ? (first + 5) % 7 + 1 : first;
    }
#endif
    return G_DATE_MONDAY;
}

static gint
julian (int year, int month, int day)
{
    GDate date;
    g_date_clear (&date, 1);
    g_date_set_dmy (&date, day, month, year);
    return g_date_get_julian (&date);
}

void
nemo_group_calendar_init (NemoGroupCalendar *c, GDateTime *now, int first_weekday)
{
    int y, m, d;
    g_date_time_get_ymd (now, &y, &m, &d);
    c->today = julian (y, m, d);
    c->week = c->today - (g_date_time_get_day_of_week (now) + 7 - first_weekday) % 7;
    c->month = julian (y, m, 1);
    c->last_month = m == 1 ? julian (y - 1, 12, 1) : julian (y, m - 1, 1);
    c->year = julian (y, 1, 1);
    c->last_year = julian (y - 1, 1, 1);
}

NemoGroupKey
nemo_group_date (const NemoGroupCalendar *c, GDateTime *date)
{
    static const char *labels[] = {
        NC_("file group", "Today"), NC_("file group", "Yesterday"), NC_("file group", "Earlier this week"), NC_("file group", "Last week"),
        NC_("file group", "Earlier this month"), NC_("file group", "Last month"), NC_("file group", "Earlier this year"),
        NC_("file group", "Last year"), NC_("file group", "Older"), NC_("file group", "Unknown")
    };
    int y, m, d;
    if (date == NULL) {
        return fixed_group (9, labels[9]);
    }
    g_date_time_get_ymd (date, &y, &m, &d);
    gint day = julian (y, m, d);
    if (day > c->today) {
        return fixed_group (9, labels[9]);
    }
    const gint starts[] = { c->today, c->today - 1, c->week, c->week - 7,
                            c->month, c->last_month, c->year, c->last_year };
    for (guint i = 0; i < G_N_ELEMENTS (starts); i++) {
        if (day >= starts[i]) {
            return fixed_group (i, labels[i]);
        }
    }
    return fixed_group (8, labels[8]);
}

NemoGroupKey
nemo_group_size (gboolean directory, goffset size)
{
    static const goffset limits[] = { 0, 10 * 1024, 100 * 1024, 1024 * 1024,
                                      100 * 1024 * 1024, 1024 * 1024 * 1024 };
    static const char *labels[] = {
        NC_("file group", "Empty"), NC_("file group", "Very small"), NC_("file group", "Small"), NC_("file group", "Medium"),
        NC_("file group", "Large"), NC_("file group", "Very large"), NC_("file group", "Huge")
    };
    if (directory) {
        return fixed_group (0, NC_("file group", "Folders"));
    }
    if (size < 0) {
        return fixed_group (8, NC_("file group", "Unknown"));
    }
    guint i = 0;
    while (i < G_N_ELEMENTS (limits) && size > limits[i]) {
        i++;
    }
    return fixed_group (i + 1, labels[i]);
}

static gboolean
matches (const char *mime, const char * const *patterns)
{
    for (int i = 0; patterns[i]; i++) {
        if (strstr (mime, patterns[i])) {
            return TRUE;
        }
    }
    return FALSE;
}

NemoGroupKey
nemo_group_type (gboolean directory, const char *mime)
{
    static const char * const labels[] = {
        NC_("file group", "Folders"), NC_("file group", "Images"), NC_("file group", "Documents"), NC_("file group", "Spreadsheets"),
        NC_("file group", "Presentations"), NC_("file group", "PDF documents"), NC_("file group", "Videos"), NC_("file group", "Music and audio"),
        NC_("file group", "Archives"), NC_("file group", "Applications"), NC_("file group", "Source code and scripts"),
        NC_("file group", "Fonts"), NC_("file group", "Other files")
    };
    static const char * const sheets[] = {
        "spreadsheet", "excel", "tab-separated", "/csv", "x-csv", "calc", NULL
    };
    static const char * const slides[] = { "presentation", "powerpoint", "impress", NULL };
    static const char * const archives[] = {
        "zip", "x-tar", "x-rar", "vnd.rar", "compressed", "archive", "cpio",
        "x-xz", "x-lz", "zstd", "x-7z", "x-arj", "x-iso9660", NULL
    };
    static const char * const code[] = {
        "javascript", "ecmascript", "shellscript", "x-php", "python", "x-csrc", "x-c++", "x-chdr",
        "x-java", "x-ruby", "x-perl", "x-shell", "x-sh", "x-go", "x-rust", "x-sql", "/sql", "x-makefile",
        "x-vue", "x-kotlin", "x-swift", "x-scala", "x-lua", "x-csharp", "x-pascal", "x-asm",
        "x-objc", "x-dart", "x-typescript", "x-cmake", "/json", "/xml", "/html", "/css", "yaml", NULL
    };
    static const char * const programs[] = { "executable", "x-desktop", "x-sharedlib", "x-appimage",
                                              "x-msdos-program", "x-msdownload", "x-deb", "x-rpm", "java-archive", NULL };
    static const char * const docs[] = {
        "msword", "wordprocessingml", "opendocument.text", "/rtf", "epub", "abiword", "postscript", NULL
    };
    int rank;
    if (directory) rank = 0;
    else if (!mime) rank = 12;
    else if (g_str_has_prefix (mime, "image/")) rank = 1;
    else if (g_str_has_prefix (mime, "video/")) rank = 6;
    else if (g_str_has_prefix (mime, "audio/") || g_str_equal (mime, "application/ogg")) rank = 7;
    else if (g_str_equal (mime, "application/pdf")) rank = 5;
    else if (g_str_has_prefix (mime, "font/") || strstr (mime, "/font") || strstr (mime, "x-font") ||
             g_str_equal (mime, "application/vnd.ms-fontobject")) rank = 11;
    else if (matches (mime, sheets)) rank = 3;
    else if (matches (mime, slides)) rank = 4;
    else if (matches (mime, programs) || g_str_equal (mime, "application/vnd.appimage")) rank = 9;
    else if (matches (mime, archives)) rank = 8;
    else if (matches (mime, code)) rank = 10;
    else if (matches (mime, docs) || g_str_has_prefix (mime, "text/") ||
             g_content_type_is_a (mime, "text/plain")) rank = 2;
    else rank = 12;
    return fixed_group (rank, labels[rank]);
}

NemoGroupKey
nemo_group_name (NemoGroupMode mode, const char *name, gboolean directory)
{
    g_autofree char *part = NULL;
    if (mode == NEMO_GROUP_EXTENSION) {
        const char *dot = strrchr (name, '.');
        if (directory || dot == NULL || dot == name || !dot[1]) {
            return fixed_group (1, NC_("file group", "No extension"));
        }
        part = g_strdup (dot + 1);
    } else {
        const char *start = name;
        while (*start == '.') {
            start++;
        }
        gunichar ch = g_utf8_get_char (start);
        if (g_unichar_isdigit (ch)) {
            return fixed_group (1, NC_("file group", "Numbers"));
        }
        if (!g_unichar_isalpha (ch)) {
            return fixed_group (2, NC_("file group", "Special characters"));
        }
        const char *end = g_utf8_next_char (start);
        while (*end && g_unichar_ismark (g_utf8_get_char (end))) {
            end = g_utf8_next_char (end);
        }
        part = g_strndup (start, end - start);
    }
    g_autofree char *folded = g_utf8_casefold (part, -1);
    g_autofree char *key = g_utf8_normalize (folded, -1, G_NORMALIZE_DEFAULT_COMPOSE);
    return (NemoGroupKey) { 0, g_strconcat (".", key, NULL), g_utf8_strup (key, -1) };
}
