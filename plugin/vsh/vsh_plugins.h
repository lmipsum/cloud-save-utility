// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH's plugins and pages the modules find by name, and the interfaces they ask them for, as
 * the 4.82/4.88 vsh.self names them.
 */

#ifndef CSU_VSH_PLUGINS_H
#define CSU_VSH_PLUGINS_H

/** The plugin of the XMB's columns and lists. */
#define VSH_EXPLORE_PLUGIN "explore_plugin"
/** The plugin of a game that runs, the app's own as well. */
#define VSH_GAME_PLUGIN "game_plugin"
/** The plugin of the XMB's frame around the lists, with its bar of categories. */
#define VSH_XMB_PLUGIN "xmb_plugin"
/** xmb_plugin's page, which stays up as long as the XMB. */
#define VSH_XMB_PAGE "page_xmb"
/** xmb_plugin's interface 'XMB2'. */
#define VSH_XMB2_INTERFACE 0x584d4232
/** The interface 'ACT0' the XMB gets a row's action through; entry 0 runs the action. */
#define VSH_ACTION_INTERFACE 0x41435430

/** ACT0's entry 0, as the XMB calls it with a row's module_action. */
typedef void (*vsh_action_run)(const char *action);

#endif
