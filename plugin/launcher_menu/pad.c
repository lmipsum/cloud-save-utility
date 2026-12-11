// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The VSH's pad poll calls sys_io's cellPadGetData. In the 4.82 vsh.self the poll is at 0x444194
 * (vsh.self is a fixed-address executable, so ELF = run-time address); other firmware versions
 * have it elsewhere (4.88's address is not recorded), so it is found by its code. It builds the
 * buffer's address with "lis r5; addi r5" at +0x234/+0x244 from the code below; the buffer is a
 * CellPadData (+0 len, +8 DIGITAL1, +0xa DIGITAL2). When len is not 0 the poll also keeps the
 * buttons held in a word at base + 8, base built with "lis r9; addi r9" at +0xe0/+0xe8.
 */
#include "pad.h"

#include <stddef.h>

#include "csu_file.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "sys_prx_for_user.h"
#include "vsh_memory.h"

/**
 * @name The VSH's code, where the pad poll's pattern is searched for
 * Run-time addresses of vsh.self.
 * @{
 */
#define VSH_CODE_START 0x10000u
#define VSH_CODE_END 0x700000u
/** @} */
/**
 * @name Where the poll builds its addresses
 * Byte offsets from the pattern of the lis and the addi of the data's and the held word's base,
 * and the held word's offset from that base.
 * @{
 */
#define PAD_DATA_HI 0x234
#define PAD_DATA_LO 0x244
#define PAD_HELD_HI 0xe0
#define PAD_HELD_LO 0xe8
#define PAD_HELD_OFFSET 8
/** @} */
/**
 * @name The buttons
 * DIGITAL2's low byte in a CellPadData, and CELL_PAD_CTRL_TRIANGLE, _CIRCLE and _CROSS in it; the
 * held word has them a byte higher (PAD_HELD_SHIFT).
 * @{
 */
#define PAD_DIGITAL2_LOW 0xb
#define PAD_TRIANGLE_DIGITAL2 0x10
#define PAD_CIRCLE_DIGITAL2 0x20
#define PAD_CROSS_DIGITAL2 0x40
#define PAD_HELD_SHIFT 8
/** @} */
/**
 * @name The kept state's text
 * The mark, then the data's and the held word's addresses in hex, without a NUL.
 * @{
 */
#define KEPT_MARK "pad "
#define KEPT_MARK_BYTES (sizeof KEPT_MARK - 1)
#define KEPT_BYTES (KEPT_MARK_BYTES + 2 * CSU_HEX_DIGITS)
/** @} */
/**
 * @name The PowerPC primary opcodes of lis (addis) and addi
 * @{
 */
#define OPCODE_ADDIS 15
#define OPCODE_ADDI 14
/** @} */

/** The address built by "lis rX, hi" at hi_at and "addi rX, rX, lo" at lo_at; 0 for other code. */
static uint32_t decode_lis_addi(uint32_t hi_at, uint32_t lo_at)
{
    const uint32_t hi = memory_word(hi_at);
    const uint32_t lo = memory_word(lo_at);
    const uint32_t register_hi = (hi >> 21) & 31;
    if ((hi >> 26) != OPCODE_ADDIS || ((hi >> 16) & 31) != 0 || (lo >> 26) != OPCODE_ADDI ||
        ((lo >> 21) & 31) != register_hi || ((lo >> 16) & 31) != register_hi)
    {
        return 0;
    }
    return (hi << 16) + (uint32_t)(int32_t)(int16_t)(lo & 0xFFFF);
}

vsh_pad pad_find(void)
{
    vsh_pad pad = {0, 0};
    for (uint32_t at = VSH_CODE_START; at < VSH_CODE_END; at += 4)
    {
        const volatile uint32_t *code = (const volatile uint32_t *)(uintptr_t)at;
        // li r0, 7; mr r31, r9; mr r12, r11; mtctr r0
        if (code[0] == 0x38000007u && code[1] == 0x7D3F4B78u && code[2] == 0x7D6C5B78u &&
            code[3] == 0x7C0903A6u)
        {
            pad.data = decode_lis_addi(at + PAD_DATA_HI, at + PAD_DATA_LO);
            const uint32_t base = decode_lis_addi(at + PAD_HELD_HI, at + PAD_HELD_LO);
            pad.held = base != 0 ? base + PAD_HELD_OFFSET : 0;
            break;
        }
    }
    return pad;
}

int pad_keep(const vsh_pad *pad)
{
    char text[KEPT_BYTES + 1];
    size_t length = csu_text_append(text, 0, sizeof text, KEPT_MARK);
    length = csu_text_put_hex(text, length, pad->data);
    length = csu_text_put_hex(text, length, pad->held);
    text[length] = '\0';
    return csu_write_file(CSU_PAD_STATE, text);
}

vsh_pad pad_kept(void)
{
    vsh_pad pad = {0, 0};
    char text[KEPT_BYTES + 1];
    int valid = csu_read_file(CSU_PAD_STATE, text, sizeof text) == (int64_t)KEPT_BYTES &&
                _sys_strncmp(text, KEPT_MARK, _sys_strlen(KEPT_MARK)) == 0;
    if (!valid)
    {
        return pad;
    }
    const uint32_t data = csu_text_get_hex(text + KEPT_MARK_BYTES, &valid);
    const uint32_t held = csu_text_get_hex(text + KEPT_MARK_BYTES + CSU_HEX_DIGITS, &valid);
    if (valid)
    {
        pad.data = data;
        pad.held = held;
    }
    return pad;
}

int pad_found(const vsh_pad *pad)
{
    return pad->held != 0 || pad->data != 0;
}

/**
 * Whether any of a set of buttons is down: by the held word, else by the last data read.
 * @param pad where the VSH's pad state is
 * @param bits the buttons, as DIGITAL2's low byte has them
 * @return 1 when any is down; 0 also when the state was not found
 */
static int button_down(const vsh_pad *pad, uint32_t bits)
{
    if (pad->held != 0)
    {
        return (memory_word(pad->held) & (bits << PAD_HELD_SHIFT)) != 0;
    }
    if (pad->data != 0)
    {
        return (memory_byte(pad->data + PAD_DIGITAL2_LOW) & bits) != 0;
    }
    return 0;
}

int pad_triangle_pressed(const vsh_pad *pad, int *was_down)
{
    const int down = button_down(pad, PAD_TRIANGLE_DIGITAL2);
    const int pressed = down && !*was_down;
    *was_down = down;
    return pressed;
}

int pad_answer_down(const vsh_pad *pad)
{
    return button_down(pad, PAD_CROSS_DIGITAL2 | PAD_CIRCLE_DIGITAL2);
}
