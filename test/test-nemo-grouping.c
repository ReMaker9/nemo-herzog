/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "src/nemo-grouping.h"

static void
check_rank (NemoGroupKey key, int expected)
{
    g_assert_cmpint (key.rank, ==, expected);
    g_assert_nonnull (key.key);
    g_assert_true (g_utf8_validate (key.label, -1, NULL));
    nemo_group_key_clear (&key);
}

static void
test_dates (void)
{
    static const int dates[][4] = {
        { 2026, 12, 16, 0 }, { 2026, 12, 15, 1 }, { 2026, 12, 14, 2 },
        { 2026, 12, 13, 3 }, { 2026, 12, 7, 3 }, { 2026, 12, 6, 4 },
        { 2026, 12, 1, 4 }, { 2026, 11, 30, 5 }, { 2026, 11, 1, 5 },
        { 2026, 10, 31, 6 }, { 2026, 1, 1, 6 }, { 2025, 12, 31, 7 },
        { 2025, 1, 1, 7 }, { 2024, 12, 31, 8 }, { 2026, 12, 17, 9 }
    };
    NemoGroupCalendar calendar;
    g_autoptr(GDateTime) now = g_date_time_new_local (2026, 12, 16, 0, 0, 0);
    nemo_group_calendar_init (&calendar, now, G_DATE_MONDAY);
    check_rank (nemo_group_date (&calendar, NULL), 9);
    for (guint i = 0; i < G_N_ELEMENTS (dates); i++) {
        const int *d = dates[i];
        g_autoptr(GDateTime) date = g_date_time_new_local (d[0], d[1], d[2], 23, 59, 59);
        check_rank (nemo_group_date (&calendar, date), d[3]);
    }
    nemo_group_calendar_init (&calendar, now, G_DATE_SUNDAY);
    g_autoptr(GDateTime) sunday = g_date_time_add_days (now, -3);
    check_rank (nemo_group_date (&calendar, sunday), 2);
}

static void
test_calendar_changes (void)
{
    NemoGroupCalendar calendar;
    g_autoptr(GDateTime) jan = g_date_time_new_local (2025, 1, 1, 0, 0, 0);
    nemo_group_calendar_init (&calendar, jan, G_DATE_MONDAY);
    const int ranks[] = { 0, 1, 2, 3, 3, 3, 3, 3, 3, 3, 5 };
    for (guint i = 0; i < G_N_ELEMENTS (ranks); i++) {
        g_autoptr(GDateTime) date = g_date_time_add_days (jan, -(int) i);
        check_rank (nemo_group_date (&calendar, date), ranks[i]);
    }
    g_autoptr(GDateTime) leap = g_date_time_new_local (2024, 2, 29, 23, 59, 59);
    g_autoptr(GDateTime) march = g_date_time_add_seconds (leap, 1);
    nemo_group_calendar_init (&calendar, leap, G_DATE_MONDAY);
    check_rank (nemo_group_date (&calendar, leap), 0);
    nemo_group_calendar_init (&calendar, march, G_DATE_MONDAY);
    check_rank (nemo_group_date (&calendar, leap), 1);

    g_autoptr(GTimeZone) berlin = g_time_zone_new ("Europe/Berlin");
    g_autoptr(GDateTime) monday = g_date_time_new (berlin, 2026, 3, 30, 0, 0, 0);
    g_autoptr(GDateTime) saturday = g_date_time_add_hours (monday, -24);
    nemo_group_calendar_init (&calendar, monday, G_DATE_MONDAY);
    check_rank (nemo_group_date (&calendar, saturday), 3);
}

static void
test_sizes (void)
{
    const goffset limits[] = { 0, 10240, 102400, 1048576, 104857600, 1073741824 };
    check_rank (nemo_group_size (TRUE, -1), 0);
    check_rank (nemo_group_size (TRUE, 123), 0);
    check_rank (nemo_group_size (FALSE, -1), 8);
    for (guint i = 0; i < G_N_ELEMENTS (limits); i++) {
        if (i) check_rank (nemo_group_size (FALSE, limits[i] - 1), i + 1);
        check_rank (nemo_group_size (FALSE, limits[i]), i + 1);
        check_rank (nemo_group_size (FALSE, limits[i] + 1), i + 2);
    }
    check_rank (nemo_group_size (FALSE, G_MAXINT64), 7);
}

static void
test_types (void)
{
    const char *types[] = {
        "inode/directory", "image/jpeg", "text/plain", "text/csv",
        "application/vnd.openxmlformats-officedocument.presentationml.presentation",
        "application/pdf", "video/mp4", "audio/mpeg", "application/x-compressed-tar",
        "application/x-executable", "application/x-php", "font/otf", "application/octet-stream"
    };
    for (guint i = 0; i < G_N_ELEMENTS (types); i++) {
        check_rank (nemo_group_type (i == 0, types[i]), i);
    }
    check_rank (nemo_group_type (FALSE, "application/vnd.oasis.opendocument.spreadsheet"), 3);
    check_rank (nemo_group_type (FALSE, "text/x-csrc"), 10);
    check_rank (nemo_group_type (FALSE, "application/postscript"), 2);
    check_rank (nemo_group_type (FALSE, "application/javascript"), 10);
    check_rank (nemo_group_type (FALSE, "application/x-shellscript"), 10);
    check_rank (nemo_group_type (FALSE, "application/zstd"), 8);
    check_rank (nemo_group_type (FALSE, NULL), 12);
}

static void
test_names (void)
{
    NemoGroupKey upper = nemo_group_name (NEMO_GROUP_INITIAL, ".Änderung", FALSE);
    NemoGroupKey lower = nemo_group_name (NEMO_GROUP_INITIAL, "a\314\210pfel", TRUE);
    g_assert_cmpstr (upper.key, ==, lower.key);
    g_assert_cmpstr (upper.label, ==, "Ä");
    nemo_group_key_clear (&upper);
    nemo_group_key_clear (&lower);
    check_rank (nemo_group_name (NEMO_GROUP_INITIAL, "９.txt", FALSE), 1);
    check_rank (nemo_group_name (NEMO_GROUP_INITIAL, "🍏", FALSE), 2);
    check_rank (nemo_group_name (NEMO_GROUP_INITIAL, "...", FALSE), 2);
    check_rank (nemo_group_name (NEMO_GROUP_EXTENSION, ".bashrc", FALSE), 1);
    check_rank (nemo_group_name (NEMO_GROUP_EXTENSION, "dir.tar", TRUE), 1);
    check_rank (nemo_group_name (NEMO_GROUP_EXTENSION, "name.", FALSE), 1);
    upper = nemo_group_name (NEMO_GROUP_EXTENSION, ".config.TaR.GZ", FALSE);
    lower = nemo_group_name (NEMO_GROUP_EXTENSION, "data.gz", FALSE);
    g_assert_cmpstr (upper.key, ==, lower.key);
    g_assert_cmpstr (upper.label, ==, "GZ");
    nemo_group_key_clear (&upper);
    nemo_group_key_clear (&lower);
    upper = nemo_group_name (NEMO_GROUP_EXTENSION, "foo.#1", FALSE);
    lower = nemo_group_name (NEMO_GROUP_EXTENSION, "foo", FALSE);
    g_assert_cmpstr (upper.key, !=, lower.key);
    nemo_group_key_clear (&upper);
    nemo_group_key_clear (&lower);
}

static void
test_modes (void)
{
    for (int i = 0; i < NEMO_GROUP_N_MODES; i++) {
        g_assert_cmpint (nemo_group_mode_parse (nemo_group_mode_name (i)), ==, i);
    }
    g_assert_cmpint (nemo_group_mode_parse ("invalid"), ==, NEMO_GROUP_NONE);
    g_assert_cmpint (nemo_group_mode_parse (NULL), ==, NEMO_GROUP_NONE);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/grouping/dates", test_dates);
    g_test_add_func ("/grouping/calendar-changes", test_calendar_changes);
    g_test_add_func ("/grouping/sizes", test_sizes);
    g_test_add_func ("/grouping/types", test_types);
    g_test_add_func ("/grouping/names", test_names);
    g_test_add_func ("/grouping/modes", test_modes);
    return g_test_run ();
}
