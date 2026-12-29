// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The XMB as a full-screen page's backdrop, as explore_plugin's Information shows it. The save
 * menu's pages set and clear it in paf's job; recovery clears it from the launcher's thread.
 */

#ifndef CSU_XMB_BACKDROP_H
#define CSU_XMB_BACKDROP_H

/** The XMB's looks behind a full-screen page, as xmb_plugin's display mode sets them. */
enum xmb_backdrop
{
    /** explore_plugin's Information: the bar and the columns fade away, the wallpaper stays. */
    XMB_BACKDROP_INFO,
    /** The Saved Data Utility's pages, its delete question among them. */
    XMB_BACKDROP_UTILITY,
    /**
     * The wallpaper alone, without the XMB's items, as behind the Saved Data Utility's question
     * whether a copy of one save overwrites the save already at the destination.
     */
    XMB_BACKDROP_NONE,
};

/**
 * Sets xmb_plugin's display mode. Nothing happens unless xmb_plugin's code is the traced one;
 * the log says so.
 * @param backdrop the look to set
 * @return 1 when xmb_plugin was asked, else 0
 */
int xmb_backdrop_set(enum xmb_backdrop backdrop);

/**
 * Puts the XMB back as it was before a backdrop, as the page that set it does on its close. Each
 * look has its own clearing mask, so clear the look that was set (xmb_backdrop.c).
 * @param backdrop the look that was set
 * @return 1 when xmb_plugin was asked, else 0
 */
int xmb_backdrop_clear(enum xmb_backdrop backdrop);

#endif
