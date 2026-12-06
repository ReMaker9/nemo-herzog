/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "src/nemo-scroll-views.h"

static void
test_all_levels (void)
{
    const guint32 all = 2097151; /* Default in org.nemo.preferences */
    const int last = SCROLL_LEVEL_COUNT - 1;
    for (int i = 0; i <= last; i++) {
        g_assert_cmpint (nemo_scroll_next_position (i, 1, all), ==, MIN (i + 1, last));
        g_assert_cmpint (nemo_scroll_next_position (i, -1, all), ==, MAX (i - 1, 0));
    }
}

static void
test_selected_levels (void)
{
    /* List 50%, list 100%, icons 150%, icons 400%. */
    guint32 selected = (1u << 1) | (1u << 3) | (1u << 18) | (1u << 20);
    g_assert_cmpint (nemo_scroll_next_position (1, 1, selected), ==, 3);
    g_assert_cmpint (nemo_scroll_next_position (3, 1, selected), ==, 18);
    g_assert_cmpint (nemo_scroll_next_position (18, -1, selected), ==, 3);
    g_assert_cmpint (nemo_scroll_next_position (1, -1, selected), ==, 1);
    g_assert_cmpint (nemo_scroll_next_position (20, 1, selected), ==, 20);

    /* Manual changes can land in an excluded view or beyond an endpoint. */
    g_assert_cmpint (nemo_scroll_next_position (10, -1, selected), ==, 3);
    g_assert_cmpint (nemo_scroll_next_position (10, 1, selected), ==, 18);
    g_assert_cmpint (nemo_scroll_next_position (0, -1, selected), ==, 0);
    g_assert_cmpint (nemo_scroll_next_position (0, 1, selected), ==, 1);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/scroll-views/all", test_all_levels);
    g_test_add_func ("/scroll-views/selected", test_selected_levels);
    return g_test_run ();
}
