// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * explore_plugin's Menu (4.82/4.88, ELF addresses) opens a submenu (0x5ecf0) with OptionMenu's
 * OpenChild and OptionMenu_Open's arguments, sets the child's rows on its upper list and none on
 * its lower one (0x5e694), and focuses the upper list (0x10f55c); closing it (0x5e7f8) gives the
 * parent's upper list the input again. Right after opening one (0x507d4), it turns the arrow of the
 * row that opened it: lays it out by the metrics 0x4c0/0x4c1 (widget slot 0x5c) and sets its style
 * 0x1e to 2, which shows it pointing left at the submenu's edge.
 */
#include "submenu.h"

#include <stddef.h>

#include "csu_log.h"
#include "paf.h"
#include "view_choice.h"
#include "vshcommon.h"
#include "vtable.h"
#include "widget_look.h"

/**
 * @name The option menu
 * The option menu's levels (plane_menu0..2), OptionMenu_Open's arguments again, and the row
 * cbPush pushed (the list's +0x510).
 * @{
 */
#define MENU_LEVELS 3
#define OPEN_STYLE 0x4b4
#define OPEN_LAYOUT_FLAG 0
#define OPEN_LABEL_TYPE 0x100
#define LIST_SELECTED_ROW 0x510
/** @} */
/**
 * @name The turned arrow
 * The row's arrow part, and explore_plugin's layout metrics and style for it while its submenu is
 * open.
 * @{
 */
#define ROW_ARROW_PART 0xc9
#define ROW_PART_SHIFT 16
#define TURNED_ARROW_X_METRIC 0x4c0
#define TURNED_ARROW_Y_METRIC 0x4c1
#define ARROW_TURN_STYLE 0x1e
#define ARROW_TURNED 2
/** @} */

uint32_t submenu_level(void)
{
    const int level = OptionMenu_GetLevel();
    return level > 0 ? (uint32_t)level : 0;
}

uint32_t submenu_selected_row(const void *list)
{
    return object_word(list, LIST_SELECTED_ROW);
}

uint32_t submenu_parent_row(void)
{
    const void *list = OptionMenu_GetMenuList(0, SUBMENU_UPPER_LIST);
    return list != NULL ? submenu_selected_row(list) : SUBMENU_NO_ROW;
}

int submenu_list_place(const void *list, uint32_t *level, int *upper)
{
    for (int at = 0; at < MENU_LEVELS; ++at)
    {
        const void *upper_list = OptionMenu_GetMenuList(at, SUBMENU_UPPER_LIST);
        if (OptionMenu_GetMenuList(at, SUBMENU_LOWER_LIST) == list || upper_list == list)
        {
            *level = (uint32_t)at;
            *upper = upper_list == list;
            return 1;
        }
    }
    return 0;
}

void submenu_focus(uint32_t level, int list_type, int row)
{
    void *list = OptionMenu_GetMenuList((int)level, list_type);
    if (list == NULL)
    {
        csu_log_value("no list at level", level);
        return;
    }
    if (row >= 0)
    {
        PhMenuList_SetSelected(list, row);
    }
    widget_set_focus(list);
}

/** Turns the arrow of the parent level's row that opened the submenu, as explore_plugin does. */
static void turn_parent_arrow(uint32_t parent_level)
{
    void *list = OptionMenu_GetMenuList((int)parent_level, SUBMENU_UPPER_LIST);
    if (list == NULL)
    {
        csu_log("no arrow to turn");
        return;
    }
    const uint32_t part = (submenu_selected_row(list) << ROW_PART_SHIFT) | ROW_ARROW_PART;
    void *arrow = PhList_GetPartsWidget(list, (int)part);
    if (arrow == NULL)
    {
        csu_log("no arrow to turn");
        return;
    }
    widget_set_layout_size(arrow, TURNED_ARROW_X_METRIC, TURNED_ARROW_Y_METRIC, 0, 0.0f, 0.0f);
    widget_set_style(arrow, ARROW_TURN_STYLE, ARROW_TURNED);
}

void submenu_open(int view, enum menu_section section, const menu_head *head)
{
    // OptionMenu may keep the plane's name, as explore_plugin's are static.
    static const char *const kPlanes[MENU_LEVELS] = {"plane_menu0", "plane_menu1", "plane_menu2"};
    const uint32_t level = submenu_level() + 1;
    const int count = menu_choice_count(section);
    if (count <= 0 || level >= MENU_LEVELS)
    {
        return;
    }
    const int result = OptionMenu_OpenChild(view, kPlanes[level], OPEN_STYLE, OPEN_LAYOUT_FLAG,
                                            OPEN_LABEL_TYPE, NULL, -1, -1);
    if (result != 0)
    {
        return;
    }
    const int current = (int)view_choice_current(section, head);
    OptionMenu_SetItemNum(0, SUBMENU_LOWER_LIST, 0);
    OptionMenu_SetItemNum(count, SUBMENU_UPPER_LIST, current);
    submenu_focus(submenu_level(), SUBMENU_UPPER_LIST, current);
    turn_parent_arrow(level - 1);
}

void submenu_close(int view, uint32_t level)
{
    const int result = OptionMenu_CloseChild(view);
    if (result == 0 && level > 0)
    {
        submenu_focus(level - 1, SUBMENU_UPPER_LIST, -1);
    }
}
