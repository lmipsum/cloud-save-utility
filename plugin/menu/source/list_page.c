// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * ps3_savedata_plugin (4.82/4.88, ELF addresses) around its list dialog: the frame (its 0x1f4c8) is
 * a vsh::MessageDialog of type 3 with an empty text, icon 0, buttons 1 and 0x64, its background
 * made clear; once the dialog is ready (0x2050c) it shows the Enter and Back hints and fades the
 * texts of every row but the focused one; its buttons get explore_plugin's button image and focus
 * image in texture slots 0 and 2; the sum of the sizes is formatted by vsh::FormatFileSizeString
 * (0x26150). Before its delete question (0x2010c) it fades the list dialog and its focused row's
 * labels (0x16660) out at once, the prompt, the count and the size out in 200 ms, and shows the
 * first ticked save: for one, its title, date and size in text_single_* (0x25c34); for more,
 * explore_plugin's msg_savedata_count_value with the count and the sizes' sum in text_select_num
 * and text_select_data_size (0x26024), with the thumbnail's stack. The question replaces the
 * frame's dialog, which comes back after O (0x1e938).
 */
#include "list_page.h"

#include <stddef.h>
#include <stdint.h>

#include "button_hints.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "list_dialog.h"
#include "local_saves.h"
#include "menu_text.h"
#include "paf.h"
#include "save_thumbnail.h"
#include "select_row_info.h"
#include "sys_prx_for_user.h"
#include "vsh_plugins.h"
#include "vsh_types.h"
#include "vshcommon.h"
#include "widget_look.h"
#include "widget_text.h"
#include "xmb_backdrop.h"

#define TEXT_PART 0
#define FRAME_TYPE 3
#define FRAME_ICON 0
#define FRAME_BUTTONS 1
#define FRAME_LAST 0x64
#define FRAME_BACKGROUND_ALPHA 0.0f
#define OTHER_ROWS_LABEL_ALPHA 0.0f
#define LABEL_FADE_MILLISECONDS 200.0f
/**
 * ps3_savedata_plugin's copy pages dim the prompt and the list dialog to this under a message
 * (their 0x3438 after each message they open, as 0x90b0) and bring them back to 1 (0x34c0).
 */
#define DIMMED_ALPHA 0.3f
#define UNDIMMED_ALPHA 1.0f
#define HIDDEN_ALPHA 0.0f
/** The delete question fades the list dialog out and back in at once. */
#define DIALOG_FADE_MILLISECONDS 0.0f
/**
 * @name The buttons' images
 * A widget's image, and a button's image when it has the focus: explore_plugin gives the buttons
 * it makes in code tex_button and tex_button_focus in these slots and turns on style 0x22 of those
 * parts (its ELF 0x14748..0x148d0), without which the focus image does not show. explore_plugin's
 * shadow in slot 3 is left out: set on these buttons, it covers them in black, and the system's
 * buttons show no such shadow.
 * @{
 */
#define IMAGE_SLOT 0
#define BUTTON_FOCUS_SLOT 2
#define BUTTON_PART_SHOWN_STYLE 0x22
/** @} */
/**
 * @name OK's looks
 * ps3_savedata_plugin's OK while nothing is ticked (its 0x22d70): its label's colours, styles
 * 0x32 and 0x33 of part 1, a 0.25 grey, and its flag 0x10 cleared; white and set once a save is.
 * @{
 */
#define OK_LABEL_PART 1
#define OK_LABEL_COLOUR_STYLE 0x32
#define OK_LABEL_COLOUR_STYLE_TOO 0x33
#define OK_GREY 0.25f
#define OK_WHITE 1.0f
#define OK_FLAG 0x10u
/** @} */
/** Room for "<ticked>/<all>". */
#define COUNT_BYTES 24
#define SIZE_UNITS 16
#define COUNT_DIGITS 1

/**
 * @name The page's texts
 * The page's widgets, as csu_menu.json names them after ps3_savedata_plugin's.
 * @{
 */
#define PROMPT_TEXT "text_info"
#define COUNT_TEXT "text_select_info"
#define SIZE_TEXT "text_select_size"
/** @} */

/** A button of the panel and its label, which explore_plugin has in the system's language. */
typedef struct
{
    const char *widget;
    menu_label label;
} panel_button;

static const panel_button kPanelButtons[] = {
    {LIST_PAGE_SELECT_ALL, {"msg_select_all", 1}},
    {LIST_PAGE_CLEAR_ALL, {"msg_deselect_all", 1}},
    {LIST_PAGE_OK, {"msg_fix", 1}},
};

/** A save's texts on the page, in the conflict page's order, and the texts of more saves. */
static const char *const kSaveTexts[] = {"text_single_title", "text_single_create_date",
                                         "text_single_data_size"};
static const char *const kSavesTexts[] = {"text_select_num", "text_select_data_size"};
#define SAVE_TEXTS (sizeof kSaveTexts / sizeof kSaveTexts[0])
/** The place of the size among kSaveTexts. */
#define SAVE_SIZE_TEXT 2
#define SAVES_TEXTS (sizeof kSavesTexts / sizeof kSavesTexts[0])

/**
 * The Saved Data Utility words a count of saves with explore_plugin's text for one, whatever the
 * count.
 */
static const menu_label kSaveCount = {"msg_savedata_count_value", 1};

/** Sets a text widget's text from UTF-8; a missing widget is logged. */
static void set_widget_utf8(int view, const char *name, const char *text)
{
    void *widget = View_FindWidget(view, name);
    if (widget == NULL)
    {
        csu_log(name);
        return;
    }
    widget_set_utf8(widget, TEXT_PART, text);
}

/**
 * The dialog is ready: the XMB's list faded out again, the hints, and only the focused row with
 * its texts.
 * @param unused unused
 * @param unused_too unused
 * @param user the flow
 * @return 1, which lets the dialog go on
 */
static int on_ready(int unused, void *unused_too, void *user)
{
    (void)unused;
    (void)unused_too;
    batch_flow *flow = batch_flow_live(user);
    if (flow == NULL)
    {
        return 1;
    }
    flow->dialog_ready = 1;
    batch_flow_hide_xmb_list(flow);
    button_hints_show(BACK_HINT_BACK);
    void *list = list_page_dialog_list(flow);
    if (list != NULL)
    {
        PhXmList_SetOtherLabelAlpha(list, OTHER_ROWS_LABEL_ALPHA, LABEL_FADE_MILLISECONDS, 0.0f);
    }
    return 1;
}

/** The frame's lines, an empty dialog with a clear background; NULL when it did not open. */
static void *open_frame(int view)
{
    view_page_open(view, CSU_FRAME_PAGE);
    void *parent = View_FindWidget(view, CSU_FRAME_PAGE);
    const vsh_wstring empty = {0, {{0}}, 0, VSH_WSTRING_IN_PLACE};
    void *frame = parent != NULL ? MessageDialog_Open(parent, &empty, FRAME_TYPE, NULL, FRAME_ICON,
                                                      FRAME_BUTTONS, NULL, FRAME_LAST)
                                 : NULL;
    if (frame != NULL)
    {
        MessageDialog_SetBgAlpha(frame, FRAME_BACKGROUND_ALPHA);
    }
    return frame;
}

void list_page_open(int view, enum xmb_backdrop backdrop)
{
    xmb_backdrop_set(backdrop);
    view_page_open(view, CSU_LIST_PAGE);
    if (View_PageRoot(view, CSU_LIST_PAGE) == NULL)
    {
        csu_log("list page not built");
    }
}

int list_page_open_dialog(batch_flow *flow, const char *name, enum list_dialog_style style,
                          const char *const *uris, uint32_t uri_count, const unsigned short *prompt,
                          const list_page_dialog_keys *keys)
{
    if (uri_count == 0 || uri_count > LIST_DIALOG_URIS)
    {
        return 0;
    }
    void *prompt_widget = View_FindWidget(flow->view, PROMPT_TEXT);
    if (prompt_widget != NULL && prompt != NULL)
    {
        widget_set_text(prompt_widget, TEXT_PART, prompt);
    }
    flow->frame = open_frame(flow->view);
    _sys_memcpy(flow->list.uris, uris, uri_count * sizeof *uris);
    flow->list.uri_count = uri_count;
    _sys_memset(flow->list.callbacks, 0, sizeof flow->list.callbacks);
    list_dialog_set_callback(&flow->list, LIST_DIALOG_ON_PUSH, (const void *)keys->push);
    list_dialog_set_callback(&flow->list, LIST_DIALOG_ON_BACK, (const void *)keys->back);
    list_dialog_set_callback(&flow->list, LIST_DIALOG_ON_RIGHT, (const void *)keys->right);
    list_dialog_set_callback(&flow->list, LIST_DIALOG_ON_ROW_FOCUS_IN,
                             (const void *)keys->row_focus_in);
    list_dialog_set_callback(&flow->list, LIST_DIALOG_ON_ROW_FOCUS_OUT,
                             (const void *)keys->row_focus_out);
    list_dialog_set_callback(&flow->list, LIST_DIALOG_ON_ROW_MADE, (const void *)keys->row_made);
    list_dialog_set_callback(&flow->list, LIST_DIALOG_ON_ROW_GONE, (const void *)keys->row_gone);
    list_dialog_set_callback(&flow->list, LIST_DIALOG_ON_READY, (const void *)on_ready);
    // Named before it opens, as its ready callback may come before the open returns.
    flow->dialog = name;
    flow->dialog_ready = 0;
    if (!list_dialog_open(name, style, &flow->list, flow))
    {
        list_page_close_dialog(flow);
        return 0;
    }
    return 1;
}

void list_page_close_dialog(batch_flow *flow)
{
    select_row_info_close(flow);
    if (flow->dialog != NULL)
    {
        flow->dialog_ready = 0;
        list_dialog_close(flow->dialog);
        flow->dialog = NULL;
    }
    if (flow->frame != NULL)
    {
        MessageDialog_HideDelete(flow->frame);
        flow->frame = NULL;
    }
    set_widget_utf8(flow->view, PROMPT_TEXT, "");
}

void *list_page_dialog_list(const batch_flow *flow)
{
    return flow->dialog != NULL ? list_dialog_list(flow->dialog) : NULL;
}

/** Fades the prompt to an alpha. */
static void fade_prompt(int view, float alpha)
{
    void *prompt_widget = View_FindWidget(view, PROMPT_TEXT);
    if (prompt_widget != NULL)
    {
        widget_fade_to(prompt_widget, alpha);
    }
}

void list_page_dim_dialog(const batch_flow *flow, int dimmed)
{
    const float alpha = dimmed ? DIMMED_ALPHA : UNDIMMED_ALPHA;
    fade_prompt(flow->view, alpha);
    if (flow->dialog != NULL)
    {
        list_dialog_set_alpha(flow->dialog, alpha);
    }
}

void list_page_show_dialog(batch_flow *flow, int shown)
{
    if (!shown && flow->frame != NULL)
    {
        MessageDialog_HideDelete(flow->frame);
        flow->frame = NULL;
    }
    else if (shown && flow->frame == NULL)
    {
        flow->frame = open_frame(flow->view);
    }
    const float alpha = shown ? UNDIMMED_ALPHA : HIDDEN_ALPHA;
    fade_prompt(flow->view, alpha);
    if (flow->dialog != NULL)
    {
        list_dialog_fade(flow->dialog, shown, DIALOG_FADE_MILLISECONDS);
    }
    // The system's page has the focused row's sub-title in a text of its own, which it fades with
    // the prompt (its 0x23288).
    select_row_info_show(flow, shown);
}

/** Gives a panel button the system's images, its focus image shown when it has the focus. */
static void set_button_look(void *button)
{
    widget_set_plugin_texture(button, VSH_EXPLORE_PLUGIN, "tex_button", IMAGE_SLOT);
    widget_set_plugin_texture(button, VSH_EXPLORE_PLUGIN, "tex_button_focus", BUTTON_FOCUS_SLOT);
    widget_set_part_style(button, IMAGE_SLOT, BUTTON_PART_SHOWN_STYLE, 1);
    widget_set_part_style(button, BUTTON_FOCUS_SLOT, BUTTON_PART_SHOWN_STYLE, 1);
}

/** Makes OK look pushable only while a save is ticked, as the system's does. */
static void show_ok(int view, int pushable)
{
    void *ok = View_FindWidget(view, LIST_PAGE_OK);
    if (ok == NULL)
    {
        return;
    }
    const float shade = pushable ? OK_WHITE : OK_GREY;
    const float colour[4] __attribute__((aligned(16))) = {shade, shade, shade, OK_WHITE};
    widget_set_part_colour_style(ok, OK_LABEL_PART, OK_LABEL_COLOUR_STYLE, colour);
    widget_set_part_colour_style(ok, OK_LABEL_PART, OK_LABEL_COLOUR_STYLE_TOO, colour);
    widget_set_flags(ok, OK_FLAG, pushable);
}

void list_page_show_panel(int view, int shown)
{
    void *plane = View_FindWidget(view, LIST_PAGE_PANEL);
    if (plane == NULL)
    {
        csu_log(LIST_PAGE_PANEL);
        return;
    }
    if (!shown)
    {
        widget_set_shown(plane, 0);
        return;
    }
    for (size_t i = 0; i < sizeof kPanelButtons / sizeof kPanelButtons[0]; ++i)
    {
        void *button = View_FindWidget(view, kPanelButtons[i].widget);
        const unsigned short *label = menu_text(&kPanelButtons[i].label);
        if (button == NULL)
        {
            csu_log(kPanelButtons[i].widget);
            continue;
        }
        if (label != NULL)
        {
            widget_set_text(button, TEXT_PART, label);
        }
        set_button_look(button);
    }
    widget_fade_in(plane);
}

void list_page_show_counts(int view, const save_batch *saves)
{
    char count[COUNT_BYTES] = "";
    unsigned short size[SIZE_UNITS + 1] = {0};
    if (saves != NULL)
    {
        uint32_t kilobytes = 0;
        const uint32_t ticked = save_batch_selected(saves, &kilobytes);
        size_t length = csu_text_put_decimal(count, 0, sizeof count, ticked, COUNT_DIGITS);
        length = csu_text_append(count, length, sizeof count, "/");
        csu_text_put_decimal(count, length, sizeof count,
                             saves->listed != 0 ? saves->listed : saves->count, COUNT_DIGITS);
        FormatFileSizeString_KB(size, SIZE_UNITS, kilobytes);
        show_ok(view, ticked > 0);
    }
    set_widget_utf8(view, COUNT_TEXT, count);
    void *size_widget = View_FindWidget(view, SIZE_TEXT);
    if (size_widget != NULL)
    {
        widget_set_text(size_widget, TEXT_PART, size);
    }
}

/** Empties text widgets of the page. */
static void clear_texts(int view, const char *const *names, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        set_widget_utf8(view, names[i], "");
    }
}

/**
 * A save's title as the page shows it: the batch's, or for an upload's save, which its batch has
 * by its name alone (local_saves.h), its PARAM.SFO's, read as the page shows it.
 */
static const char *shown_title(batch_flow *flow, const batch_save *save)
{
    if (save == NULL)
    {
        return "";
    }
    char savedata[BATCH_FILE_BYTES];
    const size_t length =
        flow->kind == BATCH_UPLOAD_SELECTED && save->title[0] == '\0'
            ? destination_savedata_folder(&flow->source, savedata, sizeof savedata)
            : 0;
    if (length == 0)
    {
        return save->title;
    }
    local_saves_title_of(savedata, save->name, flow->save_title, sizeof flow->save_title);
    return flow->save_title;
}

void list_page_show_save(batch_flow *flow, const batch_save *save)
{
    const char *const texts[SAVE_TEXTS] = {
        shown_title(flow, save), save != NULL ? save->updated : "", save != NULL ? save->size : ""};
    for (size_t i = 0; i < SAVE_TEXTS; ++i)
    {
        set_widget_utf8(flow->view, kSaveTexts[i], texts[i]);
    }
    // A save to copy has its size in kilobytes alone, shown as the system's.
    void *size_widget = View_FindWidget(flow->view, kSaveTexts[SAVE_SIZE_TEXT]);
    if (save != NULL && save->size[0] == '\0' && size_widget != NULL)
    {
        unsigned short size[SIZE_UNITS + 1] = {0};
        FormatFileSizeString_KB(size, SIZE_UNITS, save->kilobytes);
        widget_set_text(size_widget, TEXT_PART, size);
    }
    clear_texts(flow->view, kSavesTexts, SAVES_TEXTS);
    save_thumbnail_show(flow, save);
}

void list_page_show_selected(batch_flow *flow)
{
    uint32_t kilobytes = 0;
    const uint32_t ticked = save_batch_selected(flow->saves, &kilobytes);
    const batch_save *first = save_batch_first_selected(flow->saves);
    if (ticked <= 1)
    {
        list_page_show_save(flow, first);
        return;
    }
    char count[COUNT_BYTES] = "";
    csu_text_put_decimal(count, 0, sizeof count, ticked, COUNT_DIGITS);
    unsigned short count_text[WIDGET_TEXT_UNITS];
    menu_text_with_number(&kSaveCount, count, count_text, WIDGET_TEXT_UNITS);
    unsigned short size[SIZE_UNITS + 1] = {0};
    FormatFileSizeString_KB(size, SIZE_UNITS, kilobytes);
    const unsigned short *const texts[SAVES_TEXTS] = {count_text, size};
    for (size_t i = 0; i < SAVES_TEXTS; ++i)
    {
        void *widget = View_FindWidget(flow->view, kSavesTexts[i]);
        if (widget != NULL)
        {
            widget_set_text(widget, TEXT_PART, texts[i]);
        }
    }
    clear_texts(flow->view, kSaveTexts, SAVE_TEXTS);
    save_thumbnail_show(flow, first);
    save_thumbnail_show_stack(flow);
}
