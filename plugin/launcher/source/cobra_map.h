// SPDX-License-Identifier: GPL-3.0-or-later
// Cobra's path map: its syscall 35 maps a path to another for the whole system, every process's
// file calls included, and a NULL target maps it back; as webMAN MOD maps idle_plugin to its proxy
// and its own XMB list file to another. A path maps every path that starts with it. The map lives
// in lv2 until the console restarts.

#ifndef CSU_COBRA_MAP_H
#define CSU_COBRA_MAP_H

/**
 * Maps a path to another, or back.
 * @param path the path, which every path starting with it is mapped by
 * @param target where it leads; NULL maps it back
 * @return 0 when Cobra took it; a negative error without Cobra
 */
int cobra_map_path(const char *path, const char *target);

#endif
