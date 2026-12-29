// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The system's "Options" guide by a focused XMB row that has a Triangle menu: xmb_plugin shows it a
 * second after a row asks for it, in the VSH's operation guide box, for three seconds.
 */

#ifndef CSU_OPTION_GUIDE_H
#define CSU_OPTION_GUIDE_H

/**
 * Asks xmb_plugin for the guide of the row the focus just moved to, as explore_plugin asks for its
 * own rows', or for none, which drops one asked for or shown. In paf's job (the info panel's
 * timer, xmb_row_panel.h). Does nothing on code other than the traced (option_guide.c).
 * @param shown nonzero to ask for the guide, 0 to drop it
 */
void option_guide_ask(int shown);

#endif
