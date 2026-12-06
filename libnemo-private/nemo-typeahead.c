/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "nemo-typeahead.h"
#include <string.h>

struct _NemoTypeahead {
    char *prefix;
    guint offset;
    GArray *folders;
    GArray *files;
};

static char *
fold_name (const char *name)
{
    g_autofree char *folded = g_utf8_casefold (name, -1);
    return g_utf8_normalize (folded, -1, G_NORMALIZE_NFC);
}

/* A repeated prefix advances one position per repetition. Keep the original
 * input in the view so partial repetitions and longer names can still grow. */
NemoTypeahead *
nemo_typeahead_new (const char *text)
{
    g_return_val_if_fail (text != NULL && *text != '\0', NULL);

    NemoTypeahead *search = g_new0 (NemoTypeahead, 1);
    g_autofree char *normalized = g_utf8_normalize (text, -1, G_NORMALIZE_NFC);
    g_autofree char *lower = g_utf8_strdown (normalized, -1);
    gsize len = strlen (lower);

    for (char *p = g_utf8_next_char (lower); *p; p = g_utf8_next_char (p)) {
        gsize n = p - lower;
        if (n > len / 2) {
            break;
        }
        if (len % n == 0 && memcmp (lower, p, len - n) == 0) {
            search->offset = len / n - 1;
            *p = '\0';
            break;
        }
    }

    search->prefix = fold_name (lower);
    search->folders = g_array_new (FALSE, FALSE, sizeof (guint));
    search->files = g_array_new (FALSE, FALSE, sizeof (guint));
    return search;
}

/* Feed items in display order. Once enough folders match, later items
 * cannot affect the result. Keep only the file positions we might need. */
gboolean
nemo_typeahead_add (NemoTypeahead *search, const char *name, gboolean directory, guint position)
{
    GArray *matches = directory ? search->folders : search->files;

    if (matches->len <= search->offset) {
        gboolean match;
        if (g_str_is_ascii (name)) {
            match = g_ascii_strncasecmp (name, search->prefix, strlen (search->prefix)) == 0;
        } else {
            g_autofree char *folded = fold_name (name);
            match = g_str_has_prefix (folded, search->prefix);
        }

        if (match) {
            g_array_append_val (matches, position);
        }
    }

    return search->folders->len > search->offset;
}

gint
nemo_typeahead_get_position (NemoTypeahead *search)
{
    guint count = search->folders->len + search->files->len;
    if (count == 0) {
        return -1;
    }

    guint index = search->offset % count;
    if (index < search->folders->len) {
        return g_array_index (search->folders, guint, index);
    }
    return g_array_index (search->files, guint, index - search->folders->len);
}

void
nemo_typeahead_free (NemoTypeahead *search)
{
    g_array_unref (search->folders);
    g_array_unref (search->files);
    g_free (search->prefix);
    g_free (search);
}
