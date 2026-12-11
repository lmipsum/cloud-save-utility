// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * explore_plugin (4.82/4.88, ELF addresses) lists a <Query class="type:x-xmb/xmlsavedata-ps3">
 * through an object of vtable 0x28bbb8 (factory 0x19420c), whose segment interface at +0x34
 * (vtable 0x28bc84) builds its lists' URLs: slot +0x08 (0x193c08, thunk to 0x193c10) takes a
 * request whose word +4 is the segment's index; 0 is Online Storage, the flash's
 * category_game.xml#seg_sdplus, whatever the item's own attributes; 1 to 5 its storage media and
 * saves; above 5 none (0x80028408). Folder opens (0x4eddc) and reloads (0x49d0c) ask it through
 * the interface. Its save rows are made items (vtable 0x285058) over a savedata-ps3 delegate
 * (vtable 0x284b60), whose option interface at +0x40 (vtable 0x284d14) the Options menu asks
 * (explore 0x4bc00): +0x0c row count, +0x10 default row, +0x14 a row's parts, +0x1c a row's push,
 * each with a request {upper, level, row, press}. The rows are those of the menu table 0x284e50
 * (sdu_menu.h); count and default get the first level as -1, item and push as 0. The first level's
 * rows (0x11d918) go by the place of the delegate the menu is for, but the push of Sort By (its
 * 0x11d7c4) goes by the place of the save delegate its focus-in (0x11e934) left in 0x2cab8c, which
 * its focus-out (0x120354) sets to 0 (sdu_refocus.c): with none there, the place's read (0x11d590)
 * loads from address 0x68.
 */
#include "sdu_options_hook.h"

#include <stddef.h>
#include <stdint.h>

#include "csu_log.h"
#include "explore_command.h"
#include "explore_entry.h"
#include "explore_items.h"
#include "explore_query.h"
#include "firmware_code_check.h"
#include "heap_address_file.h"
#include "item_menu.h"
#include "paf.h"
#include "ppu_code.h"
#include "sdu_menu.h"
#include "user_lists.h"
#include "vsh_memory.h"
#include "vsh_plugins.h"
#include "vsh_types.h"
#include "vshmain_ext.h"
#include "widget_look.h"
#include "widget_text.h"

/**
 * @name The objects of the overview
 * Vtables (ELF addresses), interface offsets in an object, slot numbers.
 * @{
 */
#define SEGMENTS_VTABLE_ELF 0x28bbb8u
#define SEGMENT_AT 0x34u
#define SEGMENT_VTABLE_ELF 0x28bc84u
#define SEGMENT_BUILD 2
#define SEGMENT_SLOTS 7
/** The segment's index in the builder's request, a word at this offset. */
#define SEGMENT_INDEX 4u
#define OPTION_AT 0x40u
#define OPTION_VTABLE_ELF 0x284d14u
#define OPTION_COUNT 3
#define OPTION_DEFAULT 4
#define OPTION_ITEM 5
#define OPTION_PUSH 7
#define OPTION_SLOTS 9
/** @} */
/**
 * @name The menu table (sdu_menu.h)
 * Its address (ELF), its first level's lower list, the count's offset in a list, a row's bytes and
 * its label's and action's offsets.
 * @{
 */
#define MENU_TABLE_ELF 0x284e50u
#define TABLE_LOWER 0xcu
#define TABLE_COUNT 4u
#define ROW_BYTES 20u
#define ROW_LABEL 4u
#define ROW_ACTION 8u
/** @} */
/**
 * @name A row's text and submenu arrow parts
 * (row << 16) | the part (0x11c61c, 0x11c6e0).
 * @{
 */
#define PART_TEXT 0xc8
#define PART_ARROW 0xc9
/** @} */
/** The item's ContentInfo::Menu, as the item calls it for the open row's info panel. */
#define INFO_MENU_MILLISECONDS 200.0f
/**
 * @name The push's answer
 * For a row that closes the menu with the system's decide sound (0x50a04).
 * @{
 */
#define PUSH_CLOSE 1
#define PUSH_DECIDE_SOUND 0
/** @} */
/**
 * @name The save delegate's attributes of the save's folder name and its savedata folder
 * @{
 */
#define FOCUSED_FILE_NAME "Ps3SaveData:Common.fileName"
#define FOCUSED_DIR_PATH "Ps3SaveData:Common.dirPath"
/** @} */
/**
 * @name The title of the USB device whose saves the Saved Data Utility lists
 * explore_plugin keeps the title for the utility. As it lists a device's saves, it reads the
 * device row's StorageMedia:Common.title (0x140f34) and keeps the pointer in a global ("lis r9;
 * stw r5, low(r9)" in its setter 0x1198f0). Its getter 0x11990c ("lis r9; lwz r0, low(r9)") hands
 * the pointer to the utility as the utility starts (0x123cc0), and the utility names the device by
 * it (0x3b29c). Nothing clears the global: it holds the last listed device's title. The setter's
 * and getter's *_LIS and *_STW or *_LWZ are the offsets of those instructions in the function.
 * @{
 */
#define DEVICE_SETTER_ELF 0x1198f0u
#define DEVICE_SETTER_LIS 0x10u
#define DEVICE_SETTER_STW 0x14u
#define DEVICE_GETTER_ELF 0x11990cu
#define DEVICE_GETTER_LIS 0x14u
#define DEVICE_GETTER_LWZ 0x1cu
#define DEVICE_TITLE_ELF 0x2cac74u
/** @} */
/** The most bytes of the title read, its NUL among them: as many as the copy keeps of it. */
#define DEVICE_TITLE_BYTES 64u
/**
 * @name Room for an L record and its query
 * An L record (row_index_record.h), and the list's query, one of its fields.
 * @{
 */
#define RECORD_BYTES 1024
#define QUERY_BYTES 512
/** @} */

/**
 * The slots' functions as traced, each in a descriptor; the wrapped ones start with the "addi r3,
 * r3, -at; b +4" that finds the object from its interface.
 */
static const uint32_t kOptionCode[OPTION_SLOTS] = {0x119e20u, 0x119cc8u, 0x11d918u,
                                                   0x119af0u, 0x119b40u, 0x11c584u,
                                                   0x119b94u, 0x11d6ccu, 0x11a060u};
static const uint32_t kSegmentCode[SEGMENT_SLOTS] = {0x194118u, 0x194090u, 0x193c08u, 0x193390u,
                                                     0x193bd4u, 0x194320u, 0x194258u};
static const firmware_code_check_word kOptionThunk[] = {
    {0, 0x3863ffc0u, FIRMWARE_CODE_CHECK_WHOLE}, {4, 0x48000004u, FIRMWARE_CODE_CHECK_WHOLE}};
static const firmware_code_check_word kSegmentThunk[] = {
    {0, 0x3863ffccu, FIRMWARE_CODE_CHECK_WHOLE}, {4, 0x48000004u, FIRMWARE_CODE_CHECK_WHOLE}};
/** 0x193c10 reads the index at request+4 and takes 0 to 5 (0x193cf8, 0x193d00). */
#define BUILDER_ELF 0x193c10u
static const firmware_code_check_word kBuilder[] = {{0xe8, 0x801c0004u, FIRMWARE_CODE_CHECK_WHOLE},
                                                    {0xf0, 0x2b800005u, FIRMWARE_CODE_CHECK_WHOLE}};
/** The item's row text and arrow parts, which hooked_item sets alike. */
static const firmware_code_check_word kItem[] = {{0x98, 0x613900c8u, FIRMWARE_CODE_CHECK_WHOLE},
                                                 {0x15c, 0x608400c9u, FIRMWARE_CODE_CHECK_WHOLE}};
/**
 * @name Where the info panel and the open menu are read
 * Where the item reads the info panel ("lis r9; lwz r3, low(r9)"), and where Menu's "is an option
 * menu open" 0x5dfd0 reads the open menu's list ("lis r9; lwz r0, low(r9)"): the instructions'
 * offsets in their function, that function's and the globals' ELF addresses.
 * @{
 */
#define ITEM_INFO_LIS 0x08u
#define ITEM_INFO_LWZ 0x20u
#define MENU_OPEN_ELF 0x5dfd0u
#define MENU_OPEN_LIS 0x0u
#define MENU_OPEN_LWZ 0x4u
#define INFO_ELF 0x2cab78u
#define MENU_OPEN_DATA_ELF 0x2c96e8u
/** @} */
/**
 * @name Where the push reads the focused save delegate for Sort By's place
 * It reads it twice: "lis r30; lwz r3, low(r30)" at 0x11d7c0, "lwz r3, low(r30)" at 0x11d7e8.
 * The instructions' offsets in the push, then the global's ELF address.
 * @{
 */
#define PUSH_FOCUSED_LIS 0xf4u
#define PUSH_FOCUSED_LWZ 0xf8u
#define PUSH_FOCUSED_LWZ_TOO 0x11cu
#define FOCUSED_ELF 0x2cab8cu
/** @} */

/** The request of the option interface (Menu 0x5e3c8, 0x506c8). */
typedef struct
{
    uint8_t upper; ///< Nonzero for the menu's upper list, 0 for its lower one.
    int32_t level; ///< The menu level; -1 asks for the first level's count and default.
    int32_t row;   ///< The row's place in the list as shown.
    uint8_t press; ///< Nonzero when the row is pressed, 0 for its other pushes.
} option_request;

/**
 * @name The slots the hook wraps
 * Of the option and segment interfaces, as explore_plugin calls them.
 * @{
 */
typedef int32_t (*row_number_slot)(void *iface, const option_request *request);
typedef void (*item_slot)(void *iface, void *list, const option_request *request);
typedef void (*push_slot)(void *iface, int32_t *result, const option_request *request);
typedef int32_t (*build_slot)(void *iface, void *out, void *request);
/** @} */

/** A first-level list of the open menu, as the table holds it now, with the rows it shows. */
typedef struct
{
    uint32_t rows;                          ///< Run-time address of the list's first table row.
    sdu_menu_row traced[SDU_MENU_ROWS_MAX]; ///< Each table row's id and action (ELF address).
    int shown[SDU_MENU_ROWS_MAX];           ///< Each shown row's place in traced.
    int shown_count;                        ///< How many rows show.
} first_level_list;

/**
 * Reads the upper or lower list of the table's first level.
 * @param upper nonzero for the upper list
 * @param list receives the list
 * @return 1 when read; 0 when explore_plugin is gone or a row is none of the traced ones:
 *         explore_plugin's own menu shows then
 */
static int read_first_level(int upper, first_level_list *list)
{
    const uint32_t delta = explore_data_delta();
    if (delta == 0)
    {
        return 0;
    }
    const uint32_t at = MENU_TABLE_ELF + delta + (upper ? 0 : TABLE_LOWER);
    const int32_t count = (int32_t)memory_word(at + TABLE_COUNT);
    if (count < 0 || count > SDU_MENU_ROWS_MAX)
    {
        return 0;
    }
    list->rows = memory_word(at);
    if (count > 0 && !explore_in_data(list->rows, delta))
    {
        return 0;
    }
    for (int32_t i = 0; i < count; ++i)
    {
        const uint32_t row = list->rows + ROW_BYTES * (uint32_t)i;
        list->traced[i].id = memory_word(row);
        list->traced[i].action = memory_word(row + ROW_ACTION) - delta;
    }
    list->shown_count = sdu_menu_shown(list->traced, count, list->shown);
    return list->shown_count >= 0;
}

/**
 * The hooked row count slot: the rows a list of the menu has. For the first level, asked for as
 * level -1 (the level above it), the hidden rows are left out; any other level is the original's.
 * @param iface the save delegate's option interface
 * @param request the request
 */
static int32_t hooked_count(void *iface, const option_request *request)
{
    first_level_list list;
    if (request->level == -1 && read_first_level(request->upper, &list))
    {
        return list.shown_count;
    }
    const uint32_t original = sdu_hook_of(iface, offsetof(sdu_hook, option.slots))->option.original;
    return ((row_number_slot)vtable_hook_slot(original, OPTION_COUNT))(iface, request);
}

/**
 * The hooked default row slot: the row the menu starts on, for the first level (asked for as
 * level -1) as placed among the shown rows.
 * @param iface the save delegate's option interface
 * @param request the request
 */
static int32_t hooked_default(void *iface, const option_request *request)
{
    const uint32_t original = sdu_hook_of(iface, offsetof(sdu_hook, option.slots))->option.original;
    int32_t row = ((row_number_slot)vtable_hook_slot(original, OPTION_DEFAULT))(iface, request);
    first_level_list list;
    if (request->level == -1 && read_first_level(request->upper, &list))
    {
        row = sdu_menu_default_place(list.shown, list.shown_count, row);
    }
    return row;
}

/**
 * Whether a request is for a row of the first level that shows.
 * @param request the request
 * @param list receives the first level's list the request is for
 */
static int first_level_row(const option_request *request, first_level_list *list)
{
    return request->level == 0 && read_first_level(request->upper, list) && request->row >= 0 &&
           request->row < list->shown_count;
}

/**
 * The hooked row item slot: sets a shown row's parts as the original item (0x11c584) sets its table
 * row's, the app's copies with their own texts (sdu_menu_label). The original item takes its row's
 * place from the request, so it cannot set a row in another place.
 * @param iface the save delegate's option interface
 * @param list the menu's PhList whose row's parts are set
 * @param request the request
 */
static void hooked_item(void *iface, void *list, const option_request *request)
{
    sdu_hook *hook = sdu_hook_of(iface, offsetof(sdu_hook, option.slots));
    first_level_list rows;
    if (!first_level_row(request, &rows))
    {
        ((item_slot)vtable_hook_slot(hook->option.original, OPTION_ITEM))(iface, list, request);
        return;
    }
    const uint32_t info = memory_word(hook->info);
    if (info != 0)
    {
        ContentInfo_Menu((void *)(uintptr_t)info, INFO_MENU_MILLISECONDS, 0.0f);
    }
    const int row = rows.shown[request->row];
    const char *label = sdu_menu_label(
        &rows.traced[row],
        (const char *)(uintptr_t)memory_word(rows.rows + ROW_BYTES * (uint32_t)row + ROW_LABEL));
    static const unsigned short kNoText[] = {0};
    const unsigned short *text = View_GetString(View_Find(VSH_EXPLORE_PLUGIN), label);
    const int part = request->row << 16;
    widget_set_text(list, part | PART_TEXT, text != NULL ? text : kNoText);
    if (request->upper && sdu_menu_has_arrow(&rows.traced[row]))
    {
        void *arrow = PhList_GetPartsWidget(list, part | PART_ARROW);
        if (arrow != NULL)
        {
            widget_set_shown(arrow, 1);
        }
    }
}

/**
 * The query of the current level's list the delegate's row is in, as the save's list shows its
 * saves: what Copy Multiple chooses from, the user's saves, a game's group of them or a USB
 * device's (upload_query.h).
 * @param delegate the save delegate
 * @param text receives the query, NUL-ended
 * @param room text's bytes
 * @return 0 when it is not found, and the text is ""
 */
static int delegate_query(uint32_t delegate, char *text, size_t room)
{
    const uint32_t delta = explore_data_delta();
    uint32_t lists[EXPLORE_LISTS_MAX];
    const int count = explore_query_level_lists(0, lists, EXPLORE_LISTS_MAX);
    text[0] = '\0';
    for (int l = 0; l < count; ++l)
    {
        uint32_t holders = 0;
        const int holder_count = explore_list_holders(lists[l], &holders);
        for (int i = 0; i < holder_count; ++i)
        {
            if (explore_holder_delegate(memory_word(holders + 4u * (uint32_t)i), delta) == delegate)
            {
                return explore_query_list_text(lists[l], text, room);
            }
        }
    }
    return 0;
}

/**
 * The name of the USB device a save folder is on, as the Saved Data Utility names the device: the
 * title explore_plugin keeps of the device whose saves it lists. The save is on that device, as
 * its list shows.
 * @param hook the hook, with device_title_at found
 * @param folder the save's savedata folder; NULL for none
 * @return the title, in explore_plugin's memory; NULL when the folder is no USB device's, or the
 *         title is not a short text on the heap
 */
static const char *device_title(const sdu_hook *hook, const char *folder)
{
    if (hook->device_title_at == 0 || !sdu_menu_on_usb(folder))
    {
        return NULL;
    }
    const uint32_t title = memory_word(hook->device_title_at);
    if (!heap_address_file_range_valid(title, DEVICE_TITLE_BYTES))
    {
        return NULL;
    }
    for (uint32_t i = 0; i < DEVICE_TITLE_BYTES; ++i)
    {
        if (*(const volatile char *)(uintptr_t)(title + i) == '\0')
        {
            return (const char *)(uintptr_t)title;
        }
    }
    return NULL;
}

/**
 * A press on the app's Copy or Copy Multiple: opens the save menu for the save, named by an L
 * record, and the menu runs the copy (menu_view.c). Runs in paf's job, inside explore_plugin's
 * push, while item_menu_open_for_record is otherwise called from the launcher's thread (Triangle):
 * it writes the menu's target file and asks paf to load the menu's view, which never waits for
 * paf's job. Nothing happens when the menu is open or loading already.
 * @param hook the hook
 * @param delegate the save delegate the menu is for
 * @param role SDU_MENU_COPY or SDU_MENU_COPY_MULTIPLE
 */
static void copy_asked(const sdu_hook *hook, uint32_t delegate, enum sdu_menu_role role)
{
    const char *name = explore_item_attribute(delegate, FOCUSED_FILE_NAME);
    const char *folder = explore_item_attribute(delegate, FOCUSED_DIR_PATH);
    // On the heap, as paf's job's stack is explore_plugin's.
    char *record = (char *)vsh_new(RECORD_BYTES + QUERY_BYTES + MENU_TARGET_FOLDER_BYTES);
    if (record == NULL)
    {
        return;
    }
    char *query = record + RECORD_BYTES;
    // A copy to the cloud checks the saves there as the logged-in user's lists have them.
    char *lists = query + QUERY_BYTES;
    delegate_query(delegate, query, QUERY_BYTES);
    const sdu_menu_save save = {name, folder, query, device_title(hook, folder)};
    const xmb_view unknown = {XMB_VIEW_UNKNOWN, XMB_VIEW_UNKNOWN};
    if (sdu_menu_target_record(role, &save, record, RECORD_BYTES) == 0 ||
        user_lists_path("", lists, MENU_TARGET_FOLDER_BYTES) != CSU_LIST_FOLDER_LENGTH ||
        !item_menu_open_for_record(hook->launcher, MENU_PLACE_OTHER, unknown, lists, record))
    {
        csu_log("local copy not asked for");
    }
    vsh_delete(record);
}

/**
 * The original push of a first-level row, as the table's row it shows, with the menu's own save
 * delegate as the focused one. The menu's rows are that delegate's, and Sort By goes by the
 * focused delegate's place: with no focused save, that read would load from address 0x68.
 * explore_plugin's focused delegate is as it was again after the call.
 * @param hook the hook
 * @param iface the save delegate's option interface
 * @param result receives the push's answer
 * @param request the request, for a row as shown
 * @param row the row's place in the table
 */
static void push_in_table(const sdu_hook *hook, void *iface, int32_t *result,
                          const option_request *request, int row)
{
    option_request in_table = *request;
    in_table.row = row;
    const uint32_t delegate = (uint32_t)(uintptr_t)iface - OPTION_AT;
    const uint32_t focused = memory_word(hook->focused);
    if (focused != delegate)
    {
        memory_set_word(hook->focused, delegate);
    }
    ((push_slot)vtable_hook_slot(hook->option.original, OPTION_PUSH))(iface, result, &in_table);
    // Unless the push itself moved the focus.
    if (focused != delegate && memory_word(hook->focused) == delegate)
    {
        memory_set_word(hook->focused, focused);
    }
}

/**
 * The hooked push slot: the system's rows, and any row's non-press, go to the original as the
 * table's row they show; a press of the app's Copy or Copy Multiple closes the menu and copies.
 * @param iface the save delegate's option interface
 * @param result receives the push's answer: {close, sound}
 * @param request the request
 */
static void hooked_push(void *iface, int32_t *result, const option_request *request)
{
    const sdu_hook *hook = sdu_hook_of(iface, offsetof(sdu_hook, option.slots));
    first_level_list rows;
    if (!first_level_row(request, &rows))
    {
        ((push_slot)vtable_hook_slot(hook->option.original, OPTION_PUSH))(iface, result, request);
        return;
    }
    const int row = rows.shown[request->row];
    const enum sdu_menu_role role = sdu_menu_role(&rows.traced[row]);
    if (role == SDU_MENU_SYSTEM || request->press == 0)
    {
        push_in_table(hook, iface, result, request, row);
        return;
    }
    result[0] = PUSH_CLOSE;
    result[1] = PUSH_DECIDE_SOUND;
    copy_asked(hook, (uint32_t)(uintptr_t)iface - OPTION_AT, role);
}

/**
 * The hooked segment build slot: builds the segment after the asked one, so segment 0, Online
 * Storage, is never built. The request's index is as it was again after the call.
 * @param iface the segment interface
 * @param out the original's output
 * @param request the request, the segment's index at +4
 * @return the original's
 */
static int32_t hooked_build(void *iface, void *out, void *request)
{
    const uint32_t original =
        sdu_hook_of(iface, offsetof(sdu_hook, segment.slots))->segment.original;
    const uint32_t index_at = (uint32_t)(uintptr_t)request + SEGMENT_INDEX;
    const uint32_t asked = memory_word(index_at);
    memory_set_word(index_at, asked + 1);
    const int32_t built =
        ((build_slot)vtable_hook_slot(original, SEGMENT_BUILD))(iface, out, request);
    memory_set_word(index_at, asked);
    return built;
}

uint32_t sdu_options_hook_menu_open(uint32_t delta)
{
    const uint32_t *menu_open = explore_code(MENU_OPEN_ELF);
    const uint32_t address =
        menu_open != NULL ? firmware_code_check_loaded_address(menu_open, MENU_OPEN_LIS, LIS_R9,
                                                               MENU_OPEN_LWZ, LWZ_R0_R9)
                          : 0;
    return address == MENU_OPEN_DATA_ELF + delta ? address : 0;
}

/**
 * The address of explore_plugin's pointer to the listed USB device's title, as both its setter
 * and its getter have it.
 * @param delta explore_data_delta's, not 0
 * @return the run-time address; 0 when not as traced
 */
static uint32_t device_title_address(uint32_t delta)
{
    const uint32_t *setter = explore_code(DEVICE_SETTER_ELF);
    const uint32_t *getter = explore_code(DEVICE_GETTER_ELF);
    if (setter == NULL || getter == NULL)
    {
        return 0;
    }
    const uint32_t address = firmware_code_check_loaded_address(getter, DEVICE_GETTER_LIS, LIS_R9,
                                                                DEVICE_GETTER_LWZ, LWZ_R0_R9);
    return address == DEVICE_TITLE_ELF + delta &&
                   firmware_code_check_loaded_address(setter, DEVICE_SETTER_LIS, LIS_R9,
                                                      DEVICE_SETTER_STW, STW_R5_R9) == address
               ? address
               : 0;
}

int sdu_options_hook_check(sdu_hook *hook, uint32_t delta)
{
    static const int kOptionWrapped[] = {OPTION_COUNT, OPTION_DEFAULT, OPTION_ITEM, OPTION_PUSH};
    static const int kSegmentWrapped[] = {SEGMENT_BUILD};
    const uint32_t option = OPTION_VTABLE_ELF + delta;
    const uint32_t segment = SEGMENT_VTABLE_ELF + delta;
    const uint32_t *item = explore_code(kOptionCode[OPTION_ITEM]);
    const uint32_t *builder = explore_code(BUILDER_ELF);
    if (item == NULL || builder == NULL ||
        !vtable_hook_as_traced(option, delta, OPTION_AT, kOptionCode, OPTION_SLOTS) ||
        !vtable_hook_as_traced(segment, delta, SEGMENT_AT, kSegmentCode, SEGMENT_SLOTS) ||
        !vtable_hook_thunks_as_traced(option, kOptionWrapped,
                                      sizeof kOptionWrapped / sizeof kOptionWrapped[0],
                                      kOptionThunk) ||
        !vtable_hook_thunks_as_traced(segment, kSegmentWrapped, 1, kSegmentThunk) ||
        !firmware_code_check_matches(builder, kBuilder, sizeof kBuilder / sizeof kBuilder[0]) ||
        !firmware_code_check_matches(item, kItem, sizeof kItem / sizeof kItem[0]))
    {
        return 0;
    }
    hook->info =
        firmware_code_check_loaded_address(item, ITEM_INFO_LIS, LIS_R9, ITEM_INFO_LWZ, LWZ_R3_R9);
    const uint32_t *push = explore_code(kOptionCode[OPTION_PUSH]);
    hook->focused = push != NULL
                        ? firmware_code_check_loaded_address(push, PUSH_FOCUSED_LIS, LIS_R30,
                                                             PUSH_FOCUSED_LWZ, LWZ_R3_R30)
                        : 0;
    if (hook->info != INFO_ELF + delta || hook->focused != FOCUSED_ELF + delta ||
        firmware_code_check_loaded_address(push, PUSH_FOCUSED_LIS, LIS_R30, PUSH_FOCUSED_LWZ_TOO,
                                           LWZ_R3_R30) != hook->focused)
    {
        return 0;
    }
    hook->device_title_at = device_title_address(delta);
    if (hook->device_title_at == 0)
    {
        csu_log("explore_plugin's USB device title not as traced: devices named by number");
    }
    vtable_hook_copy(&hook->option, option, OPTION_SLOTS);
    hook->option.slots[OPTION_COUNT] = (uint32_t)(uintptr_t)hooked_count;
    hook->option.slots[OPTION_DEFAULT] = (uint32_t)(uintptr_t)hooked_default;
    hook->option.slots[OPTION_ITEM] = (uint32_t)(uintptr_t)hooked_item;
    hook->option.slots[OPTION_PUSH] = (uint32_t)(uintptr_t)hooked_push;
    vtable_hook_copy(&hook->segment, segment, SEGMENT_SLOTS);
    hook->segment.slots[SEGMENT_BUILD] = (uint32_t)(uintptr_t)hooked_build;
    return 1;
}

void sdu_options_hook_walk(const sdu_hook *hook, uint32_t list, uint32_t delta,
                           enum sdu_options_walk walk)
{
    const uint32_t option = (uint32_t)(uintptr_t)hook->option.slots;
    const uint32_t segment = (uint32_t)(uintptr_t)hook->segment.slots;
    uint32_t holders = 0;
    const int count = explore_list_holders(list, &holders);
    for (int i = 0; i < count; ++i)
    {
        const uint32_t holder = memory_word(holders + 4u * (uint32_t)i);
        const uint32_t object = explore_holder_object(holder);
        const uint32_t delegate = explore_holder_delegate(holder, delta);
        uint32_t at = 0;
        uint32_t from = 0;
        uint32_t to = 0;
        if (walk != SDU_OPTIONS_HOOK_OPTIONS && object != 0 &&
            memory_word(object) == SEGMENTS_VTABLE_ELF + delta)
        {
            at = object + SEGMENT_AT;
            from = walk == SDU_OPTIONS_RESTORE ? segment : hook->segment.original;
            to = walk == SDU_OPTIONS_RESTORE ? hook->segment.original : segment;
        }
        else if (walk != SDU_OPTIONS_HOOK_SEGMENTS && delegate != 0)
        {
            at = delegate + OPTION_AT;
            from = walk == SDU_OPTIONS_RESTORE ? option : hook->option.original;
            to = walk == SDU_OPTIONS_RESTORE ? hook->option.original : option;
        }
        if (at != 0 && memory_word(at) == from)
        {
            memory_set_word(at, to);
        }
    }
}
