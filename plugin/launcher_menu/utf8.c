// SPDX-License-Identifier: GPL-3.0-or-later
#include "utf8.h"

#define REPLACEMENT 0xFFFDu
#define SURROGATE_HIGH 0xD800u
#define SURROGATE_LOW 0xDC00u
#define SURROGATE_END 0xE000u
#define PLANE_1 0x10000u
#define CODE_MAX 0x10FFFFu

size_t utf8_put(char *text, size_t length, size_t room, unsigned int code)
{
    const size_t bytes = code < 0x80 ? 1 : code < 0x800 ? 2 : code < PLANE_1 ? 3 : 4;
    if (length + bytes >= room)
    {
        return length;
    }
    if (bytes == 1)
    {
        text[length] = (char)code;
        return length + 1;
    }
    // The lead byte's marks by the character's bytes (2, 3 or 4); each continuation byte carries
    // six bits, the lead byte the rest.
    static const unsigned char kLead[] = {0, 0, 0xC0, 0xE0, 0xF0};
    for (size_t i = bytes - 1; i > 0; --i)
    {
        text[length + i] = (char)(0x80 | (code & 0x3F));
        code >>= 6;
    }
    text[length] = (char)(kLead[bytes] | code);
    return length + bytes;
}

unsigned int utf8_next(const char *text, size_t length, size_t *index)
{
    const unsigned char lead = (unsigned char)text[*index];
    ++*index;
    // The continuation bytes the lead byte announces; 4 marks a byte that starts no character:
    // 0x80..0xC1 only continue a character or start an overlong one, 0xF5 and above start none.
    size_t more = 4;
    if (lead < 0x80)
    {
        more = 0;
    }
    else if (lead >= 0xC2 && lead < 0xF5)
    {
        more = lead < 0xE0 ? 1 : lead < 0xF0 ? 2 : 3;
    }
    if (more == 0)
    {
        return lead;
    }
    if (more > 3 || *index + more > length)
    {
        return REPLACEMENT;
    }
    unsigned int code = lead & (0x3Fu >> more);
    for (size_t i = 0; i < more; ++i)
    {
        const unsigned char next = (unsigned char)text[*index + i];
        if ((next & 0xC0) != 0x80)
        {
            return REPLACEMENT;
        }
        code = (code << 6) | (next & 0x3Fu);
    }
    *index += more;
    // An overlong form, a surrogate or a code beyond Unicode is no character.
    static const unsigned int kLeast[] = {0, 0x80, 0x800, PLANE_1};
    if (code < kLeast[more] || code > CODE_MAX || (code >= SURROGATE_HIGH && code < SURROGATE_END))
    {
        return REPLACEMENT;
    }
    return code;
}

size_t utf16_put(unsigned short *units, size_t length, size_t room, unsigned int code)
{
    const size_t count = code < PLANE_1 ? 1 : 2;
    if (length + count >= room)
    {
        return length;
    }
    if (count == 1)
    {
        units[length] = (unsigned short)code;
        return length + 1;
    }
    code -= PLANE_1;
    units[length] = (unsigned short)(SURROGATE_HIGH + (code >> 10));
    units[length + 1] = (unsigned short)(SURROGATE_LOW + (code & 0x3FF));
    return length + 2;
}

unsigned int utf16_next(const unsigned short *units, size_t count, size_t *index)
{
    unsigned int code = units[*index];
    ++*index;
    // A surrogate pair stands for a character beyond the first 65536.
    if (code >= SURROGATE_HIGH && code < SURROGATE_LOW && *index < count &&
        units[*index] >= SURROGATE_LOW && units[*index] < SURROGATE_END)
    {
        code = PLANE_1 + ((code - SURROGATE_HIGH) << 10) + (units[*index] - SURROGATE_LOW);
        ++*index;
    }
    // A surrogate without its pair is no character, and UTF-8 may not carry it.
    else if (code >= SURROGATE_HIGH && code < SURROGATE_END)
    {
        code = REPLACEMENT;
    }
    return code;
}

size_t utf16_length(const unsigned short *units)
{
    size_t count = 0;
    while (units[count] != 0)
    {
        ++count;
    }
    return count;
}

size_t utf16_copy(unsigned short *units, size_t room, const unsigned short *text)
{
    if (room == 0)
    {
        return 0;
    }
    size_t length = 0;
    for (; text != NULL && text[length] != 0 && length + 1 < room; ++length)
    {
        units[length] = text[length];
    }
    units[length] = 0;
    return length;
}

size_t utf8_append_utf16(char *text, size_t length, size_t room, const unsigned short *units,
                         size_t count)
{
    for (size_t at = 0; at < count;)
    {
        const size_t grown = utf8_put(text, length, room, utf16_next(units, count, &at));
        // A shorter character after one that did not fit would leave a gap in the text.
        if (grown == length)
        {
            break;
        }
        length = grown;
    }
    // utf8_put() keeps a byte free for the NUL, so length is below room here.
    if (length < room)
    {
        text[length] = '\0';
    }
    return length;
}

size_t utf8_from_utf16(const unsigned short *units, char *text, size_t room)
{
    return utf8_append_utf16(text, 0, room, units, utf16_length(units));
}

size_t utf16_from_utf8(const char *text, unsigned short *units, size_t room)
{
    size_t bytes = 0;
    while (text[bytes] != '\0')
    {
        ++bytes;
    }
    size_t length = 0;
    for (size_t at = 0; at < bytes;)
    {
        const size_t grown = utf16_put(units, length, room, utf8_next(text, bytes, &at));
        // A single unit after a surrogate pair that did not fit would leave a gap in the text.
        if (grown == length)
        {
            break;
        }
        length = grown;
    }
    units[length] = 0;
    return length;
}

size_t utf8_fit(const char *text, size_t size, size_t room)
{
    size_t length = size < room ? size : room - 1;
    // The last character kept starts at the last byte that goes on none before it.
    size_t start = length;
    while (start > 0 && ((unsigned char)text[start - 1] & 0xC0) == 0x80)
    {
        --start;
    }
    if (start == 0)
    {
        // Bytes that go on a character with no start: none is a character.
        return start;
    }
    const unsigned char lead = (unsigned char)text[start - 1];
    const size_t bytes = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    // One cut short, by the room or by the text's own end, goes whole.
    return start - 1 + bytes > length ? start - 1 : length;
}
