// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * explore_plugin's Info page (4.88), which the calls below follow: View::PageActivate("info_list"),
 * then on the page's plane "info_base_plane" a paf::PhInfoList, made with Create(rows, 0.0f), each
 * row's label and value set as text parts, styled, and focused. Its RCO page has no widget but the
 * plane; the list is made in code, and paf destroys it with the page.
 */
#include "info_page.h"

#include <stddef.h>

#include "button_hints.h"
#include "csu_plugin_paths.h"
#include "paf.h"
#include "widget_look.h"
#include "widget_text.h"

/** What explore_plugin allocates for a PhInfoList. */
#define INFO_LIST_BYTES 0x3b4
/** @name A row's label and value parts, ORed with the row's (index << 16) @{ */
#define ROW_LABEL_PART 0xc8
#define ROW_VALUE_PART 0xc9
/** @} */
/** @name The list's label and value columns, as its style calls name them @{ */
#define LABEL_COLUMN 0x64
#define VALUE_COLUMN 0x65
/** @} */
/** @name The list's layout and styles, with explore_plugin's values @{ */
#define LAYOUT_POS_X_METRIC 0x1da
#define LAYOUT_POS_Y_METRIC 0x1db
#define LAYOUT_POS_ANCHOR 6
#define LAYOUT_SIZE_METRIC 0x1dc
#define LIST_STYLE 0x12
#define LIST_STYLE_VALUE 0x10
#define COLUMN_FLAG_STYLE 0x2f
#define COLUMN_MARGIN_MODE 0
#define COLUMN_MARGIN_METRIC 0x14
#define COLUMN_WIDTH_MODE 5
#define LABEL_WIDTH_METRIC 0x1e0
#define VALUE_WIDTH_METRIC 0x1e1
/** @} */

/** Sets a row's label and value. */
static void set_row(void *list, int index, const info_row *row)
{
    const unsigned short *label = menu_text(&row->label);
    if (label != NULL)
    {
        widget_set_text(list, (index << 16) | ROW_LABEL_PART, label);
    }
    const int part = (index << 16) | ROW_VALUE_PART;
    if (row->value_units != NULL)
    {
        widget_set_text(list, part, row->value_units);
    }
    else if (row->value != NULL)
    {
        widget_set_utf8(list, part, row->value);
    }
}

/** Places and styles the list as explore_plugin's Info does (its offsets are zero). */
static void style_list(void *list)
{
    widget_set_layout_size(list, 0, LAYOUT_SIZE_METRIC, 0, 0.0f, 0.0f);
    widget_set_layout_position(list, LAYOUT_POS_X_METRIC, LAYOUT_POS_Y_METRIC, LAYOUT_POS_ANCHOR,
                               0.0f, 0.0f);
    widget_set_part_metric_style(list, LABEL_COLUMN, COLUMN_MARGIN_MODE, COLUMN_MARGIN_METRIC,
                                 0.0f);
    widget_set_part_metric_style(list, VALUE_COLUMN, COLUMN_MARGIN_MODE, COLUMN_MARGIN_METRIC,
                                 0.0f);
    widget_set_style(list, LIST_STYLE, LIST_STYLE_VALUE);
    widget_set_part_style(list, LABEL_COLUMN, COLUMN_FLAG_STYLE, 1);
    widget_set_part_style(list, VALUE_COLUMN, COLUMN_FLAG_STYLE, 1);
    widget_set_part_metric_style(list, LABEL_COLUMN, COLUMN_WIDTH_MODE, LABEL_WIDTH_METRIC, 0.0f);
    widget_set_part_metric_style(list, VALUE_COLUMN, COLUMN_WIDTH_MODE, VALUE_WIDTH_METRIC, 0.0f);
}

int info_page_open(int view, const info_row *rows, int count, enum xmb_backdrop backdrop)
{
    // As explore_plugin's Info opens: the XMB's bar and columns go first.
    xmb_backdrop_set(backdrop);
    View_Activate(view);
    view_page_open(view, CSU_INFO_PAGE);
    View_PageActivateByName(view, CSU_INFO_PAGE);
    void *plane = View_FindWidget(view, CSU_INFO_PLANE);
    void *list = plane != NULL ? paf_new(INFO_LIST_BYTES) : NULL;
    if (list == NULL)
    {
        View_PageClose(view, CSU_INFO_PAGE);
        xmb_backdrop_clear(backdrop);
        return 0;
    }
    PhInfoList_ctor(list, plane, NULL);
    PhInfoList_Create(list, count, 0.0f);
    for (int index = 0; index < count; ++index)
    {
        set_row(list, index, &rows[index]);
    }
    style_list(list);
    widget_set_focus(list);
    // As explore_plugin's Info shows O's hint, its word set too, as a page before may have left
    // none; the page's close hides it again.
    button_hints_show_back_only(BACK_HINT_BACK);
    return 1;
}
