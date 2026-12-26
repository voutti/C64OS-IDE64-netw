/*

 net.h - TCP connections for the C64 over PCLink

 Added to ideservd for the C64 OS network driver, 2026-12-26

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.
*/
#ifndef _NET_H
#define _NET_H

struct Driver;

/* Allow connections to "host[:port]". The name is looked up right away. */
extern int net_allow(const char *);
/* Log what is allowed */
extern void net_log(void);
/* Serve one network request, the command byte is already consumed. */
extern int net_request(const struct Driver *, unsigned int);
extern void net_close(void);

#endif
