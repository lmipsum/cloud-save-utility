// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The saves of the logged-in user a copy may take, as the system's database lists them, asked for
 * as ps3_savedata_plugin asks for its Select All: on a worker of its own, as the database answers
 * a query only through a callback, which the worker waits for while paf's job goes on. Only read
 * from the database; nothing is written to it.
 *
 * The worker touches nothing but its query, a block of its own on the VSH's heap, never the flow
 * that asked for it, so a flow can end and be freed while it runs. Its code is the save menu's
 * module, though: the query's address is kept in CSU_QUERY_OPEN while it is not let go, so that
 * the module's stop waits for the worker (save_query_stop) whichever way the flow ended. One query
 * is kept at a time: a new one first lets go of the kept one, and does not start while that one
 * cannot be let go. paf's job never waits for a worker.
 *
 * Threads: the selection page starts, reads and ends a query in paf's job; the worker runs the
 * query; the database calls back on a thread of its own; save_query_stop runs at module_stop.
 */

#ifndef CSU_SAVE_QUERY_H
#define CSU_SAVE_QUERY_H

#include <stdint.h>

#include "save_batch.h"

/** A query on its way, or answered. */
typedef struct save_query save_query;

/** How a query stands. */
enum save_query_state
{
    /** The worker has not finished yet. */
    SAVE_QUERY_RUNNING,
    /** The worker is done and the saves can be read (save_query_saves). */
    SAVE_QUERY_ANSWERED,
    /** The worker is done without saves. */
    SAVE_QUERY_FAILED,
};

/**
 * Starts the query of a user's saves a copy may take, on a worker, its address kept in
 * CSU_QUERY_OPEN. Does not wait: it may run in paf's job.
 * @param user the user's number, as their home folder has it, 1 to 99999999
 * @return the query, which save_query_end lets go; NULL when it could not start, or a kept query
 *         cannot be let go yet
 */
save_query *save_query_start(int32_t user);

/** How the query stands; once not running, the worker is done. Safe from any thread. */
enum save_query_state save_query_state_of(const save_query *query);

/**
 * The answered query's saves, for the batch to place and note (save_batch.h).
 * @param query a query in SAVE_QUERY_ANSWERED
 * @param count receives how many
 * @return the saves, owned by the query: valid until save_query_end lets it go
 */
queried_save *save_query_saves(save_query *query, uint32_t *count);

/**
 * Lets a query go once its worker is done: joins it, frees the query and forgets its address. One
 * whose worker is still running after the wait, or whose database never answered (and may still
 * call back into it), is kept, its address too, for a later end.
 * @param query the query to let go
 * @param wait_microseconds how long to wait for the worker, polling; 0 in paf's job
 * @return 1 when it is let go
 */
int save_query_end(save_query *query, uint32_t wait_microseconds);

/**
 * Lets go of the query CSU_QUERY_OPEN names, as save_query_end does.
 * @param wait_microseconds how long to wait for the worker; 0 in paf's job
 * @return 1 when none is kept any more
 */
int save_query_end_open(uint32_t wait_microseconds);

/**
 * As the module stops (module_stop): lets go of the kept query, waiting a bounded time
 * (6 s, longer than the worker waits for the database) for its worker.
 * @return 1 when none is left: the module's code may go
 */
int save_query_stop(void);

#endif
