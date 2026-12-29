// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A PARAM.SFO (little-endian): "\0PSF", its version, where its keys and its values start and how
 * many entries it has, then an entry of 16 bytes each: its key's offset (2 bytes), its format (2),
 * its value's length (4) and room (4), and its value's offset (4).
 */
#include "sfo.h"

#define SFO_MAGIC 0x46535000u
#define SFO_HEADER_BYTES 20u
#define SFO_ENTRY_BYTES 16u
#define SFO_TEXT 0x0204u    ///< An entry's format: UTF-8 text, NUL-ended.
#define SFO_INTEGER 0x0404u ///< An entry's format: a 32-bit integer.
#define SFO_ATTRIBUTE "ATTRIBUTE"
#define SFO_TITLE "TITLE"
#define SFO_NO_DUPLICATE 1u ///< ATTRIBUTE's bit CELL_SAVEDATA_ATTR_NODUPLICATE.

/** A little-endian word of 2 or 4 bytes. */
static uint32_t little(const uint8_t *at, int bytes)
{
    uint32_t value = 0;
    for (int i = bytes - 1; i >= 0; --i)
    {
        value = (value << 8) | at[i];
    }
    return value;
}

int sfo_is_param_sfo(const uint8_t *sfo, size_t bytes)
{
    return bytes >= SFO_HEADER_BYTES && little(sfo, 4) == SFO_MAGIC;
}

/** Whether the key at an offset of a PARAM.SFO's bytes is the given key, NUL-ended within them. */
static int key_is(const uint8_t *sfo, size_t bytes, size_t at, const char *key)
{
    size_t i = 0;
    while (at + i < bytes && key[i] != '\0' && sfo[at + i] == (uint8_t)key[i])
    {
        ++i;
    }
    return key[i] == '\0' && at + i < bytes && sfo[at + i] == 0;
}

/** A PARAM.SFO's value of a key and a format, wholly within its bytes. */
typedef struct
{
    const uint8_t *bytes;
    size_t length;
} sfo_value;

/** Finds a PARAM.SFO's value of a key; its length is 0 when there is none of the format. */
static sfo_value find_value(const uint8_t *sfo, size_t bytes, const char *key, uint32_t format)
{
    const sfo_value none = {NULL, 0};
    if (!sfo_is_param_sfo(sfo, bytes))
    {
        return none;
    }
    const size_t keys = little(sfo + 8, 4);
    const size_t values = little(sfo + 12, 4);
    const size_t entries = little(sfo + 16, 4);
    for (size_t e = 0; e < entries && SFO_HEADER_BYTES + (e + 1) * SFO_ENTRY_BYTES <= bytes; ++e)
    {
        const uint8_t *entry = sfo + SFO_HEADER_BYTES + e * SFO_ENTRY_BYTES;
        if (!key_is(sfo, bytes, keys + little(entry, 2), key))
        {
            continue;
        }
        const size_t at = values + little(entry + 12, 4);
        const size_t length = little(entry + 4, 4);
        if (little(entry + 2, 2) != format || at > bytes || length > bytes - at)
        {
            return none;
        }
        const sfo_value found = {sfo + at, length};
        return found;
    }
    return none;
}

int sfo_locked(const uint8_t *sfo, size_t bytes)
{
    const sfo_value attribute = find_value(sfo, bytes, SFO_ATTRIBUTE, SFO_INTEGER);
    return attribute.length >= 4 && (little(attribute.bytes, 4) & SFO_NO_DUPLICATE) != 0;
}

size_t sfo_title(const uint8_t *sfo, size_t bytes, char *title, size_t room)
{
    const sfo_value text = find_value(sfo, bytes, SFO_TITLE, SFO_TEXT);
    size_t length = 0;
    while (length < text.length && length + 1 < room && text.bytes[length] != 0)
    {
        title[length] = (char)text.bytes[length];
        ++length;
    }
    if (room > 0)
    {
        title[length] = '\0';
    }
    return length;
}
