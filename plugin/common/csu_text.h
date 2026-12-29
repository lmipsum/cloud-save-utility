// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The text helpers sysPrxForUser's functions (sys_prx_for_user.h) do not cover, as the modules
 * link no C library: an append that stops at its room, a search, and the numbers' fixed formats,
 * as no source tells which of printf's formats _sys_snprintf takes.
 */

#ifndef CSU_TEXT_H
#define CSU_TEXT_H

#include <stddef.h>
#include <stdint.h>

/** The hex digits of a 32-bit word, as csu_text_put_hex writes it. */
#define CSU_HEX_DIGITS 8
/** The most decimal digits of a 32-bit word. */
#define CSU_DECIMAL_DIGITS_MAX 10

/**
 * Appends a text to another, as much of it as fits with the closing NUL.
 * @param text the text appended to
 * @param length the text's length
 * @param room the text's buffer bytes
 * @param part the text to append, NUL-ended
 * @return the text's new length
 */
size_t csu_text_append(char *text, size_t length, size_t room, const char *part);

/**
 * Whether a text of a length, which need not be NUL-ended, is a NUL-ended one exactly.
 * @param text the text, of which length bytes are read
 * @param length the text's bytes
 * @param expected the NUL-ended text it is compared with
 */
int csu_text_equals_n(const char *text, size_t length, const char *expected);

/**
 * Where a NUL-ended text first has another in it; an empty one is at its start.
 * @return the place; NULL when it is not in it
 */
const char *csu_text_find(const char *text, const char *part);

/** Whether a NUL-ended text has another in it; an empty one is in any. */
int csu_text_contains(const char *text, const char *part);

/**
 * Writes a word as CSU_HEX_DIGITS lower-case hex digits at a text's end, without a NUL. The caller
 * makes sure the digits fit.
 * @return the text's new length
 */
size_t csu_text_put_hex(char *text, size_t length, uint32_t value);

/**
 * Appends a number in decimal, with the closing NUL, when it fits whole.
 * @param text the text appended to
 * @param length the text's length
 * @param room the text's buffer bytes
 * @param value the number
 * @param digits the fewest digits: leading zeros make up the rest
 * @return the text's new length; unchanged when the number does not fit
 */
size_t csu_text_put_decimal(char *text, size_t length, size_t room, uint32_t value, int digits);

/**
 * Reads CSU_HEX_DIGITS lower-case hex digits as a word.
 * @param text the digits; only the first CSU_HEX_DIGITS bytes are read
 * @param valid cleared when they are not all hex digits, else left as it is
 * @return the word; 0 when the digits are not valid
 */
uint32_t csu_text_get_hex(const char *text, int *valid);

#endif
