// SPDX-License-Identifier: GPL-3.0-or-later
// Small text helpers; the modules link no C library that would have them.

#ifndef CSU_TEXT_H
#define CSU_TEXT_H

#include <stddef.h>
#include <stdint.h>

// A word as csu_text_put_hex writes it.
#define CSU_HEX_DIGITS 8
// A word's most decimal digits.
#define CSU_DECIMAL_DIGITS_MAX 10

/** A NUL-ended text's length. */
size_t csu_text_length(const char *text);

/**
 * Appends a text to another, as much of it as fits with the closing NUL.
 * @param length the other text's length
 * @param room the other text's buffer bytes
 * @return the other text's new length
 */
size_t csu_text_append(char *text, size_t length, size_t room, const char *part);

/** Two NUL-ended texts' order, as strcmp gives it: below 0, 0 or above 0. */
int csu_text_order(const char *a, const char *b);

/** Whether two NUL-ended texts are the same. */
int csu_text_equals(const char *a, const char *b);

/**
 * Whether a text of a length, which need not be NUL-ended, is a NUL-ended one exactly.
 * @param length the first text's bytes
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
 * Whether a NUL-ended text starts with another.
 * @param length receives the other's length when it does; NULL for none
 */
int csu_text_starts_with(const char *text, const char *start, size_t *length);

/**
 * Writes a word as CSU_HEX_DIGITS lower-case hex digits, without a NUL.
 * @return the text's new length
 */
size_t csu_text_put_hex(char *text, size_t length, uint32_t value);

/**
 * Appends a number in decimal, with the closing NUL, when it fits whole.
 * @param digits the fewest digits: leading zeros make up the rest
 * @return the text's new length; unchanged when the number does not fit
 */
size_t csu_text_put_decimal(char *text, size_t length, size_t room, uint32_t value, int digits);

/**
 * Reads CSU_HEX_DIGITS hex digits as a word.
 * @param valid cleared when they are not all hex digits
 */
uint32_t csu_text_get_hex(const char *text, int *valid);

#endif
