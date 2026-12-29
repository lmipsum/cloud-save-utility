// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The system's layout metrics: the sizes the XMB's plugins lay their pages out by, in two tables
 * explore_plugin reads with functions of its own, which is how they are found here. A layout word,
 * as the system's RCOs and plugins write them, names a size in its lower half and a step in its
 * upper half, the step counting as many times as its offset says.
 */

#ifndef CSU_LAYOUT_METRIC_H
#define CSU_LAYOUT_METRIC_H

#include <stdint.h>

/** The system's two tables. */
enum layout_table
{
    LAYOUT_SIZES, ///< The sizes, by a layout word's lower half: a table of paf's.
    LAYOUT_STEPS, ///< The steps, by a layout word's upper half: a table of paf's.
};

/** One of the tables. */
typedef struct
{
    const float *values; ///< The table's values, indexed by a metric's id.
    uint32_t last;       ///< The last valid id.
} layout_metrics;

/**
 * Finds a table through explore_plugin's reader of it; nothing is read unless the reader's code is
 * the traced one.
 * @param metrics receives the table
 * @param table which table
 * @return 1 when found, else 0
 */
int layout_metrics_find(layout_metrics *metrics, enum layout_table table);

/**
 * A metric's value.
 * @param metrics a table layout_metrics_find found
 * @param id the metric's id
 * @return the value; 0 past the table's last
 */
float layout_metric(const layout_metrics *metrics, uint32_t id);

/**
 * A layout word's value, as ps3_savedata_plugin works one out (ELF 0x10aa8; firmware not recorded):
 * the size its lower half names, plus the step its upper half names as many times as count says.
 * @param word the layout word
 * @param count how many times the step counts
 * @return the value; 0 when the tables are not found
 */
float layout_word(uint32_t word, float count);

#endif
