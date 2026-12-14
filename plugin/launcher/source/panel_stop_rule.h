// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * What the launcher's thread does about the info panel's timer as it tears down (xmb_row_panel.h):
 * the timer stops itself at its next call, unless its page went or was made anew.
 */

#ifndef CSU_PANEL_STOP_RULE_H
#define CSU_PANEL_STOP_RULE_H

/** What the launcher's thread does about the info panel's timer as it tears down. */
enum panel_stop
{
    /** No timer of the panel's can call it any more. */
    PANEL_STOP_DONE,
    /** The timer's last call is still to come. */
    PANEL_STOP_WAIT,
    /** The timer is missing on its own page before its last call ran: it is armed again. */
    PANEL_STOP_ARM_AGAIN,
};

/**
 * One look at the info panel's timer (xmb_row_panel.h).
 * @param same_page whether xmb_plugin's page is the one the timer was armed on
 * @param timer_armed whether that page has the timer
 * @param stopped whether the timer's last call ran
 */
enum panel_stop panel_stop_rule(int same_page, int timer_armed, int stopped);

#endif
