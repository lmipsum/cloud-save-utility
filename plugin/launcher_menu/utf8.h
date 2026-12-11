// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The system's texts are UTF-16; notifications and the app's files are UTF-8.
 */

#ifndef CSU_UTF8_H
#define CSU_UTF8_H

#include <stddef.h>

/**
 * Adds a character to a UTF-8 text, when there is room for it and the closing NUL. The NUL itself
 * is not written.
 * @param text the text
 * @param length the text's length
 * @param room the text's buffer bytes
 * @param code the character's code point
 * @return the text's new length
 */
size_t utf8_put(char *text, size_t length, size_t room, unsigned int code);

/**
 * The character a UTF-8 text has at an index; a byte that starts no well-formed character
 * stands for U+FFFD.
 * @param text the text
 * @param length the text's bytes
 * @param index the character's first byte; moves past the character
 * @return the character's code point
 */
unsigned int utf8_next(const char *text, size_t length, size_t *index);

/**
 * Adds a character to a UTF-16 text, as a surrogate pair beyond the first 65536, when there is
 * room for it and the closing NUL. The NUL itself is not written.
 * @param units the text
 * @param length the text's units
 * @param room the text's buffer units
 * @param code the character's code point
 * @return the text's new length
 */
size_t utf16_put(unsigned short *units, size_t length, size_t room, unsigned int code);

/**
 * The character a UTF-16 text has at an index, joining a surrogate pair into one.
 * @param units the text
 * @param count its units
 * @param index the character's first unit; moves past the character
 * @return the character's code point; U+FFFD for a surrogate without its pair
 */
unsigned int utf16_next(const unsigned short *units, size_t count, size_t *index);

/** A NUL-ended UTF-16 text's units, without the NUL. */
size_t utf16_length(const unsigned short *units);

/**
 * Copies a NUL-ended UTF-16 text, NUL-ended, as much as there is room for.
 * @param units receives the copy
 * @param room the copy's buffer units; with none nothing is written
 * @param text the text; NULL copies an empty one
 * @return the copy's length
 */
size_t utf16_copy(unsigned short *units, size_t room, const unsigned short *text);

/**
 * Adds a UTF-16 text to a UTF-8 one, NUL-ended, as much as there is room for: a character that
 * does not fit whole ends the text.
 * @param text the UTF-8 text
 * @param length the UTF-8 text's length
 * @param room the UTF-8 text's buffer bytes; with none the text is left untouched
 * @param units the UTF-16 text, which need not be NUL-ended
 * @param count its units
 * @return the UTF-8 text's new length
 */
size_t utf8_append_utf16(char *text, size_t length, size_t room, const unsigned short *units,
                         size_t count);

/**
 * A NUL-ended UTF-16 text as UTF-8, NUL-ended, as much as there is room for: a character that
 * does not fit whole ends the text.
 * @param units the UTF-16 text
 * @param text receives the UTF-8 text
 * @param room the text's buffer bytes; with none the text is left untouched
 * @return the UTF-8 text's length
 */
size_t utf8_from_utf16(const unsigned short *units, char *text, size_t room);

/**
 * A NUL-ended UTF-8 text as UTF-16, NUL-ended, as much as there is room for: a character that
 * does not fit whole ends the text.
 * @param text the UTF-8 text
 * @param units receives the UTF-16 text
 * @param room the units' room, at least 1
 * @return the UTF-16 text's length
 */
size_t utf16_from_utf8(const char *text, unsigned short *units, size_t room);

/**
 * How much of a UTF-8 text fits a buffer with its closing NUL: a character that does not fit
 * whole, or that the text ends in the middle of, is left out with all that follows it.
 * @param text the text, which need not be NUL-ended
 * @param size its bytes
 * @param room the buffer's bytes, at least 1
 * @return the bytes that fit
 */
size_t utf8_fit(const char *text, size_t size, size_t room);

#endif
