// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * explore_plugin (ELF addresses; the words the hook relies on are checked against 4.82/4.88 as
 * sdu_hook.h says, the others' firmware is not recorded): the app's own lists' rows are module
 * items (vtable 0x27daf8, factory 0x8b838; only their constructors 0x8b200 and 0x8b7e0 and
 * destructor 0x8b294 name the vtable, none compares it). Their builder (+0x44, 0x8b88c), as the
 * row's PhXmItem is made or taken for another row on a scroll, clears it (PhXmItem::Clear, the look
 * with it), keeps it at +0x38 and asks for the texture of the "icon" attribute's file; when it
 * arrives, explore_plugin's update timer (0x1f4bc, in paf's job) hands it to the row's +0x30
 * (0x8b534, through 0x75328), which lays the icon out in a near-square box (part 0x64 by metrics
 * 0x10f and 0x115) and the texts by 0x69 = 0x12e. A save row of the Saved Data Utility gets style
 * 0x4e = 7 and 0x69 = 0x924 from its builder (0x11e158) and, as its ICON0 arrives (0x11bcb8), the
 * wide box of metrics 0x112 and 0x118, which the Options menu's form then grows.
 *
 * The app's game folders are folder items (vtable 0x27cf18, its <Query class="type:x-xmb/
 * folder-pixmap">), whose builder (+0x44, 0x85318) and arrival (+0x30, 0x84b38) do as the module
 * item's, the PhXmItem at +0x38. The Saved Data Utility's folder of a game's saves is a GameList
 * item (vtable 0x281750) of type 0x1e or 0x1f: its builder (0xe5f04) sets style 0x4e = 9 and
 * 0x69 = 0x132; with no icon the frame of texture slot 3 is item_tex_ps3sd_folder, its part 0x68
 * by metrics 0x10c and 0x10b (0xe3e50), the icon's slots 0 and 0xe empty (0xe3ba8); as a save's
 * icon arrives (0xe6434) the frame is item_tex_plain_folder and the icon's part 0x64 is sized by
 * the image's aspect at +0x80 of the arrival's request: 188 wide when it is 16:9 or wider, else
 * 106 high (metrics 0x50000, the size given).
 */
#include "xmb_row_look_hook.h"

#include <stddef.h>
#include <stdint.h>

#include "explore_command.h"
#include "explore_entry.h"
#include "explore_items.h"
#include "explore_query.h"
#include "firmware_code_check.h"
#include "group_icon.h"
#include "list_files.h"
#include "vsh_memory.h"
#include "vsh_plugins.h"
#include "widget_look.h"
#include "xmb_list.h"

/**
 * @name The module and folder items of the overview
 * Their vtables (ELF), slot counts, the arrival's (+0x30) and builder's (+0x44) slots, the offset
 * where both keep the PhXmItem, and the attribute naming the icon's file.
 * @{
 */
#define ROW_VTABLE_ELF 0x27daf8u
#define ROW_SLOTS 25
/** The 25 slots end where the class's next vtable's two words are, its interface's at +0x28. */
#define ROW_NEXT_AT 0x28u
#define ROW_ARRIVAL 12
#define ROW_BUILD 17
#define ROW_WIDGET 0x38u
#define ROW_ICON_FILE "icon"
#define FOLDER_VTABLE_ELF 0x27cf18u
#define FOLDER_SLOTS 28
/** @} */
/**
 * @name The Saved Data Utility's folder of a game's saves (GameList, type 0x1e or 0x1f)
 * Its style and texts' metric, its frame's texture slot, part, metrics and textures, its icon's
 * texture slots and size metric (the overview).
 * @{
 */
#define GROUP_STYLE_VALUE 9
#define GROUP_TEXTS_METRIC 0x132
#define GROUP_FRAME_SLOT 3
#define GROUP_FRAME_PART 0x68
#define GROUP_FRAME_WIDTH_METRIC 0x10c
#define GROUP_FRAME_HEIGHT_METRIC 0x10b
#define GROUP_FRAME_EMPTY "item_tex_ps3sd_folder"
#define GROUP_FRAME_FRAMING "item_tex_plain_folder"
#define GROUP_ICON_SLOT 0
#define GROUP_ICON_SHADOW_SLOT 0xe
#define GROUP_ICON_SIZE_METRIC 0x50000
/** @} */
/** An ICON0's own aspect, 320 by 176, for an icon that arrived before the hook. */
#define ICON0_ASPECT (320.0f / 176.0f)
/**
 * @name The arrival's request
 * The image's aspect, a float, and the image, 0 when it did not load, as explore_plugin's getter of
 * the image reads it.
 * @{
 */
#define REQUEST_ASPECT 0x80u
#define REQUEST_IMAGE 0x84u
#define REQUEST_IMAGE_GETTER_ELF 0x761a4u
/** @} */
/**
 * @name The GameList folder's builder, frame and arrival
 * ELF addresses; their code is checked.
 * @{
 */
#define GROUP_BUILD_ELF 0xe5f04u
#define GROUP_FRAME_ELF 0xe3e50u
#define GROUP_ARRIVAL_ELF 0xe6434u
/** @} */
/**
 * @name The Saved Data Utility's save row
 * Its style, its texts' metric and its ICON0's box.
 * @{
 */
#define SDU_STYLE 0x4e
#define SDU_STYLE_VALUE 7
#define SDU_TEXTS_STYLE 0x69
#define SDU_TEXTS_METRIC 0x924
#define SDU_ICON_PART 0x64
#define SDU_ICON_WIDTH_METRIC 0x112
#define SDU_ICON_HEIGHT_METRIC 0x118
#define SDU_ARRIVAL_ELF 0x11bcb8u
/** @} */
/** The module item's slots' functions as traced, each in a descriptor. */
static const uint32_t kRowCode[ROW_SLOTS] = {
    0x8b288u, 0x8b1f4u, 0x71fa4u, 0x7205cu, 0x72074u, 0x749b4u, 0x752e0u, 0x720d4u, 0x8b758u,
    0x8bd9cu, 0x72104u, 0x72108u, 0x8b534u, 0x72780u, 0x8bfa4u, 0x8bdf0u, 0x8be00u, 0x8b88cu,
    0x8b738u, 0x8b6b8u, 0x8be30u, 0x8be3cu, 0x8b630u, 0x8b2fcu, 0x8b444u};
/**
 * The module item's arrival: its PhXmItem at +0x38 ("lwz r3, 0x38(r31)"), laid out by part 0x64,
 * metrics 0x10f and 0x115, and 0x69 = 0x12e.
 */
static const firmware_code_check_word kRowArrival[] = {
    {0x3c, 0x807f0038u, FIRMWARE_CODE_CHECK_WHOLE}, {0x68, 0x38800064u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x70, 0x38a0010fu, FIRMWARE_CODE_CHECK_WHOLE}, {0x74, 0x38c00115u, FIRMWARE_CODE_CHECK_WHOLE},
    {0xa4, 0x38800069u, FIRMWARE_CODE_CHECK_WHOLE}, {0xa8, 0x38a0012eu, FIRMWARE_CODE_CHECK_WHOLE}};
/**
 * The builder takes the row in r3 and its PhXmItem in r4 ("mr r29, r3", "mr r31, r4") and keeps
 * the PhXmItem at +0x38 ("stw r31, 0x38(r29)").
 */
static const firmware_code_check_word kRowBuild[] = {
    {0x0c, 0x7c7d1b78u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x24, 0x7c9f2378u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x3c, 0x93fd0038u, FIRMWARE_CODE_CHECK_WHOLE}};
/** The Saved Data Utility's save builder: style 0x4e = 7 and 0x69 = 0x924. */
static const firmware_code_check_word kSduBuild[] = {
    {0xb4, 0x3880004eu, FIRMWARE_CODE_CHECK_WHOLE},
    {0xb8, 0x38a00007u, FIRMWARE_CODE_CHECK_WHOLE},
    {0xc0, 0x812900a8u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x110, 0x38800069u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x114, 0x38a00924u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x11c, 0x812900ecu, FIRMWARE_CODE_CHECK_WHOLE}};
/** The folder item's slots' functions as traced; its arrival and builder are checked as the module
 * item's. */
static const uint32_t kFolderCode[FOLDER_SLOTS] = {
    0x84fd4u, 0x84ef0u, 0x71fa4u, 0x7205cu, 0x72074u, 0x749b4u, 0x752e0u,
    0x720d4u, 0x8523cu, 0x8bd9cu, 0x72104u, 0x84dd4u, 0x84b38u, 0x72780u,
    0x8bfa4u, 0x8bdf0u, 0x8be00u, 0x85318u, 0x858ccu, 0x8be24u, 0x8be30u,
    0x8be3cu, 0x84ae8u, 0x84cf4u, 0x84c88u, 0x84c34u, 0x84af8u, 0x84b1cu};
static const firmware_code_check_word kFolderArrival[] = {
    {0x3c, 0x807f0038u, FIRMWARE_CODE_CHECK_WHOLE}, {0x70, 0x38800064u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x78, 0x38a0010fu, FIRMWARE_CODE_CHECK_WHOLE}, {0x84, 0x38c00115u, FIRMWARE_CODE_CHECK_WHOLE},
    {0xac, 0x38800069u, FIRMWARE_CODE_CHECK_WHOLE}, {0xb0, 0x38a0012eu, FIRMWARE_CODE_CHECK_WHOLE}};
static const firmware_code_check_word kFolderBuild[] = {
    {0x0c, 0x7c7d1b78u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x20, 0x7c9e2378u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x38, 0x93dd0038u, FIRMWARE_CODE_CHECK_WHOLE}};
/**
 * The Saved Data Utility's folder of a game's saves: its builder's style 0x4e = 9 and 0x69 =
 * 0x132, its frame's part 0x68 by metrics 0x10c and 0x10b, its arrival's aspect at +0x80 and
 * icon part 0x64 by metrics 0x50000.
 */
static const firmware_code_check_word kGroupBuild[] = {
    {0x8c, 0x38a00009u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x90, 0x3880004eu, FIRMWARE_CODE_CHECK_WHOLE},
    {0x2a8, 0x38a00132u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x2ac, 0x38800069u, FIRMWARE_CODE_CHECK_WHOLE}};
static const firmware_code_check_word kGroupFrame[] = {
    {0x1f4, 0x38800068u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x200, 0x38a0010cu, FIRMWARE_CODE_CHECK_WHOLE},
    {0x204, 0x38c0010bu, FIRMWARE_CODE_CHECK_WHOLE}};
static const firmware_code_check_word kGroupArrival[] = {
    {0x6e0, 0xc3ff0080u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x7f0, 0x38800064u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x7f4, 0x3ca00005u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x7fc, 0x3cc00005u, FIRMWARE_CODE_CHECK_WHOLE}};
/** The image getter's "lwz r31,0x84(r3)". */
static const firmware_code_check_word kRequestImage[] = {
    {0x10, 0x83e30084u, FIRMWARE_CODE_CHECK_WHOLE}};
/** The Saved Data Utility's ICON0 arrival: part 0x64 by metrics 0x112 and 0x118. */
static const firmware_code_check_word kSduArrival[] = {
    {0x4c8, 0x83a900f0u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x4e0, 0x38800064u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x4e8, 0x38a00112u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x4f0, 0x38c00118u, FIRMWARE_CODE_CHECK_WHOLE},
    {0x4f4, 0x38e00000u, FIRMWARE_CODE_CHECK_WHOLE}};

/**
 * @name The item slots the hook wraps
 * A texture's arrival, and the PhXmItem's build.
 * @{
 */
typedef void (*arrival_slot)(void *row, int32_t kind, void *request);
typedef uint64_t (*row_build_slot)(void *row, void *widget);
/** @} */

/**
 * Lays one of the app's save rows out as the Saved Data Utility lays its own out: the wide ICON0
 * box, which the Options menu's form grows as the utility's, and the texts beside it.
 * @param widget the row's PhXmItem
 */
static void look_like_sdu(void *widget)
{
    widget_set_style(widget, SDU_STYLE, SDU_STYLE_VALUE);
    widget_set_style_with_float(widget, SDU_TEXTS_STYLE, SDU_TEXTS_METRIC, 0.0f);
    widget_set_part_layout(widget, SDU_ICON_PART, SDU_ICON_WIDTH_METRIC, SDU_ICON_HEIGHT_METRIC, 0);
}

/**
 * Gives one of the app's hooked save rows the Saved Data Utility's look, when the row keeps that
 * PhXmItem: one it no longer keeps may be another row's by now.
 * @param row the hooked row
 * @param widget the PhXmItem explore_plugin laid out just before
 */
static void row_like_sdu(const void *row, uint32_t widget)
{
    if (explore_in_heap(widget) && memory_word((uint32_t)(uintptr_t)row + ROW_WIDGET) == widget)
    {
        look_like_sdu((void *)(uintptr_t)widget);
    }
}

/**
 * The hooked arrival slot of one of the app's save rows: explore_plugin's own, which lays the row
 * out as its module items, then the Saved Data Utility's look, in the same call, so that no frame
 * shows the row's own.
 * @param row the hooked row
 * @param kind passed on
 * @param request passed on
 */
static void hooked_arrival(void *row, int32_t kind, void *request)
{
    sdu_hook *hook = sdu_hook_of(row, offsetof(sdu_hook, row.slots));
    ((arrival_slot)vtable_hook_slot(hook->row.original, ROW_ARRIVAL))(row, kind, request);
    row_like_sdu(row, memory_word((uint32_t)(uintptr_t)row + ROW_WIDGET));
}

/**
 * The hooked build slot of one of the app's save rows' PhXmItem: explore_plugin's own, which
 * clears the PhXmItem's look, then the Saved Data Utility's, so that the frames until the icon's
 * texture arrives show the utility's look too.
 * @param row the hooked row
 * @param widget the PhXmItem built
 * @return what the original left in r3, should a caller read it
 */
static uint64_t hooked_row_build(void *row, void *widget)
{
    sdu_hook *hook = sdu_hook_of(row, offsetof(sdu_hook, row.slots));
    const uint64_t built =
        ((row_build_slot)vtable_hook_slot(hook->row.original, ROW_BUILD))(row, widget);
    row_like_sdu(row, (uint32_t)(uintptr_t)widget);
    return built;
}

/**
 * Lays one of the app's game folders out as the Saved Data Utility lays its folder of a game's
 * saves out: framed as a folder, with a save's icon in it sized by its aspect, or empty.
 * @param widget the folder's PhXmItem
 * @param aspect the icon's width by its height; 0 when the folder has none
 */
static void look_like_group(void *widget, float aspect)
{
    widget_set_style(widget, SDU_STYLE, GROUP_STYLE_VALUE);
    widget_set_style_with_float(widget, SDU_TEXTS_STYLE, GROUP_TEXTS_METRIC, 0.0f);
    widget_set_plugin_texture(widget, VSH_EXPLORE_PLUGIN,
                              aspect > 0.0f ? GROUP_FRAME_FRAMING : GROUP_FRAME_EMPTY,
                              GROUP_FRAME_SLOT);
    widget_set_part_layout(widget, GROUP_FRAME_PART, GROUP_FRAME_WIDTH_METRIC,
                           GROUP_FRAME_HEIGHT_METRIC, 0);
    widget_set_texture(widget, NULL, GROUP_ICON_SHADOW_SLOT);
    if (aspect <= 0.0f)
    {
        widget_set_texture(widget, NULL, GROUP_ICON_SLOT);
        return;
    }
    const group_icon_size size = group_icon_size_of(aspect);
    widget_set_part_layout_sized(widget, SDU_ICON_PART, GROUP_ICON_SIZE_METRIC,
                                 GROUP_ICON_SIZE_METRIC, 0, size.width, size.height);
}

/**
 * The aspect a game folder's icon has: 0 when its row shows none of a file.
 * @param folder the folder item
 * @param arrived the aspect of the image that arrived; 0 when none did, and an ICON0's is taken
 */
static float folder_aspect(uint32_t folder, float arrived)
{
    const char *icon = explore_item_attribute(folder, ROW_ICON_FILE);
    if (icon == NULL || icon[0] == '\0')
    {
        return 0.0f;
    }
    return arrived > 0.0f ? arrived : ICON0_ASPECT;
}

/**
 * Gives one of the app's hooked game folders the Saved Data Utility's look, when the folder keeps
 * that PhXmItem.
 * @param folder the hooked folder item
 * @param widget the PhXmItem explore_plugin laid out just before
 * @param arrived the aspect of the image that arrived; 0 when none did
 */
static void folder_like_group(const void *folder, uint32_t widget, float arrived)
{
    const uint32_t at = (uint32_t)(uintptr_t)folder;
    if (explore_in_heap(widget) && memory_word(at + ROW_WIDGET) == widget)
    {
        look_like_group((void *)(uintptr_t)widget, folder_aspect(at, arrived));
    }
}

/**
 * The hooked arrival slot of one of the app's game folders: explore_plugin's own, then the look.
 * @param folder the hooked folder item
 * @param kind passed on
 * @param request the arrival's request, which holds the image and its aspect
 */
static void hooked_folder_arrival(void *folder, int32_t kind, void *request)
{
    sdu_hook *hook = sdu_hook_of(folder, offsetof(sdu_hook, folder.slots));
    ((arrival_slot)vtable_hook_slot(hook->folder.original, ROW_ARRIVAL))(folder, kind, request);
    const uint32_t at = (uint32_t)(uintptr_t)request;
    const float arrived = explore_in_heap(at) && memory_word(at + REQUEST_IMAGE) != 0
                              ? *(const volatile float *)(uintptr_t)(at + REQUEST_ASPECT)
                              : 0.0f;
    folder_like_group(folder, memory_word((uint32_t)(uintptr_t)folder + ROW_WIDGET), arrived);
}

/**
 * The hooked build slot of one of the app's game folders' PhXmItem: explore_plugin's own, then the
 * look.
 * @param folder the hooked folder item
 * @param widget the PhXmItem built
 * @return what the original left in r3
 */
static uint64_t hooked_folder_build(void *folder, void *widget)
{
    sdu_hook *hook = sdu_hook_of(folder, offsetof(sdu_hook, folder.slots));
    const uint64_t built =
        ((row_build_slot)vtable_hook_slot(hook->folder.original, ROW_BUILD))(folder, widget);
    folder_like_group(folder, (uint32_t)(uintptr_t)widget, 0.0f);
    return built;
}

int xmb_row_look_hook_check_rows(sdu_hook *hook, uint32_t delta)
{
    const uint32_t row = ROW_VTABLE_ELF + delta;
    const uint32_t *arrival = explore_code(kRowCode[ROW_ARRIVAL]);
    const uint32_t *build = explore_code(kRowCode[ROW_BUILD]);
    const uint32_t *sdu_build = explore_code(SDU_BUILD_ELF);
    const uint32_t *sdu_arrival = explore_code(SDU_ARRIVAL_ELF);
    if (arrival == NULL || build == NULL || sdu_build == NULL || sdu_arrival == NULL ||
        !vtable_hook_as_traced(row, delta, 0, kRowCode, ROW_SLOTS) ||
        memory_word(row + 4u * ROW_SLOTS) != (uint32_t)-ROW_NEXT_AT ||
        memory_word(row + 4u * ROW_SLOTS + 4u) != 0 ||
        !firmware_code_check_matches(arrival, kRowArrival,
                                     sizeof kRowArrival / sizeof kRowArrival[0]) ||
        !firmware_code_check_matches(build, kRowBuild, sizeof kRowBuild / sizeof kRowBuild[0]) ||
        !firmware_code_check_matches(sdu_build, kSduBuild,
                                     sizeof kSduBuild / sizeof kSduBuild[0]) ||
        !firmware_code_check_matches(sdu_arrival, kSduArrival,
                                     sizeof kSduArrival / sizeof kSduArrival[0]))
    {
        return 0;
    }
    vtable_hook_copy(&hook->row, row, ROW_SLOTS);
    hook->row.slots[ROW_ARRIVAL] = (uint32_t)(uintptr_t)hooked_arrival;
    hook->row.slots[ROW_BUILD] = (uint32_t)(uintptr_t)hooked_row_build;
    return 1;
}

int xmb_row_look_hook_check_folders(sdu_hook *hook, uint32_t delta)
{
    const uint32_t folder = FOLDER_VTABLE_ELF + delta;
    const uint32_t *arrival = explore_code(kFolderCode[ROW_ARRIVAL]);
    const uint32_t *build = explore_code(kFolderCode[ROW_BUILD]);
    const uint32_t *group_build = explore_code(GROUP_BUILD_ELF);
    const uint32_t *group_frame = explore_code(GROUP_FRAME_ELF);
    const uint32_t *group_arrival = explore_code(GROUP_ARRIVAL_ELF);
    const uint32_t *image_getter = explore_code(REQUEST_IMAGE_GETTER_ELF);
    if (arrival == NULL || build == NULL || group_build == NULL || group_frame == NULL ||
        group_arrival == NULL || image_getter == NULL ||
        !vtable_hook_as_traced(folder, delta, 0, kFolderCode, FOLDER_SLOTS) ||
        memory_word(folder + 4u * FOLDER_SLOTS) != (uint32_t)-ROW_NEXT_AT ||
        memory_word(folder + 4u * FOLDER_SLOTS + 4u) != 0 ||
        !firmware_code_check_matches(arrival, kFolderArrival,
                                     sizeof kFolderArrival / sizeof kFolderArrival[0]) ||
        !firmware_code_check_matches(build, kFolderBuild,
                                     sizeof kFolderBuild / sizeof kFolderBuild[0]) ||
        !firmware_code_check_matches(group_build, kGroupBuild,
                                     sizeof kGroupBuild / sizeof kGroupBuild[0]) ||
        !firmware_code_check_matches(group_frame, kGroupFrame,
                                     sizeof kGroupFrame / sizeof kGroupFrame[0]) ||
        !firmware_code_check_matches(group_arrival, kGroupArrival,
                                     sizeof kGroupArrival / sizeof kGroupArrival[0]) ||
        !firmware_code_check_matches(image_getter, kRequestImage,
                                     sizeof kRequestImage / sizeof kRequestImage[0]))
    {
        return 0;
    }
    vtable_hook_copy(&hook->folder, folder, FOLDER_SLOTS);
    hook->folder.slots[ROW_ARRIVAL] = (uint32_t)(uintptr_t)hooked_folder_arrival;
    hook->folder.slots[ROW_BUILD] = (uint32_t)(uintptr_t)hooked_folder_build;
    return 1;
}

/**
 * Which of the app's own lists a list is, by its URL's file.
 * @param list one of explore_plugin's open lists
 * @return LIST_FILE_NONE for another list
 */
static enum list_file app_list(uint32_t list)
{
    char url[EXPLORE_URL_MAX];
    size_t at = 0;
    size_t length = 0;
    return explore_query_list_text(list, url, sizeof url) ? list_file_in_url(url, &at, &length)
                                                          : LIST_FILE_NONE;
}

/**
 * The copy of its vtable one of the app's rows gets: the module item's for a save row whose icon is
 * a file, an ICON0; the folder item's for a game's folder. A list's URL names the file of the row
 * it was opened from, so the game folders are the folders of the list the menu's Cloud Storage row
 * opens, the menu's file's (measured on RPCS3, 4.88.2 firmware).
 * @param hook the hook
 * @param row the row's item
 * @param file the list's file (app_list)
 * @return the copy's slots' address; 0 for a row the hook leaves as it is
 */
static uint32_t row_copy(const sdu_hook *hook, uint32_t row, enum list_file file)
{
    const uint32_t vtable = memory_word(row);
    if (hook->folders_traced && file == LIST_FILE_MENU && vtable == hook->folder.original)
    {
        return (uint32_t)(uintptr_t)hook->folder.slots;
    }
    if (!hook->rows_traced || vtable != hook->row.original)
    {
        return 0;
    }
    const char *icon = explore_item_attribute(row, ROW_ICON_FILE);
    return icon != NULL && icon[0] != '\0' ? (uint32_t)(uintptr_t)hook->row.slots : 0;
}

/**
 * A hooked row's PhXmItem, if it is the widget of the row's place in one of explore_plugin's
 * PhXmLists: the row keeps it from its build on, which may have been for an earlier list.
 * @param row the row's item
 * @param place the row's place in its list
 * @param xmb_lists_now the PhXmLists shown now (xmb_lists)
 * @param xmb_list_count their count
 * @return NULL when it is none
 */
static void *row_widget(uint32_t row, int place, void *const *xmb_lists_now, int xmb_list_count)
{
    const uint32_t widget = memory_word(row + ROW_WIDGET);
    for (int l = 0; widget != 0 && l < xmb_list_count; ++l)
    {
        if ((uint32_t)(uintptr_t)xmb_list_item(xmb_lists_now[l], place) == widget)
        {
            return (void *)(uintptr_t)widget;
        }
    }
    return NULL;
}

/**
 * Hooks the save rows and game folders of one of the app's lists (row_copy). A row whose texture
 * came before the hook is laid out at once; one still waiting is laid out by its arrival.
 * @param hook the hook
 * @param list one of explore_plugin's open lists
 * @param file the list's file (app_list)
 */
static void hook_rows_of(const sdu_hook *hook, uint32_t list, enum list_file file)
{
    void *xmb_lists_now[XMB_LISTS_MAX];
    int xmb_list_count = -1;
    uint32_t holders = 0;
    const int count = explore_list_holders(list, &holders);
    for (int i = 0; i < count; ++i)
    {
        const uint32_t holder = memory_word(holders + 4u * (uint32_t)i);
        const uint32_t row = explore_holder_object(holder);
        if (row == 0 ||
            (memory_word(row) != hook->row.original && memory_word(row) != hook->folder.original))
        {
            continue;
        }
        const uint32_t copy = row_copy(hook, row, file);
        if (copy == 0)
        {
            continue;
        }
        memory_set_word(row, copy);
        if (xmb_list_count < 0)
        {
            xmb_list_count = xmb_lists(xmb_lists_now, XMB_LISTS_MAX);
        }
        void *widget = row_widget(row, i, xmb_lists_now, xmb_list_count);
        if (widget != NULL && copy == (uint32_t)(uintptr_t)hook->folder.slots)
        {
            look_like_group(widget, folder_aspect(row, 0.0f));
        }
        else if (widget != NULL)
        {
            look_like_sdu(widget);
        }
    }
}

void xmb_row_look_hook_round(const sdu_hook *hook)
{
    uint32_t lists[EXPLORE_LISTS_MAX];
    const int count = explore_query_level_lists(0, lists, EXPLORE_LISTS_MAX);
    for (int l = 0; l < count; ++l)
    {
        const enum list_file file = app_list(lists[l]);
        if (file != LIST_FILE_NONE)
        {
            hook_rows_of(hook, lists[l], file);
        }
    }
}

void xmb_row_look_hook_restore(const sdu_hook *hook, uint32_t list)
{
    const uint32_t row = (uint32_t)(uintptr_t)hook->row.slots;
    const uint32_t folder = (uint32_t)(uintptr_t)hook->folder.slots;
    uint32_t holders = 0;
    const int count = explore_list_holders(list, &holders);
    for (int i = 0; i < count; ++i)
    {
        const uint32_t holder = memory_word(holders + 4u * (uint32_t)i);
        const uint32_t object = explore_holder_object(holder);
        if (object == 0)
        {
            continue;
        }
        const uint32_t vtable = memory_word(object);
        if (vtable == folder)
        {
            memory_set_word(object, hook->folder.original);
        }
        else if (vtable == row)
        {
            memory_set_word(object, hook->row.original);
        }
    }
}
