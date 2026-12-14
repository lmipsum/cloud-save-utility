// SPDX-License-Identifier: GPL-3.0-or-later
#include "select_row_texts.h"

#include <stddef.h>

#include "csu_text.h"
#include "save_batch.h"
#include "sys_prx_for_user.h"
#include "vsh_types.h"

/** What a read of the index makes: the save's texts in a block of their own, or NULL. */
typedef struct
{
    const char *name;
    select_row_texts *read;
} texts_read;

/** Copies a text after the block's last, and returns where it is. */
static const char *put_text(char **at, const char *text)
{
    const size_t bytes = _sys_strlen(text) + 1;
    char *copy = *at;
    csu_text_append(copy, 0, bytes, text);
    *at += bytes;
    return copy;
}

/** A save's texts in one block, the texts after the struct; NULL when the heap has no room. */
static select_row_texts *make_texts(const char *name, const char *subtitle, const char *detail)
{
    const size_t bytes = sizeof(select_row_texts) + _sys_strlen(name) + _sys_strlen(subtitle) +
                         _sys_strlen(detail) + 3;
    select_row_texts *texts = (select_row_texts *)vsh_new((unsigned int)bytes);
    if (texts == NULL)
    {
        return NULL;
    }
    char *at = (char *)(texts + 1);
    texts->name = put_text(&at, name);
    texts->subtitle = put_text(&at, subtitle);
    texts->detail = put_text(&at, detail);
    return texts;
}

/** Takes the save's texts from the index. */
static void keep_texts(const char *subtitle, const char *detail, void *data)
{
    texts_read *read = (texts_read *)data;
    read->read = make_texts(read->name, subtitle, detail);
}

const select_row_texts *select_row_texts_of(select_row_texts **kept, const char *name)
{
    if (*kept != NULL && _sys_strcmp((*kept)->name, name) == 0)
    {
        return *kept;
    }
    texts_read read = {name, NULL};
    save_batch_read_texts(name, keep_texts, &read);
    if (read.read == NULL)
    {
        return NULL;
    }
    select_row_texts_free(kept);
    *kept = read.read;
    return *kept;
}

int select_row_texts_keep(select_row_texts **kept, const char *name, const char *subtitle,
                          const char *detail)
{
    select_row_texts *texts = make_texts(name, subtitle, detail);
    if (texts == NULL)
    {
        return 0;
    }
    select_row_texts_free(kept);
    *kept = texts;
    return 1;
}

void select_row_texts_free(select_row_texts **kept)
{
    if (*kept != NULL)
    {
        vsh_delete(*kept);
        *kept = NULL;
    }
}
