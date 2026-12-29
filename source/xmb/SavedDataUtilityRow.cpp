// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb/SavedDataUtilityRow.h"

#include "sdu_queries.h"

namespace
{
/** A pair the XMB reads as it is, as the system's own list files have it: '&' and all. */
std::string RawPair(const char *key, const char *value)
{
    return std::string("\t\t\t\t<Pair key=\"") + key + "\"><String>" + value + "</String></Pair>\n";
}
} // namespace

std::string SavedDataUtilityPairs()
{
    return RawPair("icon_rsc", "item_tex_ps3util") +
           RawPair("icon_notation", "WNT_XmbItemSavePS3") + RawPair("action", "exec_ps3savedata") +
           RawPair("ms_connection", SDU_MEMORY_STICKS_QUERY) +
           RawPair("sd_connection", SDU_SD_CARDS_QUERY) +
           RawPair("cf_connection", SDU_CF_CARDS_QUERY) +
           RawPair("mass_connection", SDU_USB_DEVICES_QUERY) +
           RawPair("data_connection", SDU_SAVES_QUERY);
}

std::string SavedDataUtilityItem(const std::string &key)
{
    return "\t\t\t<Query class=\"type:x-xmb/xmlsavedata-ps3\" key=\"" + key + "\" attr=\"" + key +
           "\"/>\n";
}
