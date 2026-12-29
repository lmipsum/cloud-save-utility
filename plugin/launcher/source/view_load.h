// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * paf::View::InitParam and its use by xmb_plugin, which loads each of its plugins with
 * View_LoadAsync (4.82/4.88 vsh.self): the launcher loads its views the same way.
 */

#ifndef CSU_VIEW_LOAD_H
#define CSU_VIEW_LOAD_H

#include <stdint.h>

/** What InitParam's constructor sets; the XMB's background covers a view drawn at it. */
#define VIEW_DRAW_PRIORITY_DEFAULT 100

/** A plugin view to load as one of xmb_plugin's. */
typedef struct
{
    /** The view's name, for View_Find(). */
    const char *name;
    /** Its resource file. */
    const char *rco;
    /** Its module file. */
    const char *sprx;
    /** Where paf draws it among the views; explore_plugin's is 0x31. */
    uint32_t draw_priority;
} view_request;

/**
 * Has paf load a view in its job, then call on_loaded with the view, NULL when the load failed.
 * Does not wait for the load: called from the launcher's thread, and from paf's job for the
 * Saved Data Utility's Copy (sdu_options_hook.c). Each call leaves a 0x50-byte block on the VSH's
 * heap (view_load.c).
 * @param request the view and its files
 * @param on_loaded paf's handler, void (void *view), called in paf's job
 * @return 1 when the load was asked for; 0 when not, as the VSH's heap had no room for its names
 */
int view_load(const view_request *request, void *on_loaded);

#endif
