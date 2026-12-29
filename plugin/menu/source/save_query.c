// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * ps3_savedata_plugin (4.82/4.88; the addresses below are its ELF addresses) asks the system's
 * database for its Select All in a paf Job (0x22a10, worker 0x25508). The database is mms_db's xCB
 * interface, xCB_GetInterface(xCore_GetInterface()) (0x35f50; outside a game; the names as
 * webMAN-MOD's vsh/mms_db.h and vsh/x3.h list them, GPL-3.0). The interface is a table of function
 * descriptors. Its entries, by their byte offsets:
 * - +0 connects (&connection, 0x35bfc), +4 disconnects (0x35b38); the other entries take the
 *   connection first;
 * - +0x28, +0x14, +0x8c and +0x38 make a query's sort, its conditions, a record's fields and a
 *   result (0x35ff4, 0x34994), which +0x2c, +0x18, +0x90 and +0x40 free (0x35d64);
 * - +0x1c adds a condition {key, kind, value, 0, 0} (0x247a0), +0x94 a field {key, 0, 0, 0}
 *   (0x35154);
 * - +0xa4 runs the query ({the device "/dev_hdd0" and 0, conditions, sort, result}, {0, callback,
 *   its data, 0, 0}) and returns at once. The database later calls the callback (0x34db4) with the
 *   result second and the data third; the plugin's callback posts the semaphore its worker waits
 *   on (0x34ce0, 0x34d60);
 * - +0x64 gives the result's count, which the plugin caps at 2048, and +0x44 each record's id in
 *   turn (0x25998);
 * - +0xa8 loads a record's fields by its id, and +0x9c gives a field's bytes ({0, 0, bytes,
 *   length}, 0x36c50).
 *
 * A record's Common.dirPath is the folder its save folder is in, and its Common.fileName the save
 * folder's name (measured).
 * The plugin's conditions for a copy (mode 0, 0x1530c): Common.owner kind 8 (equal to) the user's
 * number as "%08d", Common.dirPath kind 0xa (starting with) the user's savedata folder, and
 * attribute, broken and Common.stat.contentsStatus kind 8 "0", "0" and "1": not protected, not
 * broken, there.
 */
#include "save_query.h"

#include <stddef.h>
#include <stdint.h>
#include <cell/fs/cell_fs_file_api.h>
#include <sys/sem.h>
#include <sys/systime.h>
#include <sys/thread.h>

#include "csu_log.h"
#include "csu_plugin_paths.h"
#include "csu_text.h"
#include "db_field.h"
#include "destination_user.h"
#include "heap_address_file.h"
#include "mms_db.h"
#include "save_folder_name.h"
#include "savedata_keys.h"
#include "vsh_types.h"

/** The database's entries, by their byte offsets in its table. */
enum database_entry
{
    DB_CONNECT = 0x00,
    DB_DISCONNECT = 0x04,
    DB_MAKE_CONDITIONS = 0x14,
    DB_FREE_CONDITIONS = 0x18,
    DB_ADD_CONDITION = 0x1c,
    DB_MAKE_SORT = 0x28,
    DB_FREE_SORT = 0x2c,
    DB_MAKE_RESULT = 0x38,
    DB_FREE_RESULT = 0x40,
    DB_NEXT_RECORD = 0x44,
    DB_RESULT_COUNT = 0x64,
    DB_MAKE_FIELDS = 0x8c,
    DB_FREE_FIELDS = 0x90,
    DB_ADD_FIELD = 0x94,
    DB_FIELD_BYTES = 0x9c,
    DB_RUN = 0xa4,
    DB_LOAD_RECORD = 0xa8,
};

/** @name A condition's kinds: equal to, and starting with. @{ */
#define KIND_EQUAL 8
#define KIND_STARTS_WITH 0xa
/** @} */
#define DEVICE "/dev_hdd0"
#define SAVEDATA "/savedata"
/** A user's number in their home folder's name: "%08d". */
#define USER_DIGITS 8
#define PATH_BYTES 64
/** As many records as ps3_savedata_plugin takes (ELF 0x25978), as many as its list shows. */
#define RECORDS_MAX 2048
/** The database answers at once; a query left unanswered this long is given up. */
#define ANSWER_MICROSECONDS 5000000ULL
#define WORKER_PRIORITY 1000
#define WORKER_STACK_BYTES 0x10000
/** @name The semaphore's attributes: SYS_SYNC_PRIORITY, SYS_SYNC_NOT_PROCESS_SHARED. @{ */
#define SEMAPHORE_PROTOCOL 2
#define SEMAPHORE_NOT_SHARED 0x200
/** @} */
/**
 * The module's stop waits this long for a worker, longer than the worker waits for the answer;
 * it polls in steps of WAIT_STEP_MICROSECONDS.
 */
#define STOP_WAIT_MICROSECONDS 6000000u
#define WAIT_STEP_MICROSECONDS 10000u
/** Marks a live query ("csuq"), so that an address read back from CSU_QUERY_OPEN is checked. */
#define QUERY_MARK 0x63737571u

/** The device a query is run on. */
typedef struct
{
    const char *device;
    uint32_t unused;
} device;

/** A query to run. */
typedef struct
{
    const device *on;
    void *conditions;
    void *sort;
    void *result;
} run_request;

/** The callback the database calls once a query ran, on the database's own thread. */
typedef void (*run_callback)(void *unused, int32_t result, void *data);

/** Who the database calls back once the query ran. */
typedef struct
{
    uint32_t unused;
    run_callback callback;
    void *data;
    uint32_t unused_too[2];
} run_answer;

/**
 * A query: what the worker hands the database, which may keep it past an answer waited for in
 * vain, lives here, not on the worker's stack.
 */
struct save_query
{
    /** QUERY_MARK while the query is allocated; 0 once it is let go. */
    uint32_t mark;
    /** The user's savedata folder, which the saves' folders are in. */
    char folder[PATH_BYTES];
    /** The saves' owner, the user's number as "%08d". */
    char owner[USER_DIGITS + 1];
    device on;
    run_request request;
    run_answer answer_to;
    sys_ppu_thread_t worker;
    /** Whether the worker was joined: it is joined once. */
    uint8_t joined;
    /** enum save_query_state; the worker's last write. */
    volatile int32_t state;
    /** Whether the database's answer was waited for in vain: the query then stays allocated. */
    volatile int32_t unanswered;
    /** The query's result, as the callback gets it. */
    volatile int32_t answer;
    /** Posted by the callback. */
    sys_sem_t answered;
    /** The saves read, on the VSH's heap; NULL for none. */
    queried_save *saves;
    uint32_t count;
};

/** A condition of a query, as the database takes it. */
typedef struct
{
    const char *key;
    uint32_t kind;
    const char *value;
    uint32_t unused[2];
} condition;

/** A field of a record to load, as the database takes it. */
typedef struct
{
    const char *key;
    uint32_t unused[3];
} field;

/**
 * Room for a record's id, as the database gives the next one: more than its 8 bytes (measured: an
 * 8-byte word took the caller's locals with it), as ps3_savedata_plugin leaves free stack after it.
 */
typedef struct
{
    uint64_t id;
    uint64_t more[3];
} record_id;

/** A field's bytes, as the database gives them, with room after them as for record_id. */
typedef struct
{
    uint32_t unused[2];
    const uint8_t *bytes;
    uint32_t length;
    uint32_t room[4];
} field_bytes;

/** A result's count, as the database gives it, with room after it as for record_id. */
typedef struct
{
    uint32_t count;
    uint32_t room[7];
} record_count;

/** A connection's handles; each made one is freed. */
typedef struct
{
    const void *const *table;
    void *connection;
    void *sort;
    void *conditions;
    void *fields;
    void *result;
} database;

/** An entry of the database's table. */
static const void *entry(const database *db, enum database_entry at)
{
    return db->table[at / sizeof(void *)];
}

/** Calls an entry that takes the connection and one word. */
static int32_t call1(const database *db, enum database_entry at, void *word)
{
    typedef int32_t (*fn)(void *connection, void *word);
    return ((fn)entry(db, at))(db->connection, word);
}

/** Calls an entry that takes the connection and two words. */
static int32_t call2(const database *db, enum database_entry at, void *first, const void *second)
{
    typedef int32_t (*fn)(void *connection, void *first, const void *second);
    return ((fn)entry(db, at))(db->connection, first, second);
}

/** The database's answer to a run, from its thread: kept, and the worker woken. */
static void on_run(void *unused, int32_t result, void *data)
{
    (void)unused;
    save_query *query = (save_query *)data;
    query->answer = result;
    sysSemPost(query->answered, 1);
}

/** Connects and makes the handles a query takes; 0 when one fails. */
static int open_database(database *db)
{
    const void *core = xCore_GetInterface();
    db->table = core != NULL ? xCB_GetInterface(core) : NULL;
    if (db->table == NULL)
    {
        csu_log("no database interface");
        return 0;
    }
    typedef int32_t (*connect)(void **connection);
    return ((connect)entry(db, DB_CONNECT))(&db->connection) == 0 &&
           call1(db, DB_MAKE_SORT, &db->sort) == 0 &&
           call1(db, DB_MAKE_CONDITIONS, &db->conditions) == 0 &&
           call1(db, DB_MAKE_FIELDS, &db->fields) == 0 &&
           call1(db, DB_MAKE_RESULT, &db->result) == 0;
}

/** Frees what open_database made, as ps3_savedata_plugin's 0x35d64, then the interface. */
static void close_database(database *db)
{
    if (db->table == NULL)
    {
        return;
    }
    static const struct
    {
        enum database_entry free;
        size_t handle;
    } kHandles[] = {
        {DB_FREE_FIELDS, offsetof(database, fields)},
        {DB_FREE_CONDITIONS, offsetof(database, conditions)},
        {DB_FREE_SORT, offsetof(database, sort)},
        {DB_FREE_RESULT, offsetof(database, result)},
    };
    for (size_t i = 0; db->connection != NULL && i < sizeof kHandles / sizeof kHandles[0]; ++i)
    {
        void *handle = *(void **)((char *)db + kHandles[i].handle);
        if (handle != NULL)
        {
            call1(db, kHandles[i].free, handle);
        }
    }
    if (db->connection != NULL)
    {
        typedef int32_t (*disconnect)(void *connection);
        ((disconnect)entry(db, DB_DISCONNECT))(db->connection);
    }
    xCB_ReleaseInterface();
}

/** Adds the conditions of the saves a copy may take; 0 when one is refused. */
static int add_conditions(const database *db, const save_query *query)
{
    const condition conditions[] = {
        {SAVEDATA_KEY_OWNER, KIND_EQUAL, query->owner, {0, 0}},
        {SAVEDATA_KEY_DIR_PATH, KIND_STARTS_WITH, query->folder, {0, 0}},
        {SAVEDATA_KEY_ATTRIBUTE, KIND_EQUAL, "0", {0, 0}},
        {SAVEDATA_KEY_BROKEN, KIND_EQUAL, "0", {0, 0}},
        {SAVEDATA_KEY_STATUS, KIND_EQUAL, "1", {0, 0}},
    };
    for (size_t i = 0; i < sizeof conditions / sizeof conditions[0]; ++i)
    {
        if (call2(db, DB_ADD_CONDITION, db->conditions, &conditions[i]) != 0)
        {
            csu_log_value("condition refused", (uint32_t)i);
            return 0;
        }
    }
    return 1;
}

/** Runs the query and waits for its answer; 0 when it fails or no answer comes. */
static int run(save_query *query, const database *db)
{
    const sys_sem_attr_t attributes = {SEMAPHORE_PROTOCOL, SEMAPHORE_NOT_SHARED, 0, 0, 0, ""};
    if (sysSemCreate(&query->answered, &attributes, 0, 1) != 0)
    {
        return 0;
    }
    query->on = (device){DEVICE, 0};
    query->request = (run_request){&query->on, db->conditions, db->sort, db->result};
    query->answer_to = (run_answer){0, on_run, query, {0, 0}};
    query->answer = -1;
    int answered = call2(db, DB_RUN, &query->request, &query->answer_to) == 0;
    if (answered && sysSemWait(query->answered, ANSWER_MICROSECONDS) != 0)
    {
        // The callback may still come, into the query and its semaphore: both are kept.
        query->unanswered = 1;
        csu_log("database's answer not come");
        return 0;
    }
    sysSemDestroy(query->answered);
    if (answered && query->answer != 0)
    {
        csu_log_value("database's answer refused", (uint32_t)query->answer);
    }
    return answered && query->answer == 0;
}

/**
 * Reads a record's save folder and size: one in the user's savedata folder only.
 * @return 0 when it is none of a save folder's there
 */
static int read_record(const save_query *query, const database *db, uint64_t id, queried_save *save)
{
    typedef int32_t (*load)(void *connection, uint64_t id, void *fields);
    typedef int32_t (*bytes_of)(void *connection, void *fields, const char *key,
                                field_bytes *bytes);
    const bytes_of get = (bytes_of)entry(db, DB_FIELD_BYTES);
    field_bytes folder = {{0, 0}, NULL, 0, {0, 0, 0, 0}};
    field_bytes name = {{0, 0}, NULL, 0, {0, 0, 0, 0}};
    field_bytes size = {{0, 0}, NULL, 0, {0, 0, 0, 0}};
    if (((load)entry(db, DB_LOAD_RECORD))(db->connection, id, db->fields) != 0 ||
        get(db->connection, db->fields, SAVEDATA_KEY_DIR_PATH, &folder) != 0 ||
        get(db->connection, db->fields, SAVEDATA_KEY_FILE_NAME, &name) != 0 ||
        !db_field_is(folder.bytes, folder.length, query->folder) ||
        db_field_name(name.bytes, name.length, save->name) == 0)
    {
        return 0;
    }
    // The size the system's rows show, when the record has one (db_row_data.h); else none (0 KB).
    save->sized = get(db->connection, db->fields, SAVEDATA_KEY_SIZE, &size) == 0 &&
                  db_field_kilobytes(size.bytes, size.length, &save->kilobytes);
    return 1;
}

/** Reads the result's records; 0 when it cannot. */
static int read_records(save_query *query, const database *db)
{
    record_count counted = {0, {0, 0, 0, 0, 0, 0, 0}};
    typedef int32_t (*count_of)(void *connection, void *result, record_count *count);
    if (((count_of)entry(db, DB_RESULT_COUNT))(db->connection, db->result, &counted) != 0)
    {
        return 0;
    }
    const uint32_t count = counted.count > RECORDS_MAX ? RECORDS_MAX : counted.count;
    query->saves = count > 0 ? (queried_save *)vsh_new(count * sizeof(queried_save)) : NULL;
    if (count > 0 && query->saves == NULL)
    {
        return 0;
    }
    typedef int32_t (*next)(void *connection, void *result, record_id *id);
    for (uint32_t i = 0; i < count; ++i)
    {
        record_id id = {0, {0, 0, 0}};
        if (((next)entry(db, DB_NEXT_RECORD))(db->connection, db->result, &id) != 0)
        {
            return 0;
        }
        if (read_record(query, db, id.id, &query->saves[query->count]))
        {
            ++query->count;
        }
    }
    return 1;
}

/** The worker thread's entry: the query, start to end. */
static void work(void *data)
{
    save_query *query = (save_query *)data;
    database db = {NULL, NULL, NULL, NULL, NULL, NULL};
    static const field kFields[] = {{SAVEDATA_KEY_DIR_PATH, {0, 0, 0}},
                                    {SAVEDATA_KEY_FILE_NAME, {0, 0, 0}},
                                    {SAVEDATA_KEY_SIZE, {0, 0, 0}}};
    int answered = open_database(&db) && call2(&db, DB_ADD_FIELD, db.fields, &kFields[0]) == 0 &&
                   call2(&db, DB_ADD_FIELD, db.fields, &kFields[1]) == 0 &&
                   call2(&db, DB_ADD_FIELD, db.fields, &kFields[2]) == 0 &&
                   add_conditions(&db, query) && run(query, &db) && read_records(query, &db);
    if (!query->unanswered)
    {
        close_database(&db);
    }
    __atomic_store_n(&query->state, answered ? SAVE_QUERY_ANSWERED : SAVE_QUERY_FAILED,
                     __ATOMIC_RELEASE);
    sysThreadExit(0);
}

save_query *save_query_start(int32_t user)
{
    // One query at a time: a kept one is let go first, or, still running or never answered, keeps
    // its place, and no other starts.
    if (user < DESTINATION_USER_FIRST || user > DESTINATION_USER_LAST || !save_query_end_open(0))
    {
        return NULL;
    }
    save_query *query = (save_query *)vsh_new(sizeof(save_query));
    if (query == NULL)
    {
        return NULL;
    }
    *query = (save_query){0};
    query->mark = QUERY_MARK;
    query->state = SAVE_QUERY_RUNNING;
    csu_text_put_decimal(query->owner, 0, sizeof query->owner, (uint32_t)user, USER_DIGITS);
    size_t length = csu_text_append(query->folder, 0, sizeof query->folder, CSU_USER_HOME_DIR);
    length = csu_text_put_decimal(query->folder, length, sizeof query->folder, (uint32_t)user,
                                  USER_DIGITS);
    csu_text_append(query->folder, length, sizeof query->folder, SAVEDATA);
    // Kept before the worker starts, so that the module never stops under a worker it lost.
    if (!heap_address_file_write(CSU_QUERY_OPEN, query))
    {
        cellFsUnlink(CSU_QUERY_OPEN);
        vsh_delete(query);
        return NULL;
    }
    if (sysThreadCreate(&query->worker, work, query, WORKER_PRIORITY, WORKER_STACK_BYTES,
                        THREAD_JOINABLE, (char *)"csu_query") != 0)
    {
        cellFsUnlink(CSU_QUERY_OPEN);
        vsh_delete(query);
        return NULL;
    }
    return query;
}

enum save_query_state save_query_state_of(const save_query *query)
{
    return (enum save_query_state)__atomic_load_n(&query->state, __ATOMIC_ACQUIRE);
}

queried_save *save_query_saves(save_query *query, uint32_t *count)
{
    *count = query->count;
    return query->saves;
}

int save_query_end(save_query *query, uint32_t wait_microseconds)
{
    uint32_t waited = 0;
    while (save_query_state_of(query) == SAVE_QUERY_RUNNING && waited < wait_microseconds)
    {
        sysUsleep(WAIT_STEP_MICROSECONDS);
        waited += WAIT_STEP_MICROSECONDS;
    }
    if (save_query_state_of(query) == SAVE_QUERY_RUNNING)
    {
        return 0;
    }
    // Done: the worker only exits now, which the join waits for.
    if (!query->joined)
    {
        uint64_t exit_value = 0;
        sysThreadJoin(query->worker, &exit_value);
        query->joined = 1;
    }
    if (query->unanswered)
    {
        return 0;
    }
    cellFsUnlink(CSU_QUERY_OPEN);
    query->mark = 0;
    if (query->saves != NULL)
    {
        vsh_delete(query->saves);
    }
    vsh_delete(query);
    return 1;
}

int save_query_end_open(uint32_t wait_microseconds)
{
    save_query *query = (save_query *)heap_address_file_read(CSU_QUERY_OPEN, sizeof(save_query));
    if (query == NULL || query->mark != QUERY_MARK)
    {
        cellFsUnlink(CSU_QUERY_OPEN);
        return 1;
    }
    return save_query_end(query, wait_microseconds);
}

int save_query_stop(void)
{
    return save_query_end_open(STOP_WAIT_MICROSECONDS);
}
