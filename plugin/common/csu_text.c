// SPDX-License-Identifier: GPL-3.0-or-later
#include "csu_text.h"

size_t csu_text_length(const char *text)
{
    size_t length = 0;
    while (text[length] != '\0')
    {
        ++length;
    }
    return length;
}

size_t csu_text_append(char *text, size_t length, size_t room, const char *part)
{
    for (size_t i = 0; part[i] != '\0' && length + 1 < room; ++i)
    {
        text[length++] = part[i];
    }
    text[length] = '\0';
    return length;
}

int csu_text_order(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b)
    {
        ++a;
        ++b;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

int csu_text_equals(const char *a, const char *b)
{
    return csu_text_order(a, b) == 0;
}

int csu_text_equals_n(const char *text, size_t length, const char *expected)
{
    size_t i = 0;
    while (i < length && expected[i] != '\0' && text[i] == expected[i])
    {
        ++i;
    }
    return i == length && expected[i] == '\0';
}

const char *csu_text_find(const char *text, const char *part)
{
    for (;; ++text)
    {
        size_t i = 0;
        for (; part[i] != '\0' && text[i] == part[i]; ++i)
        {
        }
        if (part[i] == '\0')
        {
            return text;
        }
        if (*text == '\0')
        {
            return NULL;
        }
    }
}

int csu_text_contains(const char *text, const char *part)
{
    return csu_text_find(text, part) != NULL;
}

size_t csu_text_put_hex(char *text, size_t length, uint32_t value)
{
    for (int shift = (CSU_HEX_DIGITS - 1) * 4; shift >= 0; shift -= 4)
    {
        text[length++] = "0123456789abcdef"[(value >> shift) & 0xF];
    }
    return length;
}

size_t csu_text_put_decimal(char *text, size_t length, size_t room, uint32_t value, int digits)
{
    char reversed[CSU_DECIMAL_DIGITS_MAX];
    int count = 0;
    do
    {
        reversed[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0 && count < CSU_DECIMAL_DIGITS_MAX);
    while (count < digits && count < CSU_DECIMAL_DIGITS_MAX)
    {
        reversed[count++] = '0';
    }
    // A number cut short would be a wrong one: none is written then.
    if (length + (size_t)count >= room)
    {
        return length;
    }
    while (count > 0)
    {
        text[length++] = reversed[--count];
    }
    text[length] = '\0';
    return length;
}

int csu_text_starts_with(const char *text, const char *start, size_t *length)
{
    size_t at = 0;
    for (; start[at] != '\0'; ++at)
    {
        if (text[at] != start[at])
        {
            return 0;
        }
    }
    if (length != NULL)
    {
        *length = at;
    }
    return 1;
}

uint32_t csu_text_get_hex(const char *text, int *valid)
{
    uint32_t value = 0;
    for (int i = 0; i < CSU_HEX_DIGITS; ++i)
    {
        const char digit = text[i];
        if (digit >= '0' && digit <= '9')
        {
            value = (value << 4) | (uint32_t)(digit - '0');
        }
        else if (digit >= 'a' && digit <= 'f')
        {
            value = (value << 4) | (uint32_t)(digit - 'a' + 10);
        }
        else
        {
            *valid = 0;
            return 0;
        }
    }
    return value;
}
