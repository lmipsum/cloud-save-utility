// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_flow_start.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "csu_log.h"
#include "csu_paths.h"
#include "heap_address_file.h"
#include "pad.h"
#include "sys_prx_for_user.h"
#include "vsh_types.h"
#include "xmb_list.h"

batch_flow *batch_flow_start(int view, enum batch_kind kind, save_batch *saves)
{
    batch_flow *flow = (batch_flow *)vsh_new(sizeof *flow);
    if (flow == NULL)
    {
        save_batch_free(saves);
        return NULL;
    }
    _sys_memset(flow, 0, sizeof *flow);
    flow->view = view;
    flow->kind = kind;
    flow->saves = saves;
    flow->info_row = -1;
    flow->pad = pad_kept();
    // Kept only once it is whole: the launcher's thread may read it from then on (recovery).
    if (!heap_address_file_write(CSU_BATCH_OPEN, flow))
    {
        csu_log("batch not kept");
        cellFsUnlink(CSU_BATCH_OPEN);
        vsh_delete(flow);
        save_batch_free(saves);
        return NULL;
    }
    flow->xmb_list = xmb_focused_list();
    batch_flow_hide_xmb_list(flow);
    return flow;
}
