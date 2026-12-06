/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <gio/gio.h>

typedef enum {
    NEMO_GROUP_NONE,
    NEMO_GROUP_MODIFIED,
    NEMO_GROUP_CREATED,
    NEMO_GROUP_TYPE,
    NEMO_GROUP_SIZE,
    NEMO_GROUP_INITIAL,
    NEMO_GROUP_EXTENSION,
    NEMO_GROUP_N_MODES
} NemoGroupMode;

typedef struct {
    gint today;
    gint week;
    gint month;
    gint last_month;
    gint year;
    gint last_year;
} NemoGroupCalendar;

typedef struct {
    int rank;
    char *key;
    char *label;
} NemoGroupKey;

const char *nemo_group_mode_name (NemoGroupMode mode);
NemoGroupMode nemo_group_mode_parse (const char *name);
int nemo_group_week_start (void);
void nemo_group_calendar_init (NemoGroupCalendar *calendar, GDateTime *now, int first_weekday);
NemoGroupKey nemo_group_date (const NemoGroupCalendar *calendar, GDateTime *date);
NemoGroupKey nemo_group_size (gboolean directory, goffset size);
NemoGroupKey nemo_group_type (gboolean directory, const char *mime);
NemoGroupKey nemo_group_name (NemoGroupMode mode, const char *name, gboolean directory);
void nemo_group_key_clear (NemoGroupKey *key);
