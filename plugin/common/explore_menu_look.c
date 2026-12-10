// SPDX-License-Identifier: GPL-3.0-or-later
#include "explore_menu_look.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "explore_command.h"
#include "explore_entry.h"
#include "heap_address.h"
#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "traced_code.h"

#define FORM_TRACED 0x4a214u
// The menu's bits of an entry's flags.
#define ENTRY_MENU_OPEN 0x40u
#define ENTRY_MENU_FLAGS 0x1c0u
// 0x4a214's second argument: whether it gives the entry the focus after the form.
#define FORM_ONLY 0

// 0x4a214's prologue, its read of the categories' vector (+0x10) and its call of their slot 0x3c.
static const traced_word kForm[] = {
    {0x00, 0x3d200000u, TRACED_IMMEDIATE}, {0x04, 0x7c0802a6u, TRACED_WHOLE},
    {0x08, 0xf821ff61u, TRACED_WHOLE},     {0x0c, 0xf80100b0u, TRACED_WHOLE},
    {0x6c, 0x83fe0010u, TRACED_WHOLE},     {0x74, 0xe81e0000u, TRACED_WHOLE},
    {0x90, 0x8129003cu, TRACED_WHOLE},     {0xac, 0x801e0014u, TRACED_WHOLE},
    {0xc8, 0x881e0008u, TRACED_WHOLE},
};

/**
 * explore_plugin's 0x4a214, once its code is checked.
 * @return its descriptor; its code 0 when it is not as traced, or explore_plugin not loaded
 */
static function_descriptor form_function(void)
{
    function_descriptor form = {0, 0};
    const uint32_t *code = explore_code(FORM_TRACED);
    const void *const *entries = explore_interface(EXPLORE_INTERFACE);
    if (code == NULL || entries == NULL)
    {
        return form;
    }
    if (!traced_code_matches(code, kForm, sizeof kForm / sizeof kForm[0]))
    {
        csu_log("explore_plugin's list form not as traced");
        return form;
    }
    // explore_plugin's functions share its TOC: the one of its interface's entries.
    form.code = (uint32_t)(uintptr_t)code;
    form.toc = ((const function_descriptor *)entries[EXPLORE_TABLE_GETTER_ENTRY])->toc;
    return form;
}

/** Gives every list of an entry its form anew, as its flags now are. */
static void take_form(function_descriptor function, uint32_t entry)
{
    // The descriptor is only read through the call, which the compiler does not count as a use
    // of its stores: without volatile they were left out (a branch into stack text, measured).
    volatile function_descriptor form = function;
    typedef void (*form_call)(uint32_t entry, int focus);
    ((form_call)(const volatile void *)&form)(entry, FORM_ONLY);
}

/** The menu's flags of an entry: the low word of its flags. */
static volatile uint32_t *menu_flags(uint32_t entry)
{
    return (volatile uint32_t *)(uintptr_t)(entry + EXPLORE_ENTRY_FLAGS_LOW);
}

void explore_menu_look_show(void)
{
    const uint32_t entry = explore_focused_entry();
    const function_descriptor form = form_function();
    if (entry == 0 || form.code == 0 ||
        !heap_address_write(CSU_MENU_LOOK, (const void *)(uintptr_t)entry))
    {
        return;
    }
    *menu_flags(entry) |= ENTRY_MENU_OPEN;
    take_form(form, entry);
}

/**
 * The entry given the look, which the file kept: it is taken away. Its flags are cleared as
 * explore_plugin's menu close clears them (0x501e8).
 * @return 0 when there is none, or explore_plugin dropped it meanwhile
 */
static uint32_t take_entry(void)
{
    const uint32_t entry =
        (uint32_t)(uintptr_t)heap_address_read(CSU_MENU_LOOK, EXPLORE_ENTRY_BYTES);
    cellFsUnlink(CSU_MENU_LOOK);
    if (entry == 0)
    {
        return 0;
    }
    if (!explore_entry_kept(entry))
    {
        csu_log_value("menu look's entry gone", entry);
        return 0;
    }
    *menu_flags(entry) &= ~ENTRY_MENU_FLAGS;
    return entry;
}

void explore_menu_look_drop(void)
{
    take_entry();
}

void explore_menu_look_hide(void)
{
    const uint32_t entry = take_entry();
    const function_descriptor form = entry != 0 ? form_function() : (function_descriptor){0, 0};
    if (form.code != 0)
    {
        take_form(form, entry);
    }
}
