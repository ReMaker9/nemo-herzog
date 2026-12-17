/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <eel/eel-canvas.h>

static void
test_lower_and_append (void)
{
    if (!gtk_init_check (NULL, NULL)) {
        g_test_skip ("Canvas test requires a display");
        return;
    }

    GtkWidget *canvas = g_object_ref_sink (eel_canvas_new ());
    EelCanvasGroup *root = eel_canvas_root (EEL_CANVAS (canvas));
    EelCanvasItem *first = eel_canvas_item_new (root, EEL_TYPE_CANVAS_GROUP, NULL);
    EelCanvasItem *band = eel_canvas_item_new (root, EEL_TYPE_CANVAS_GROUP, NULL);
    EelCanvasItem *icon = eel_canvas_item_new (root, EEL_TYPE_CANVAS_GROUP, NULL);

    /* A new icon goes behind the rubber band while the selection is active. */
    eel_canvas_item_send_behind (icon, band);
    EelCanvasItem *next = eel_canvas_item_new (root, EEL_TYPE_CANVAS_GROUP, NULL);
    g_assert_true (root->item_list_end == g_list_last (root->item_list));
    g_assert_true (root->item_list_end->data == next);

    eel_canvas_item_lower_to_bottom (band);
    eel_canvas_item_destroy (band);
    eel_canvas_item_destroy (icon);
    eel_canvas_item_destroy (first);
    eel_canvas_item_destroy (next);
    g_assert_null (root->item_list);
    g_assert_null (root->item_list_end);
    gtk_widget_destroy (canvas);
    g_object_unref (canvas);
}

int
main (int argc, char **argv)
{
    g_test_init (&argc, &argv, NULL);
    g_test_add_func ("/canvas/lower-and-append", test_lower_and_append);
    return g_test_run ();
}
