// SPDX-License-Identifier: GPL-3.0-or-later
#include "view_load.h"

#include <stddef.h>

#include "paf.h"
#include "sys_prx_for_user.h"
#include "vsh_plugins.h"
#include "vsh_types.h"

/** What xmb_plugin sets for every plugin of its table. */
#define XMB_PLUGIN_FLAG 1

/**
 * paf::View::InitParam (4.82/4.88), 0xcc bytes. Each member notes its offset and the
 * default its constructor sets.
 */
typedef struct
{
    vsh_string name;          ///< 0x00: the view's name, for View::Find.
    vsh_string parent;        ///< 0x1c: "xmb_plugin" for xmb's plugins.
    uint32_t callbacks[4];    ///< 0x38: 0.
    vsh_string rco;           ///< 0x48: resource file.
    uint32_t unknown64;       ///< 0x64: 0.
    uint32_t draw_priority;   ///< 0x68: 100; explore_plugin's is 0x31.
    uint32_t unknown6c;       ///< 0x6c: -1.
    int32_t memory_container; ///< 0x70: -1.
    uint32_t heap_size;       ///< 0x74: 0, paf's heap.
    uint32_t heap;            ///< 0x78: 0.
    uint32_t graphics_size;   ///< 0x7c: 0, shared.
    uint32_t unknown80;       ///< 0x80: 0.
    uint32_t unknown84;       ///< 0x84: 0.
    uint32_t unknown88;       ///< 0x88: 0xff00.
    uint32_t arguments[3];    ///< 0x8c: a std::map; the constructor puts its head node on the heap.
    vsh_string sprx;          ///< 0x98: module file.
    uint32_t xmb_flag;        ///< 0xb4: 0.
    uint32_t module_flags;    ///< 0xb8: 0; passed to the module's load.
    uint32_t flags;           ///< 0xbc: 0xc.
    uint32_t unknownc0[3];    ///< 0xc0: 0.
} vsh_view_init_param;

_Static_assert(sizeof(vsh_view_init_param) == 0xcc, "paf::View::InitParam is 0xcc bytes");

/**
 * Sets an empty, just constructed VSH string, as basic_string::assign(const char *) would.
 * @param string the string; a long text goes into a block on the VSH's heap (vsh_string_free)
 * @param text the text, NUL-ended
 * @return 1 when set; 0 when the heap had no room
 */
static int vsh_string_set(vsh_string *string, const char *text)
{
    const size_t length = _sys_strlen(text);
    char *target = string->data.text;
    if (length > VSH_STRING_IN_PLACE)
    {
        target = (char *)vsh_new((unsigned int)length + 1);
        if (target == NULL)
        {
            return 0;
        }
        string->data.heap = target;
        string->capacity = (uint32_t)length;
    }
    _sys_memcpy(target, text, length + 1);
    string->size = (uint32_t)length;
    return 1;
}

/** Frees what a VSH string holds on the heap, as its destructor would. */
static void vsh_string_free(vsh_string *string)
{
    if (string->capacity > VSH_STRING_IN_PLACE)
    {
        vsh_delete(string->data.heap);
    }
    string->capacity = VSH_STRING_IN_PLACE;
    string->size = 0;
}

int view_load(const view_request *request, void *on_loaded)
{
    vsh_view_init_param init_param;
    View_InitParam_ctor(&init_param);
    const int asked = vsh_string_set(&init_param.name, request->name) &&
                      vsh_string_set(&init_param.parent, VSH_XMB_PLUGIN) &&
                      vsh_string_set(&init_param.rco, request->rco) &&
                      vsh_string_set(&init_param.sprx, request->sprx);
    if (asked)
    {
        init_param.xmb_flag = XMB_PLUGIN_FLAG;
        init_param.module_flags = XMB_PLUGIN_FLAG;
        init_param.draw_priority = request->draw_priority;
        View_LoadAsync(&init_param, on_loaded, 1);
    }
    // InitParam has no exported destructor; paf copied what it needs. The map's head node, which
    // the constructor allocates, stays: how to free it is not known, and it is 0x50 bytes a load.
    vsh_string_free(&init_param.name);
    vsh_string_free(&init_param.parent);
    vsh_string_free(&init_param.rco);
    vsh_string_free(&init_param.sprx);
    return asked;
}
