// SPDX-License-Identifier: GPL-3.0-or-later
// Stands in for PSL1GHT's <ppu-types.h> when the app's code is built for the tests on a PC: the
// console's fixed-size integer names.
#pragma once

#include <cstdint>

typedef std::uint8_t u8;
typedef std::uint16_t u16;
typedef std::uint32_t u32;
typedef std::uint64_t u64;
typedef std::int32_t s32;
typedef std::int64_t s64;
