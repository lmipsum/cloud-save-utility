// SPDX-License-Identifier: GPL-3.0-or-later
#include "kept_saves_rule.h"

#include <stdint.h>

uint32_t kept_saves_leave_out(save_batch *saves, kept_saves_reader has, const void *context)
{
    uint32_t kept = 0;
    for (uint32_t at = 0; at < saves->count; ++at)
    {
        batch_save *save = &saves->saves[at];
        save->kept = 0;
        if (save->selected && has(save->name, context))
        {
            save->kept = 1;
            save->selected = 0;
            ++kept;
        }
    }
    return kept;
}

uint32_t kept_saves_next(const save_batch *saves, uint32_t from)
{
    uint32_t at = from;
    while (at < saves->count && !saves->saves[at].kept)
    {
        ++at;
    }
    return at < saves->count ? at : saves->count;
}

enum kept_saves_after kept_saves_after(const save_batch *saves, int has_selection)
{
    uint32_t kilobytes = 0;
    if (save_batch_selected(saves, &kilobytes) > 0)
    {
        return KEPT_SAVES_ASK;
    }
    return has_selection ? KEPT_SAVES_SELECTION : KEPT_SAVES_END;
}
