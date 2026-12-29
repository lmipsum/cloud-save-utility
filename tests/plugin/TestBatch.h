// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * Batches of saves for the save menu's tests, laid out as the C side's save_batch.
 */
#pragma once

extern "C"
{
#include "save_batch.h"
}

#include <cstdint>
#include <cstring>
#include <vector>

/** A batch of saves of these names, as the selection page has them. */
inline std::vector<batch_save> Saves(const std::vector<const char *> &names, bool selected)
{
    std::vector<batch_save> saves;
    for (const char *name : names)
    {
        saves.push_back(batch_save{.name = name,
                                   .title = "",
                                   .updated = "",
                                   .size = "",
                                   .icon = "",
                                   .kilobytes = 1,
                                   .selected = static_cast<std::uint8_t>(selected),
                                   .locked = 0,
                                   .unseen = 0,
                                   .overwrite = 0,
                                   .queried = 0,
                                   .kept = 0});
    }
    return saves;
}

/** A save_batch over saves, whose flexible array the C side lays out. */
struct TestBatch
{
    explicit TestBatch(const std::vector<batch_save> &saves)
        : bytes(sizeof(save_batch) + saves.size() * sizeof(batch_save))
    {
        batch()->count = static_cast<std::uint32_t>(saves.size());
        if (!saves.empty())
        {
            std::memcpy(batch()->saves, saves.data(), saves.size() * sizeof(batch_save));
        }
    }

    save_batch *batch()
    {
        return reinterpret_cast<save_batch *>(bytes.data());
    }

    std::vector<unsigned char> bytes;
};
