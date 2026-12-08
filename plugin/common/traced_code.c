// SPDX-License-Identifier: GPL-3.0-or-later
#include "traced_code.h"

#include "vsh_memory.h"

#define OPCODE_MASK 0xffff0000u

int traced_code_matches(const uint32_t *function, const traced_word *words, size_t count)
{
    const uint32_t start = (uint32_t)(uintptr_t)function;
    for (size_t i = 0; i < count; ++i)
    {
        if ((memory_word(start + words[i].offset) & words[i].mask) != words[i].word)
        {
            return 0;
        }
    }
    return 1;
}

uint32_t traced_loaded_address(const uint32_t *function, uint32_t lis_at, uint32_t lis_opcode,
                               uint32_t access_at, uint32_t access_opcode)
{
    const uint32_t start = (uint32_t)(uintptr_t)function;
    const uint32_t lis = memory_word(start + lis_at);
    const uint32_t access = memory_word(start + access_at);
    if ((lis & OPCODE_MASK) != lis_opcode || (access & OPCODE_MASK) != access_opcode)
    {
        return 0;
    }
    return (lis << 16) + (uint32_t)(int32_t)(int16_t)(access & 0xffffu);
}
