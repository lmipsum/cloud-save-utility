// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/**
 * The pairs of the system's Saved Data Utility for PS3 saves, all but its title, as the Game
 * column's category_game.xml has them (Table sdps3, the same on 4.82 and 4.88; webMAN MOD ships a
 * copy of the file:
 * https://github.com/aldostools/webMAN-MOD/blob/master/_Projects_/updater/pkgfiles/USRDIR/xmb/category_game.xml).
 * The values are written as they are, '&' and all, as the system's own list files hold them.
 * @return a line per pair, each four tabs, the Pair element and a line end, as a list file's
 *         attribute table holds them: icon_rsc, icon_notation, action, ms_connection,
 *         sd_connection, cf_connection, mass_connection, data_connection
 */
std::string SavedDataUtilityPairs();

/**
 * The row of the system's Saved Data Utility for PS3 saves, which reads the pairs of the table its
 * key names (SavedDataUtilityPairs()).
 * @param key the row's key and attr, which names its table; written as it is, not escaped, so it
 *        must be a text an XML attribute holds as it is
 * @return exactly three tabs, <Query class="type:x-xmb/xmlsavedata-ps3" key="KEY" attr="KEY"/> with
 *         KEY the key, and a line end, as a list file's view holds a row
 */
std::string SavedDataUtilityItem(const std::string &key);
