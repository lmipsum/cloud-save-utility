// SPDX-License-Identifier: GPL-3.0-or-later
#include "upload_query.h"

#include "csu_text.h"
#include "sdu_queries.h"

/** explore_plugin's condition of a group's list, the game's folder name after it (ELF 0x253268). */
#define GROUP_CONDITION "+Ap+Ps3SaveData:Common.fileName "

const char *upload_query(const destination *source, const char *list_query)
{
    return list_query[0] == '\0' && source->kind == DESTINATION_USER ? SDU_USER_SAVES_QUERY
                                                                     : list_query;
}

int upload_query_is_group(const char *query)
{
    return csu_text_contains(query, GROUP_CONDITION);
}
