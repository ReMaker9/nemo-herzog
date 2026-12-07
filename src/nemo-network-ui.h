/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "nemo-window-slot.h"

gboolean nemo_offer_component (GtkWindow *parent, const char *package, const char *reason, const char *fallback);
void nemo_network_extended_dialog (GtkWindow *parent);
void nemo_network_add_preferences (GtkStack *stack);
void nemo_network_show_support (GtkWindow *parent);
void nemo_network_show_bar (NemoWindowSlot *slot);
void nemo_network_add_actions (NemoView *view, GtkActionGroup *group);
void nemo_network_update_actions (NemoView *view, GtkActionGroup *group, GList *selection);
