// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/**
 * The pairs of the system's Saved Data Utility for PS3 saves, but its title, as the Game column's
 * category_game.xml has them (Table sdps3, the same on 4.82 and 4.88): its icon, its action, the
 * storage media it lists a folder of, and its saves. A list file's attribute table holds them as
 * they are, '&' and all.
 * @return the pairs, indented as a list file's table holds them
 */
std::string SavedDataUtilityPairs();

/**
 * The row of the system's Saved Data Utility for PS3 saves, which reads its table's
 * SavedDataUtilityPairs().
 * @param key the row's key, which names its table
 * @return the row, indented as a list file's view holds it
 */
std::string SavedDataUtilityItem(const std::string &key);
