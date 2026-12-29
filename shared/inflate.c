// SPDX-License-Identifier: GPL-3.0-or-later
// Inflates bit by bit through canonical Huffman codes counted per length, which needs no tables
// beyond the stack: the modules' one segment is read-only, so nothing is kept between calls.
// It follows Mark Adler's puff:
// https://github.com/madler/zlib/blob/develop/contrib/puff/puff.c
#include "inflate.h"

#include <stddef.h>
#include <stdint.h>

#include "big_endian.h"

#define MAX_BITS 15
#define LITERAL_CODES 288
#define DISTANCE_CODES 30
#define CODE_LENGTH_CODES 19
#define END_OF_BLOCK 256
#define FIRST_LENGTH_CODE 257
#define LENGTH_CODES 29
#define FIXED_LITERAL_CODES 288
#define FIXED_DISTANCE_CODES 30
#define BLOCK_STORED 0
#define BLOCK_FIXED 1
#define BLOCK_DYNAMIC 2
#define ZLIB_DEFLATE 8
#define ZLIB_WINDOW_MAX 7
#define ZLIB_CHECK 31
#define ZLIB_PRESET_DICTIONARY 0x20
#define ADLER_BASE 65521u
#define REPEAT_PREVIOUS 16
#define REPEAT_ZERO 17

/** The stream being read and the buffer being written; failed once anything was wrong. */
typedef struct
{
    const uint8_t *in;
    size_t in_bytes;
    size_t in_at;
    uint32_t bit_buffer;
    int bit_count;
    uint8_t *out;
    size_t room;
    size_t out_at;
    int failed;
} inflate_state;

/** A canonical Huffman code: how many codes each length has, and the symbols in code order. */
typedef struct
{
    uint16_t count[MAX_BITS + 1];
    uint16_t symbol[LITERAL_CODES];
} huffman;

// RFC 1951 3.2.5: the lengths' and the distances' bases and extra bits.
static const uint16_t kLengthBase[LENGTH_CODES] = {3,  4,  5,  6,   7,   8,   9,   10,  11, 13,
                                                   15, 17, 19, 23,  27,  31,  35,  43,  51, 59,
                                                   67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t kLengthExtra[LENGTH_CODES] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                                   2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t kDistanceBase[DISTANCE_CODES] = {
    1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t kDistanceExtra[DISTANCE_CODES] = {0, 0, 0,  0,  1,  1,  2,  2,  3,  3,
                                                       4, 4, 5,  5,  6,  6,  7,  7,  8,  8,
                                                       9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
// RFC 1951 3.2.7: the order the code length code's lengths come in.
static const uint8_t kCodeLengthOrder[CODE_LENGTH_CODES] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                                            11, 4,  12, 3, 13, 2, 14, 1, 15};

/** The next count bits, least significant first; 0, and failed, past the stream's end. */
static uint32_t take_bits(inflate_state *state, int count)
{
    while (state->bit_count < count)
    {
        if (state->in_at >= state->in_bytes)
        {
            state->failed = 1;
            return 0;
        }
        state->bit_buffer |= (uint32_t)state->in[state->in_at++] << state->bit_count;
        state->bit_count += 8;
    }
    const uint32_t value = state->bit_buffer & ((1u << count) - 1u);
    state->bit_buffer >>= count;
    state->bit_count -= count;
    return value;
}

/**
 * Builds a code from its symbols' lengths, 0 for an unused symbol.
 * @return the codes left unused: 0 for a complete code, more for an incomplete one, less than 0
 *         for one with more codes than its lengths allow
 */
static int build(huffman *code, const uint16_t *lengths, int symbols)
{
    for (int length = 0; length <= MAX_BITS; ++length)
    {
        code->count[length] = 0;
    }
    for (int symbol = 0; symbol < symbols; ++symbol)
    {
        ++code->count[lengths[symbol]];
    }
    if (code->count[0] == symbols)
    {
        return 0;
    }
    int left = 1;
    for (int length = 1; length <= MAX_BITS; ++length)
    {
        left = left * 2 - code->count[length];
        if (left < 0)
        {
            return left;
        }
    }
    uint16_t offsets[MAX_BITS + 1];
    offsets[1] = 0;
    for (int length = 1; length < MAX_BITS; ++length)
    {
        offsets[length + 1] = (uint16_t)(offsets[length] + code->count[length]);
    }
    for (int symbol = 0; symbol < symbols; ++symbol)
    {
        if (lengths[symbol] != 0)
        {
            code->symbol[offsets[lengths[symbol]]++] = (uint16_t)symbol;
        }
    }
    return left;
}

/** The next symbol of a code; -1, and failed, for none. */
static int decode(inflate_state *state, const huffman *code)
{
    int value = 0;
    int first = 0;
    int index = 0;
    for (int length = 1; length <= MAX_BITS; ++length)
    {
        value |= (int)take_bits(state, 1);
        const int count = code->count[length];
        if (value - first < count)
        {
            return code->symbol[index + value - first];
        }
        index += count;
        first = (first + count) << 1;
        value <<= 1;
    }
    state->failed = 1;
    return -1;
}

/** Copies a stored block's bytes, which start at the next whole byte. */
static void inflate_stored(inflate_state *state)
{
    state->bit_buffer = 0;
    state->bit_count = 0;
    if (state->in_bytes - state->in_at < 4)
    {
        state->failed = 1;
        return;
    }
    const uint8_t *header = state->in + state->in_at;
    const uint32_t length = header[0] | ((uint32_t)header[1] << 8);
    const uint32_t complement = header[2] | ((uint32_t)header[3] << 8);
    state->in_at += 4;
    if ((length ^ 0xffffu) != complement || state->in_bytes - state->in_at < length ||
        state->room - state->out_at < length)
    {
        state->failed = 1;
        return;
    }
    for (uint32_t i = 0; i < length; ++i)
    {
        state->out[state->out_at++] = state->in[state->in_at++];
    }
}

/** Inflates a Huffman-coded block's symbols up to its end. */
static void inflate_codes(inflate_state *state, const huffman *literals, const huffman *distances)
{
    for (;;)
    {
        const int symbol = decode(state, literals);
        if (state->failed || symbol == END_OF_BLOCK)
        {
            return;
        }
        if (symbol < END_OF_BLOCK)
        {
            if (state->out_at >= state->room)
            {
                state->failed = 1;
                return;
            }
            state->out[state->out_at++] = (uint8_t)symbol;
            continue;
        }
        const int length_code = symbol - FIRST_LENGTH_CODE;
        if (length_code >= LENGTH_CODES)
        {
            state->failed = 1;
            return;
        }
        const size_t length =
            kLengthBase[length_code] + take_bits(state, kLengthExtra[length_code]);
        const int distance_code = decode(state, distances);
        if (state->failed || distance_code >= DISTANCE_CODES)
        {
            state->failed = 1;
            return;
        }
        const size_t distance =
            kDistanceBase[distance_code] + take_bits(state, kDistanceExtra[distance_code]);
        if (state->failed || distance > state->out_at || state->room - state->out_at < length)
        {
            state->failed = 1;
            return;
        }
        for (size_t i = 0; i < length; ++i, ++state->out_at)
        {
            state->out[state->out_at] = state->out[state->out_at - distance];
        }
    }
}

/** Inflates a block of the fixed codes of RFC 1951 3.2.6. */
static void inflate_fixed(inflate_state *state)
{
    uint16_t lengths[FIXED_LITERAL_CODES];
    int symbol = 0;
    for (; symbol < 144; ++symbol)
    {
        lengths[symbol] = 8;
    }
    for (; symbol < 256; ++symbol)
    {
        lengths[symbol] = 9;
    }
    for (; symbol < 280; ++symbol)
    {
        lengths[symbol] = 7;
    }
    for (; symbol < FIXED_LITERAL_CODES; ++symbol)
    {
        lengths[symbol] = 8;
    }
    huffman literals;
    build(&literals, lengths, FIXED_LITERAL_CODES);
    for (symbol = 0; symbol < FIXED_DISTANCE_CODES; ++symbol)
    {
        lengths[symbol] = 5;
    }
    huffman distances;
    build(&distances, lengths, FIXED_DISTANCE_CODES);
    inflate_codes(state, &literals, &distances);
}

/**
 * Reads a dynamic block's code lengths, coded by its code length code.
 * @return 0, and failed, when they are malformed
 */
static int read_lengths(inflate_state *state, const huffman *code, uint16_t *lengths, int count)
{
    int at = 0;
    while (at < count)
    {
        const int symbol = decode(state, code);
        if (state->failed)
        {
            return 0;
        }
        if (symbol < REPEAT_PREVIOUS)
        {
            lengths[at++] = (uint16_t)symbol;
            continue;
        }
        uint16_t length = 0;
        int repeat;
        if (symbol == REPEAT_PREVIOUS)
        {
            if (at == 0)
            {
                state->failed = 1;
                return 0;
            }
            length = lengths[at - 1];
            repeat = 3 + (int)take_bits(state, 2);
        }
        else if (symbol == REPEAT_ZERO)
        {
            repeat = 3 + (int)take_bits(state, 3);
        }
        else
        {
            // The alphabet's last symbol, 18: a long run of zeros.
            repeat = 11 + (int)take_bits(state, 7);
        }
        if (state->failed || at + repeat > count)
        {
            state->failed = 1;
            return 0;
        }
        while (repeat-- > 0)
        {
            lengths[at++] = length;
        }
    }
    return 1;
}

/**
 * Whether a dynamic block's code may be used: complete, or incomplete with a single code, as
 * zlib's own inflate allows.
 */
static int usable(int left, const huffman *code)
{
    return left == 0 || (left == 1 << (MAX_BITS - 1) && code->count[1] == 1);
}

/** Inflates a block of codes of its own, RFC 1951 3.2.7. */
static void inflate_dynamic(inflate_state *state)
{
    const int literal_count = (int)take_bits(state, 5) + FIRST_LENGTH_CODE;
    const int distance_count = (int)take_bits(state, 5) + 1;
    const int length_count = (int)take_bits(state, 4) + 4;
    if (state->failed || literal_count > FIRST_LENGTH_CODE + LENGTH_CODES ||
        distance_count > DISTANCE_CODES)
    {
        state->failed = 1;
        return;
    }
    uint16_t lengths[FIRST_LENGTH_CODE + LENGTH_CODES + DISTANCE_CODES];
    for (int i = 0; i < CODE_LENGTH_CODES; ++i)
    {
        lengths[kCodeLengthOrder[i]] = i < length_count ? (uint16_t)take_bits(state, 3) : 0;
    }
    huffman code;
    if (state->failed || build(&code, lengths, CODE_LENGTH_CODES) != 0 ||
        !read_lengths(state, &code, lengths, literal_count + distance_count) ||
        lengths[END_OF_BLOCK] == 0)
    {
        state->failed = 1;
        return;
    }
    huffman literals;
    huffman distances;
    if (!usable(build(&literals, lengths, literal_count), &literals) ||
        !usable(build(&distances, lengths + literal_count, distance_count), &distances))
    {
        state->failed = 1;
        return;
    }
    inflate_codes(state, &literals, &distances);
}

/** The Adler-32 of bytes, RFC 1950 8.2. */
static uint32_t adler32(const uint8_t *bytes, size_t count)
{
    uint32_t low = 1;
    uint32_t high = 0;
    for (size_t i = 0; i < count; ++i)
    {
        low = (low + bytes[i]) % ADLER_BASE;
        high = (high + low) % ADLER_BASE;
    }
    return (high << 16) | low;
}

/** Whether the stream's two header bytes are a deflate stream's without a preset dictionary. */
static int header_valid(const uint8_t *in, size_t bytes)
{
    return bytes >= 2 && (in[0] & 0x0f) == ZLIB_DEFLATE && (in[0] >> 4) <= ZLIB_WINDOW_MAX &&
           (in[1] & ZLIB_PRESET_DICTIONARY) == 0 &&
           ((uint32_t)in[0] * 256u + in[1]) % ZLIB_CHECK == 0;
}

int zlib_inflate(const uint8_t *in, size_t bytes, uint8_t *out, size_t room, size_t *written)
{
    *written = 0;
    if (!header_valid(in, bytes))
    {
        return 0;
    }
    inflate_state state = {in, bytes, 2, 0, 0, out, room, 0, 0};
    int last = 0;
    while (!last && !state.failed)
    {
        last = (int)take_bits(&state, 1);
        const uint32_t type = take_bits(&state, 2);
        if (state.failed)
        {
            break;
        }
        switch (type)
        {
        case BLOCK_STORED:
            inflate_stored(&state);
            break;
        case BLOCK_FIXED:
            inflate_fixed(&state);
            break;
        case BLOCK_DYNAMIC:
            inflate_dynamic(&state);
            break;
        default:
            state.failed = 1;
            break;
        }
    }
    // The Adler-32 follows the last block, from its next whole byte.
    if (state.failed || state.in_bytes - state.in_at < 4)
    {
        return 0;
    }
    const uint8_t *check = in + state.in_at;
    if (adler32(out, state.out_at) != big_endian_word(check))
    {
        return 0;
    }
    *written = state.out_at;
    return 1;
}
