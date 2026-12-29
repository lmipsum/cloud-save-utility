// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <string>

/** Whether a byte continues a UTF-8 character (10xxxxxx) rather than starts one. */
inline bool ContinuesCharacter(char byte)
{
    return (static_cast<unsigned char>(byte) & 0xC0) == 0x80;
}

/** Where the UTF-8 character that holds the byte at an index, below the text's size, starts. */
inline std::size_t CharacterStart(const std::string &text, std::size_t at)
{
    while (at > 0 && ContinuesCharacter(text[at]))
    {
        --at;
    }
    return at;
}

/**
 * Where the UTF-8 character after the one at an index starts.
 * @param at an index below the text's size
 * @return the text's size after the last character
 */
inline std::size_t NextCharacter(const std::string &text, std::size_t at)
{
    ++at;
    while (at < text.size() && ContinuesCharacter(text[at]))
    {
        ++at;
    }
    return at;
}

/** Where the last UTF-8 character before an index starts; 0 at the text's start. */
inline std::size_t PreviousCharacter(const std::string &text, std::size_t at)
{
    return at == 0 ? 0 : CharacterStart(text, at - 1);
}
