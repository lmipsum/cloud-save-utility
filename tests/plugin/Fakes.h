// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The console's file calls, the VSH's allocator and its user settings for the plugins' code on the
 * PC, and sysPrxForUser's C functions as the C library's (sys_prx_for_user.h), with what a test
 * needs to see: a console path such as /dev_hdd0/... is a file under a folder of the PC's, reads
 * can come in small parts, the allocator counts its blocks and bytes, and the logged-in user is the
 * test's.
 */

#ifndef CSU_TEST_FAKES_H
#define CSU_TEST_FAKES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /** The PC folder console paths are under. */
    void fake_fs_set_root(const char *root);

    /** The most bytes a read gives at once; 0 for as many as asked. */
    void fake_fs_set_read_cap(size_t bytes);

    /**
     * Makes every unlink of a console path that starts with a prefix fail, as a disk that refuses
     * it; NULL for none.
     */
    void fake_fs_fail_unlinks(const char *prefix);

    /** Files opened since the program started. */
    int fake_fs_opens(void);

    /** Files opened and not closed. */
    int fake_fs_open_files(void);

    /** Blocks of the VSH's allocator not freed. */
    int fake_heap_blocks(void);

    /** The bytes the VSH's allocator has out. */
    size_t fake_heap_bytes(void);

    /** The most bytes the VSH's allocator had out at once since the last reset; resets it. */
    size_t fake_heap_take_peak(void);

    /** The logged-in user's number, as the VSH's user settings tell it; 1 until set. */
    void fake_set_user(int32_t user);

#ifdef __cplusplus
}
#endif

#endif
