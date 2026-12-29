// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_folder_texts.h"

#include <stddef.h>
#include <stdint.h>

#include "csu_text.h"
#include "menu_rows.h"
#include "menu_text.h"
#include "widget_text.h"

/** Room for a count of saves in digits, its NUL with it. */
#define COUNT_BYTES 10

/**
 * @name explore_plugin's counts of saves, "%1 Save" or "%1 Saves", %1 the number
 * @{
 */
static const menu_label kOneSave = {"msg_savedata_count_value", 1};
static const menu_label kSaves = {"msg_savedatas_count_value", 1};
/** @} */
/** The save menu's own question; the system has none for all of a game's saves in the cloud. */
static const menu_label kDeleteAllQuestion = {"msg_csu_delete_all_ask", 0};

/** Whether a field is a count: digits only, not too many. */
static int is_count(const char *text)
{
    size_t length = 0;
    for (; text[length] != '\0'; ++length)
    {
        if (text[length] < '0' || text[length] > '9' || length + 1 >= COUNT_BYTES)
        {
            return 0;
        }
    }
    return length > 0;
}

/** The count's line of a count in digits, or of "" for an empty line. */
static void count_line(const char *count, unsigned short *units)
{
    const int one = count[0] == '1' && count[1] == '\0';
    menu_text_with_number(one ? &kOneSave : &kSaves, count, units, WIDGET_TEXT_UNITS);
}

int game_folder_texts_count(const char *count, unsigned short *units)
{
    const int valid = is_count(count);
    count_line(valid ? count : "", units);
    return valid;
}

void game_folder_texts_count_number(uint32_t count, unsigned short *units)
{
    char digits[COUNT_BYTES] = "";
    csu_text_put_decimal(digits, 0, sizeof digits, count, 1);
    count_line(digits, units);
}

void game_folder_texts_delete_page(const menu_target *target, const unsigned short *count_units,
                                   delete_page_value *values)
{
    values[DELETE_PAGE_TITLE] =
        (delete_page_value){menu_target_field(target, ROW_INDEX_RECORD_FIELD_TITLE), NULL};
    values[DELETE_PAGE_DATE] = (delete_page_value){NULL, count_units};
    values[DELETE_PAGE_SIZE] = (delete_page_value){NULL, NULL};
}

const unsigned short *game_folder_texts_delete_question(void)
{
    return menu_text(&kDeleteAllQuestion);
}
