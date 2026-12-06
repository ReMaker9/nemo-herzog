/* SPDX-License-Identifier: GPL-2.0-or-later */

#include <libnemo-private/nemo-typeahead.h>

static gint
match (const char *text)
{
    NemoTypeahead *search = nemo_typeahead_new (text);

    /* Mix files and folders to exercise views with folders-first disabled. */
    nemo_typeahead_add (search, "Kabel.txt", FALSE, 0);
    nemo_typeahead_add (search, "Karten", TRUE, 1);
    nemo_typeahead_add (search, "Kundenxy", FALSE, 2);
    nemo_typeahead_add (search, "Kunden", TRUE, 3);
    nemo_typeahead_add (search, "Küche", TRUE, 4);
    nemo_typeahead_add (search, "Änderungen", TRUE, 5);

    gint position = nemo_typeahead_get_position (search);
    nemo_typeahead_free (search);
    return position;
}

static void
test_prefix (void)
{
    g_assert_cmpint (match ("k"), ==, 1);
    g_assert_cmpint (match ("KU"), ==, 3);
    g_assert_cmpint (match ("KundenX"), ==, 2);
    g_assert_cmpint (match ("unden"), ==, -1);
    g_assert_cmpint (match ("kü"), ==, 4);
    g_assert_cmpint (match ("a\u0308n"), ==, 5);
}

static void
test_cycle (void)
{
    g_assert_cmpint (match ("kK"), ==, 3);
    g_assert_cmpint (match ("kkk"), ==, 4);
    g_assert_cmpint (match ("kkkk"), ==, 0);
    g_assert_cmpint (match ("kkkkk"), ==, 2);
    g_assert_cmpint (match ("kkkkkk"), ==, 1);
    g_assert_cmpint (match ("KuKU"), ==, 2);
    g_assert_cmpint (match ("kUkUku"), ==, 3);
    g_assert_cmpint (match ("küKÜ"), ==, 4);
    g_assert_cmpint (match ("zz"), ==, -1);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/typeahead/prefix", test_prefix);
    g_test_add_func ("/typeahead/cycle", test_cycle);
    return g_test_run ();
}
