/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "nemo-window-slot.h"
#include <libnemo-private/nemo-directory-compare.h>

GtkWidget *nemo_compare_toolbar_new (NemoWindow *window);
void nemo_compare_update (NemoWindow *window);
void nemo_compare_action (GtkAction *action, NemoWindow *window);
void nemo_compare_add_preferences (GtkStack *stack);
NemoCompareItem *nemo_compare_lookup (NemoView *view, NemoFile *file);
