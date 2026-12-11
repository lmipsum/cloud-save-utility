// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * ps3_savedata_plugin (4.82/4.88, ELF addresses) asks whether to overwrite through 0x3b480:
 * - after "Overwrite and Save" (its 0x18304, 0x1845c) with
 *   msg_if_overwrite_savedata_will_lost_sure_ask, or its _plural_ask when "Apply to All" is
 *   ticked, "%1" the destination's name (0x3b3fc);
 * - as its copy of one save finds the save at the destination (its copy job's kind 1, 0x843c and
 *   0x86d8), with msg_same_savedata_overwrite_ask.
 *
 * Its dialog has type 0xa with Yes and No. As the dialog lays out (0x3cdf4), the plugin adds the
 * source's and the destination's medium and name, and an arrow between them, to the dialog's base
 * plane, as the constants below place them. Its media table (0x7ae40) gives:
 * - this PS3's saves item_tex_ps3_icon and msg_ps3;
 * - a USB device explore_plugin's item_tex_usb_connection and msg_usb_id, "%1" the device's title
 *   as its row has it (0x3b29c);
 * - Online Storage explore_plugin's item_tex_online_storage.
 * Here the cloud has the app's picture of the cloud (CSU_CLOUD_PICTURE), decoded at its own size as
 * the save plugin decodes a thumbnail (image_surface.h), and CLOUD_STORAGE_NAME. explore_plugin's
 * textures are taken from its loaded view, as the system takes them; the save plugin's are read
 * from its RCO (sdu_images.h). The planes are paf::PhPlane, as the system's, which draws a texture
 * whole at the plane's size. The system adds the PS Plus icon beside Online Storage's (0x3d0e8);
 * the cloud here has none.
 *
 * The system never deletes the scrolls of its names: they go with no reference kept, and so do
 * the scrolls here. The names the system gives its widgets (0x1127c) are left out, as nothing
 * finds them. The system hides the base plane first, as its own dialog lays out before it shows.
 * vsh::MessageDialog has already shown itself once it is open, and hiding its base plane then hid
 * the dialog and the page's other dialogs for good (measured on RPCS3), so that step is left out.
 *
 * The system's dialog is its own (0x5aca0, through 0x55814 with no room), with Yes and No under
 * its text and the widgets under them. vsh::MessageDialog has Yes and No at its foot, under the
 * room it leaves for the widgets. So the question opens with room of the widgets' height
 * (vsh::MessageDialog's open with room, as explore_plugin's ELF 0x5fb60 opens it), and its layout
 * function moves Yes and No up to the room's place (overwrite_layout.h) each time the dialog lays
 * itself out, as each layout puts them back at its foot. The widgets go where the system places
 * them, by the metrics alone, on the base plane, whose middle stays put however many lines the
 * text has (measured on RPCS3), as the system's dialog's does.
 */
#include "overwrite_dialog.h"

#include <stddef.h>
#include <stdint.h>

#include "cloud_storage_name.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "flow_images.h"
#include "heap_address_file.h"
#include "image_surface.h"
#include "layout_metric.h"
#include "menu_text.h"
#include "overwrite_layout.h"
#include "paf.h"
#include "paf_surface.h"
#include "save_thumbnail.h"
#include "sdu_images.h"
#include "utf8.h"
#include "vsh_plugins.h"
#include "vsh_types.h"
#include "vshcommon.h"
#include "vtable.h"
#include "widget_look.h"
#include "widget_text.h"

/**
 * @name The widgets' layout
 * The widgets as the system's layout (ps3_savedata_plugin ELF 0x3cdf4) adds them, each placed by
 * layout word 3 on all three axes and an offset by the layout metrics:
 * - the source's and the destination's medium, each a plane (0x290 bytes from paf_new) of its
 *   medium's texture in slot 0, sized by words 0xd0f and 0xd10, at (-/+ metric 0xd13, 0xd0e);
 * - the source's name at (-0xd13, 0xd11), "Save Destination: " (msg_save_destination) at
 *   (+0xd13, 0xd11) and the destination's name a line under it, at 0xd11 less the metrics of the
 *   texts' height word and of 0xa0; each a text (0x2a4 bytes) sized by words 0xd12 and 0x14,
 *   style 0 at 0x14 and 0.0, styles 0x12 at 0x40 and 0x31 at 0, style flags 0x2e at 0 and 0x30 at
 *   1, style 0x2d at 0xa0; the names scroll (vsh::ScrollText, on the base plane, started);
 * - the arrow, tex_backup_arrow, sized by words 0xd16 and 0xd17, at (0, 0xd0e).
 * @{
 */
#define PLANE_BYTES 0x290
#define TEXT_BYTES 0x2a4
#define TEXTURE_SLOT 0
#define TEXT_PART 0
#define PLACE_WORD 3
#define MEDIUM_WIDTH_WORD 0xd0f
#define MEDIUM_HEIGHT_WORD 0xd10
#define MEDIUM_Y_METRIC 0xd0e
#define SIDE_X_METRIC 0xd13
#define TEXT_Y_METRIC 0xd11
#define TEXT_WIDTH_WORD 0xd12
#define TEXT_HEIGHT_WORD 0x14
#define LINE_GAP_METRIC 0xa0
#define ARROW_WIDTH_WORD 0xd16
#define ARROW_HEIGHT_WORD 0xd17
/** @} */
#define USB_TEXTURE "item_tex_usb_connection"
/** explore_plugin's album icon, for when the app's picture of the cloud cannot be decoded. */
#define CLOUD_TEXTURE "tex_album_icon"
/**
 * @name The texts' styles
 * The texts' styles, as the system sets them, in its order; what each does is not traced.
 * @{
 */
#define TEXT_FLOAT_STYLE 0
#define TEXT_FLOAT_STYLE_VALUE 0x14
#define TEXT_STYLE_FIRST 0x12
#define TEXT_STYLE_FIRST_VALUE 0x40
#define TEXT_STYLE_SECOND 0x31
#define TEXT_STYLE_SECOND_VALUE 0
#define TEXT_FLAG_FIRST 0x2e
#define TEXT_FLAG_FIRST_VALUE 0
#define TEXT_FLAG_SECOND 0x30
#define TEXT_FLAG_SECOND_VALUE 1
#define TEXT_STYLE_LAST 0x2d
#define TEXT_STYLE_LAST_VALUE 0xa0
/** @} */
#define NAME_UNITS 64
/** A USB device's name holds its title: BATCH_DEVICE_BYTES of UTF-8 take as many units at most. */
#define SOURCE_NAME_UNITS (NAME_UNITS + BATCH_DEVICE_BYTES)
#define USB_NUMBER_BYTES (DESTINATION_USB_DIGITS + 1)
/**
 * @name vsh::MessageDialog's mbox
 * vsh::MessageDialog, as vsh.self uses it. vsh.self is a fixed-address executable, so the
 * addresses are run-time addresses; the firmware version they were traced on is not recorded. The
 * dialog keeps its mbox at +0 (0x344df0); the mbox is 0x108 bytes (0x3899d8). The mbox keeps the
 * height of the dialog's text, room and buttons at +0xc (0x386ebc), its buttons' widgets from
 * +0xa8 to +0xac (0x3863cc, 0x3870a8) and its style at +0xec. The style's word +0x14 is the layout
 * word of the gap between two buttons (0x386468). The dialog places its buttons from the top of
 * that height (0x38708c), and the room from the middle of it (0x38658c).
 * @{
 */
#define DIALOG_MBOX 0
#define MBOX_BYTES 0x108
#define MBOX_HEIGHT 0xc
#define MBOX_BUTTONS_BEGIN 0xa8
#define MBOX_BUTTONS_END 0xac
#define MBOX_STYLE 0xec
#define STYLE_BUTTON_GAP 0x14
/** @} */
#define BUTTONS 2
#define FIRST_BUTTON 0

static const menu_label kOverwrite = {"msg_if_overwrite_savedata_will_lost_sure_ask", 0};
static const menu_label kOverwriteAll = {"msg_if_overwrite_savedata_will_lost_sure_plural_ask", 0};
static const menu_label kSameName = {"msg_same_savedata_overwrite_ask", 0};
static const menu_label kSaveDestination = {"msg_save_destination", 0};
static const menu_label kPs3 = {"msg_ps3", 0};
static const menu_label kUsbDevice = {"msg_usb_id", 0};

/** The widgets' parent and the metrics they are placed by. */
typedef struct
{
    void *base;
    layout_metrics sizes;
} dialog_layout;

/** The height the widgets take, from the top of the media to the foot of the lowest text. */
typedef struct
{
    float top;
    float bottom;
} dialog_span;

/** A metric of the layout. */
static float metric(const dialog_layout *layout, uint32_t id)
{
    return layout_metric(&layout->sizes, id);
}

/** Where the system places the destination's name: a line and a gap under "Save Destination: ". */
static float destination_name_y(const dialog_layout *layout)
{
    return metric(layout, TEXT_Y_METRIC) - metric(layout, TEXT_HEIGHT_WORD) -
           metric(layout, LINE_GAP_METRIC);
}

/** Widens a span to hold a widget centred at y of a height. */
static void hold(dialog_span *span, float y, float height)
{
    const float half = height * 0.5f;
    span->top = y + half > span->top ? y + half : span->top;
    span->bottom = y - half < span->bottom ? y - half : span->bottom;
}

/** The span of the widgets as the system places them (the arrow is within the media's). */
static dialog_span widgets_span(const dialog_layout *layout)
{
    const float medium_y = metric(layout, MEDIUM_Y_METRIC);
    const float line = metric(layout, TEXT_HEIGHT_WORD);
    dialog_span span = {medium_y, medium_y};
    hold(&span, medium_y, metric(layout, MEDIUM_HEIGHT_WORD));
    hold(&span, metric(layout, TEXT_Y_METRIC), line);
    hold(&span, destination_name_y(layout), line);
    return span;
}

/** The destination's name, the cloud's. */
static void destination_name(unsigned short *units, size_t room)
{
    utf16_from_utf8(CLOUD_STORAGE_NAME, units, room);
}

/** A text of the RCO, copied; empty when it is missing. */
static void copy_text(const menu_label *label, unsigned short *units, size_t room)
{
    utf16_copy(units, room, menu_text(label));
}

/** The source's name: this PS3's, or a USB device's by its title, or by its number without one. */
static void source_name(const batch_flow *flow, unsigned short *units, size_t room)
{
    const destination *source = &flow->source;
    if (source->kind == DESTINATION_USB && flow->source_device[0] != '\0')
    {
        unsigned short title[BATCH_DEVICE_BYTES];
        utf16_from_utf8(flow->source_device, title, BATCH_DEVICE_BYTES);
        menu_text_with_value(&kUsbDevice, title, units, room);
        return;
    }
    if (source->kind == DESTINATION_USB)
    {
        char number[USB_NUMBER_BYTES];
        number[0] = '\0';
        csu_text_put_decimal(number, 0, sizeof number, source->number, DESTINATION_USB_DIGITS);
        menu_text_with_number(&kUsbDevice, number, units, room);
        return;
    }
    copy_text(&kPs3, units, room);
}

void overwrite_dialog_text(const batch_flow *flow, unsigned short *units, size_t room)
{
    if (flow->kind == BATCH_UPLOAD_SAVE)
    {
        copy_text(&kSameName, units, room);
        return;
    }
    unsigned short name[NAME_UNITS];
    destination_name(name, NAME_UNITS);
    menu_text_with_value(flow->apply_to_all ? &kOverwriteAll : &kOverwrite, name, units, room);
}

/** A plane on the base plane; NULL when there was no room for it. */
static void *add_plane(const dialog_layout *layout)
{
    void *plane = paf_new(PLANE_BYTES);
    if (plane != NULL)
    {
        PhPlane_ctor(plane, layout->base, NULL);
    }
    return plane;
}

/** Sizes and places a plane, as the system does once its texture is set. */
static void place_plane(void *plane, int width_word, int height_word, float x, float y)
{
    widget_set_layout_size(plane, width_word, height_word, 0, 0.0f, 0.0f);
    widget_set_layout_position(plane, PLACE_WORD, PLACE_WORD, PLACE_WORD, x, y);
}

/** A medium's plane of an explore_plugin texture; empty when its view lacks the texture. */
static void add_explore_medium(const dialog_layout *layout, const char *texture, float x)
{
    void *plane = add_plane(layout);
    if (plane == NULL)
    {
        csu_log("medium image left out");
        return;
    }
    if (!widget_set_plugin_texture(plane, VSH_EXPLORE_PLUGIN, texture, TEXTURE_SLOT))
    {
        csu_log("medium texture not in explore_plugin's view");
    }
    place_plane(plane, MEDIUM_WIDTH_WORD, MEDIUM_HEIGHT_WORD, x, metric(layout, MEDIUM_Y_METRIC));
}

/** A medium's plane of a surface; none when the surface is NULL. */
static void add_surface_medium(const dialog_layout *layout, void *surface, float x)
{
    void *plane = surface != NULL ? add_plane(layout) : NULL;
    if (plane == NULL)
    {
        csu_log("medium image left out");
        return;
    }
    widget_set_texture(plane, surface, TEXTURE_SLOT);
    place_plane(plane, MEDIUM_WIDTH_WORD, MEDIUM_HEIGHT_WORD, x, metric(layout, MEDIUM_Y_METRIC));
}

/** The cloud's plane: the app's picture of it, else explore_plugin's album icon. */
static void add_cloud_medium(const batch_flow *flow, const dialog_layout *layout, void *pool,
                             float x)
{
    void *heap = flow_image_heap(flow->view);
    void *picture = heap != NULL ? image_surface_load_whole(CSU_CLOUD_PICTURE, heap, pool) : NULL;
    if (picture == NULL)
    {
        csu_log("cloud picture not decoded");
        add_explore_medium(layout, CLOUD_TEXTURE, x);
        return;
    }
    add_surface_medium(layout, picture, x);
    surface_release(picture);
}

/** Starts a scroll of a text, as the system scrolls its names. */
static void scroll_text(const dialog_layout *layout, void *text)
{
    void *scroll = vsh_new(SCROLL_TEXT_BYTES);
    if (scroll == NULL)
    {
        csu_log("name scroll left out");
        return;
    }
    ScrollText_ctor(scroll, layout->base, text, 0);
    ScrollText_Start(scroll);
}

/** A text on the base plane, styled and placed as the system's; NULL when there was no room. */
static void *add_text(const dialog_layout *layout, const unsigned short *units, float x, float y)
{
    void *text = paf_new(TEXT_BYTES);
    if (text == NULL)
    {
        csu_log("dialog text left out");
        return NULL;
    }
    PhText_ctor(text, layout->base, NULL);
    widget_set_layout_size(text, TEXT_WIDTH_WORD, TEXT_HEIGHT_WORD, 0, 0.0f, 0.0f);
    widget_set_style_with_float(text, TEXT_FLOAT_STYLE, TEXT_FLOAT_STYLE_VALUE, 0.0f);
    widget_set_style(text, TEXT_STYLE_FIRST, TEXT_STYLE_FIRST_VALUE);
    widget_set_style(text, TEXT_STYLE_SECOND, TEXT_STYLE_SECOND_VALUE);
    widget_set_style_flag(text, TEXT_FLAG_FIRST, TEXT_FLAG_FIRST_VALUE);
    widget_set_style_flag(text, TEXT_FLAG_SECOND, TEXT_FLAG_SECOND_VALUE);
    widget_set_style(text, TEXT_STYLE_LAST, TEXT_STYLE_LAST_VALUE);
    widget_set_layout_position(text, PLACE_WORD, PLACE_WORD, PLACE_WORD, x, y);
    widget_set_text(text, TEXT_PART, units);
    return text;
}

/** A name on the base plane, scrolling. */
static void add_name(const dialog_layout *layout, const unsigned short *units, float x, float y)
{
    void *text = add_text(layout, units, x, y);
    if (text != NULL)
    {
        scroll_text(layout, text);
    }
}

/** The texts: the source's name, and where the save goes with the destination's name under it. */
static void add_texts(const batch_flow *flow, const dialog_layout *layout)
{
    const float side = metric(layout, SIDE_X_METRIC);
    const float y = metric(layout, TEXT_Y_METRIC);
    unsigned short source[SOURCE_NAME_UNITS];
    source_name(flow, source, SOURCE_NAME_UNITS);
    add_name(layout, source, -side, y);
    const unsigned short *save_destination = menu_text(&kSaveDestination);
    if (save_destination != NULL)
    {
        add_text(layout, save_destination, side, y);
    }
    unsigned short name[NAME_UNITS];
    destination_name(name, NAME_UNITS);
    add_name(layout, name, side, destination_name_y(layout));
}

float overwrite_dialog_room(void)
{
    dialog_layout layout;
    if (!layout_metrics_find(&layout.sizes, LAYOUT_SIZES))
    {
        return 0.0f;
    }
    const dialog_span span = widgets_span(&layout);
    return span.top - span.bottom;
}

/** The dialog's Yes and No, the layout word of the gap between them, and the dialog's height. */
typedef struct
{
    void *buttons[BUTTONS];
    uint32_t gap_word;
    float height;
} dialog_row;

/**
 * The dialog's row of Yes and No, as it lays them out.
 * @return 0 unless there are the two, where the traced mbox keeps them
 */
static int dialog_row_find(const void *dialog, dialog_row *row)
{
    const uint32_t mbox = object_word(dialog, DIALOG_MBOX);
    if (!heap_address_file_valid(mbox, MBOX_BYTES))
    {
        return 0;
    }
    const void *box = (const void *)(uintptr_t)mbox;
    const uint32_t begin = object_word(box, MBOX_BUTTONS_BEGIN);
    const uint32_t end = object_word(box, MBOX_BUTTONS_END);
    const uint32_t style = object_word(box, MBOX_STYLE);
    // The style may be the VSH's own data, not its heap: only its alignment is checked.
    if (end - begin != BUTTONS * sizeof(uint32_t) || !heap_address_file_valid(begin, end - begin) ||
        style == 0 || (style & (sizeof(uint32_t) - 1)) != 0)
    {
        return 0;
    }
    for (int i = 0; i < BUTTONS; ++i)
    {
        const uint32_t button = object_word((const void *)(uintptr_t)begin, (uint32_t)i * 4);
        if (!heap_address_file_valid(button, sizeof(uint32_t)))
        {
            return 0;
        }
        row->buttons[i] = (void *)(uintptr_t)button;
    }
    row->gap_word = object_word((const void *)(uintptr_t)style, STYLE_BUTTON_GAP);
    row->height = *(const float *)((const char *)box + MBOX_HEIGHT);
    return 1;
}

/**
 * Adds the copy's source and destination and the arrow to the dialog, where the system places
 * them; their images are made in the pool.
 */
static void add_widgets(const batch_flow *flow, const dialog_layout *layout, void *pool)
{
    void *images[SDU_IMAGE_COUNT];
    sdu_images_load(pool, images);
    const float side = metric(layout, SIDE_X_METRIC);
    if (flow->source.kind == DESTINATION_USB)
    {
        add_explore_medium(layout, USB_TEXTURE, -side);
    }
    else
    {
        add_surface_medium(layout, images[SDU_IMAGE_PS3], -side);
    }
    add_cloud_medium(flow, layout, pool, side);
    add_texts(flow, layout);
    void *arrow = images[SDU_IMAGE_ARROW] != NULL ? add_plane(layout) : NULL;
    if (arrow != NULL)
    {
        widget_set_texture(arrow, images[SDU_IMAGE_ARROW], TEXTURE_SLOT);
        place_plane(arrow, ARROW_WIDTH_WORD, ARROW_HEIGHT_WORD, 0.0f,
                    metric(layout, MEDIUM_Y_METRIC));
    }
    else
    {
        csu_log("arrow left out");
    }
    for (int i = 0; i < SDU_IMAGE_COUNT; ++i)
    {
        surface_release(images[i]);
    }
}

void overwrite_dialog_on_room(message_dialog_room room, void *data)
{
    // The open flow, not a pointer kept by the dialog, which may lay out again after its flow.
    batch_flow *flow = batch_flow_open();
    if (flow == NULL || flow->ended || flow->overwrite.dialog == NULL ||
        (uint32_t)(uintptr_t)data != flow->overwrite.number)
    {
        return;
    }
    dialog_row row;
    dialog_layout layout;
    layout.base = MessageDialog_GetBasePlane(flow->overwrite.dialog);
    void *pool = flow_image_pool(flow);
    if (layout.base == NULL || pool == NULL || !layout_metrics_find(&layout.sizes, LAYOUT_SIZES) ||
        !dialog_row_find(flow->overwrite.dialog, &row))
    {
        csu_log("overwrite dialog not laid out");
        flow->overwrite.dialog = NULL;
        return;
    }
    const float widths[BUTTONS] = {widget_label_width(row.buttons[0]),
                                   widget_label_width(row.buttons[1])};
    const float heights[BUTTONS] = {widget_label_height(row.buttons[0]),
                                    widget_label_height(row.buttons[1])};
    const float height = heights[0] > heights[1] ? heights[0] : heights[1];
    const dialog_span span = widgets_span(&layout);
    const float row_y =
        overwrite_layout_buttons_y(room.y, room.height, span.top - span.bottom, height);
    const float row_width = widths[0] + layout_word(row.gap_word, 0.0f) + widths[1];
    // The room's place is from the middle of the dialog's height, the buttons' from its top.
    const float buttons_y = row_y - row.height * 0.5f;
    for (int i = 0; i < BUTTONS; ++i)
    {
        widget_set_layout_position(
            row.buttons[i], PLACE_WORD, PLACE_WORD, PLACE_WORD,
            overwrite_layout_button_x(row_width, widths[i], i == FIRST_BUTTON), buttons_y);
    }
    if (!flow->overwrite.laid_out)
    {
        flow->overwrite.laid_out = 1;
        add_widgets(flow, &layout, pool);
    }
}
