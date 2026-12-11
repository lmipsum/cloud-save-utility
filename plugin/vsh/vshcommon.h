// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH's vshcommon library, as the plugin modules import it by NID (its stubs/ exports.yml):
 * vsh::OptionMenu, the side menu of the XMB's Triangle, which is one menu for the whole XMB and
 * keeps the open menu's state, whichever view opened it; the system's dialogs; the screen's button
 * hints; and the system's way of showing a size.
 *
 * The option menu, the dialogs and the button hints change paf widgets, so they are called in
 * paf's job (paf.h). Addresses: vsh.self is loaded where its ELF says, so its addresses are
 * run-time ones; those of explore_plugin, ps3_savedata_plugin and basic_plugins are ELF addresses
 * of the sprx, which is relocated when loaded. Their firmware is not recorded.
 */

#ifndef CSU_VSHCOMMON_H
#define CSU_VSHCOMMON_H

#include "vsh_types.h"

/**
 * Opens a view's page as the option menu, as explore_plugin opens its "expage_menu".
 * @param view the view whose page is opened
 * @param page the page's RCO name
 * @param planes the page's planes, one per menu level; the menu may keep the array
 * @param style explore_plugin's 0x4b4, whose meaning is not known
 * @param sized_levels explore_plugin's 1: each level sizes itself to its lists, so a level
 *        shrinks beside a child level it opens (vsh.self 0x349774, 0x34a198); the menu then shows
 *        once its lists are laid out, not at once
 * @param layout_metric explore_plugin's 0
 * @param label_type explore_plugin's 0x100
 * @param plane_count the planes' count
 * @param layout explore_plugin's NULL
 * @return 0 when it opened
 */
int OptionMenu_Open(int view, const char *page, const char *const *planes, int style,
                    int sized_levels, int layout_metric, int label_type, int plane_count,
                    void *layout);
/** Closes the option menu that a view's page shows. */
int OptionMenu_Close(int view, const char *page, void *unused);
/** Sets the open menu's row count and selected row; list_type 0 is the lower list. */
int OptionMenu_SetItemNum(int count, int list_type, int selected);
/** One of the open menu's lists: level 0 is the first; list_type 0 lower, 1 upper. */
void *OptionMenu_GetMenuList(int level, int list_type);
/**
 * Opens a child level of the open menu on another of its page's planes, as explore_plugin opens
 * its submenus: with the style it passed OptionMenu_Open, the byte it passed as Open's
 * layout_metric, Open's label type, no layout, then -1, -1.
 * @return 0 when it opened
 */
int OptionMenu_OpenChild(int view, const char *plane, int style, int layout_flag, int label_type,
                         void *layout, int a6, int a7);
/** Closes the open menu's deepest child level; 0 when it closed. */
int OptionMenu_CloseChild(int view);
/** The open menu's current level: 0 for the first. */
int OptionMenu_GetLevel(void);

/**
 * vsh::MessageDialog's open, as ps3_savedata_plugin asks its delete question: a dialog on a page's
 * widget with a text. The dialog deletes itself once it has faded out after an answer
 * (MessageDialog_SetDeleteHandler).
 * @param parent the page's widget the dialog opens on
 * @param text a VSH std::wstring, which the dialog copies
 * @param type 0 for Yes and No
 * @param on_answer called as on_answer(result, data), result 0 for Yes, as the dialog starts to
 *        fade out
 * @param icon ps3_savedata_plugin's 5
 * @param buttons ps3_savedata_plugin's 1
 * @param data handed to on_answer
 * @param a7 ps3_savedata_plugin's 0x64, whose meaning is not known
 * @return the dialog; NULL when it did not open
 */
void *MessageDialog_Open(void *parent, const void *text, int type, void *on_answer, int icon,
                         int buttons, void *data, int a7);
/**
 * vsh::MessageDialog::HideDelete: takes an open dialog away, as its answer does: it fades out and
 * is deleted once faded.
 */
void MessageDialog_HideDelete(void *dialog);
/**
 * vsh::MessageDialog::SetDeleteHandler: has handler(data) called as the dialog is deleted, its
 * widgets and their textures gone. ps3_savedata_plugin opens its next dialog only once the last
 * has gone (its 0x3b7d0).
 */
void MessageDialog_SetDeleteHandler(void *dialog, void (*handler)(void *data), void *data);
/**
 * vsh::MessageDialog::GetBasePlane: the plane the dialog's contents are on, where
 * ps3_savedata_plugin adds its own widgets to a dialog; NULL without.
 */
void *MessageDialog_GetBasePlane(void *dialog);

/** The room a dialog opened with MessageDialog_OpenAt has under its text, on its base plane. */
typedef struct
{
    float x;
    float y;
    float height;
} message_dialog_room;

/**
 * vsh::MessageDialog's open with room under the text, as ps3_savedata_plugin opens the message of
 * its conflict page (type 0x11, icon 0xb, no buttons, no layout, then NULL and 0x64) and
 * explore_plugin a dialog of its own (0x5fb60: its layout function, its data after the room). A
 * room above 0 lifts the text by half of it; one of 0 or less adds none. The layout function, if
 * any, gets the room and the data (explore_plugin's 0x5f444).
 */
void *MessageDialog_OpenAt(void *parent, const void *text, int type, void *on_answer, int icon,
                           int buttons, void (*on_layout)(message_dialog_room room, void *data),
                           float room, void *data, long a10);
/** vsh::MessageDialog::SetBgAlpha: the alpha of the dialog's dark background. */
void MessageDialog_SetBgAlpha(void *dialog, float alpha);

/**
 * The bytes of a vsh::ScrollText, which scrolls a text that is wider than its box. The Saved Data
 * Utility scrolls its selection page's sub-title so (ps3_savedata_plugin's 0x25bc0: 0x50 bytes
 * from new, constructed on the page and the text).
 */
#define SCROLL_TEXT_BYTES 0x50
/** vshcommon_CA3CBF5D, vsh::ScrollText's constructor: the text's parent, the text, and 0. */
void ScrollText_ctor(void *scroll, void *parent, void *text, int zero);
/** vsh::ScrollText's destructor, which leaves the block to delete. */
void ScrollText_dtor(void *scroll);
/** vsh::ScrollText::Start: scrolls the text when it is wider than its box. */
void ScrollText_Start(void *scroll);
/** vsh::ScrollText::Stop: the text stands at its start again. */
void ScrollText_Stop(void *scroll);

/** Shows or hides the Back (O) hint of the screen's button navigation. */
int ShowButtonNavigation_Back(int show);
/** Shows or hides the Enter (X) hint of the screen's button navigation. */
int ShowButtonNavigation_Enter(int show);
/**
 * Sets the Enter hint's word.
 * @param returned receives the word it had, a std::wstring, which the caller frees; the system's
 *        message dialog (msgdialog_plugin, basic_plugins.sprx 0xd240) keeps it as it opens and
 *        sets it again as it closes (0xd03c)
 * @param text the new word, UTF-16, NUL-ended
 */
void SetButtonNavigationString_Enter(vsh_wstring *returned, const unsigned short *text);
/** Sets the Back hint's word, as SetButtonNavigationString_Enter. */
void SetButtonNavigationString_Back(vsh_wstring *returned, const unsigned short *text);
/** The system's "Enter", in its language. */
const unsigned short *GetString_Enter(void);
/** The system's "Back", in its language. */
const unsigned short *GetString_Back(void);

/**
 * vsh::FormatFileSizeString: a size given in KB as the system shows sizes, such as "1.2 MB".
 * @param text receives it, NUL-ended
 * @param units the text's room in UTF-16 units, without the NUL
 * @param kilobytes the size
 */
void FormatFileSizeString_KB(unsigned short *text, int units, unsigned int kilobytes);

#endif
