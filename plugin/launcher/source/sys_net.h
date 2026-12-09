// SPDX-License-Identifier: GPL-3.0-or-later
// The VSH's sys_net library, as the launcher imports it by NID (its stubs/ exports.yml): the
// system's own sockets, which need neither the C library nor a start of the network library.

#ifndef CSU_SYS_NET_H
#define CSU_SYS_NET_H

/** socket: a new socket of a family and type; a negative value if none. */
int sys_net_socket(int family, int type, int protocol);
/** connect: connects a socket to an address; 0 once connected. */
int sys_net_connect(int socket, const void *address, unsigned int length);
/** socketclose: closes a socket. */
int sys_net_socketclose(int socket);

#endif
