/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <libnemo-private/nemo-icon-info.h>

/* These positions also define the bit order in scroll-view-levels. */
typedef enum {
    SCROLL_VIEW_LIST,
    SCROLL_VIEW_COMPACT,
    SCROLL_VIEW_ICON,
    SCROLL_VIEW_COUNT
} NemoScrollView;

#define SCROLL_LEVEL_COUNT (SCROLL_VIEW_COUNT * NEMO_ZOOM_LEVEL_N_ENTRIES)
G_STATIC_ASSERT (SCROLL_LEVEL_COUNT <= 32);

static inline int
nemo_scroll_next_position (int current, int step, guint32 enabled)
{
    /* A manually selected view or zoom level may be outside the selection. */
    for (int i = current + step; i >= 0 && i < SCROLL_LEVEL_COUNT; i += step) {
        if (enabled & (1u << i)) {
            return i;
        }
    }
    return current;
}
