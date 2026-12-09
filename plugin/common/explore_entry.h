// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin's (4.82/4.88) category manager and its entries, as its command runner reaches
// them (ELF 0x70a60, 0x4973c): the manager M = *(0x2c96ac); its entries run from *(M+4) to
// *(M+8), 0xc bytes each, the first word an entry object E, the focused one with the byte E+8 set.
// E's vector *(E+0x10)..*(E+0x14) holds a category per open folder level, the current one last.
//
// The manager is not exported. Its address comes from where explore_plugin's data was loaded:
// interface 1, entry 1 returns a table at ELF 0x27ae88, once its code is checked to be the traced
// "lis r3; addi r3; blr". Each hop must stay in the VSH's heap and each vector be a sane size.

#ifndef CSU_EXPLORE_ENTRY_H
#define CSU_EXPLORE_ENTRY_H

#include <stdint.h>

// An entry's flags, a doubleword at its start, whose low word holds the option menu's bits; the
// byte that is set on the focused entry; its categories, a vector of pointers; its bytes as far as
// the plugins read them.
#define EXPLORE_ENTRY_FLAGS_LOW 4
#define EXPLORE_ENTRY_FOCUSED 8
#define EXPLORE_ENTRY_CATEGORIES 0x10
#define EXPLORE_ENTRY_BYTES 0x18
// Where a category keeps its open lists, a vector of pointers, the deepest last.
#define EXPLORE_CATEGORY_LISTS 0x3c

/**
 * A vector of explore_plugin's: its begin and element count, when it is in the VSH's heap and of a
 * sane size.
 * @param at the vector's begin word, its end word after it
 * @param element an element's bytes
 * @param most the most elements it may sanely have
 * @param begin receives the vector's first element's address
 * @return its count; -1 when it is not so
 */
int explore_heap_vector(uint32_t at, uint32_t element, uint32_t most, uint32_t *begin);

// The most entries, categories or lists a vector of explore_plugin's sanely has.
#define EXPLORE_VECTOR_MAX 64

/** Whether an address can hold one of explore_plugin's objects: aligned, on the VSH's heap. */
int explore_in_heap(uint32_t address);

/**
 * The manager's focused entry: the one whose lists the user is on. Nothing is written.
 * @return 0 when there is none, or explore_plugin is not as traced
 */
uint32_t explore_focused_entry(void);

/**
 * Whether an entry is still one of the manager's: explore_plugin adds and drops entries of its
 * own, as for its list dialogs. Nothing is written.
 */
int explore_entry_kept(uint32_t entry);

/**
 * The difference between where explore_plugin's data is loaded and its ELF's addresses.
 * @return 0 when explore_plugin is not loaded, or not as traced
 */
uint32_t explore_data_delta(void);

/**
 * Whether an address is a word of explore_plugin's data segment, as loaded now: where its vtables,
 * their slots' descriptors and its tables are.
 * @param delta explore_data_delta's, not 0
 */
int explore_in_data(uint32_t address, uint32_t delta);

// More entries than explore_plugin keeps: a column's, and one per list dialog name it opened.
#define EXPLORE_ENTRIES_MAX 64

/**
 * Every one of the manager's entries. Nothing is written.
 * @param entries receives them; room for EXPLORE_ENTRIES_MAX
 * @return their count; -1 when explore_plugin is not as traced, or they are more than room
 */
int explore_entries(uint32_t *entries, int room);

#endif
