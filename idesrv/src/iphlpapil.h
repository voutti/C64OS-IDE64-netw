/*

 iphlpapil.h

 Written by
  Kajtar Zsolt <soci@c64.rulez.org>

    This file is part of IDEDOS the IDE64 disk operating system
    See README for copyright notice.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/
#ifdef HAVE_WS2
#ifndef _IPHLPAPIL_H
#define _IPHLPAPIL_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <iprtrmib.h>

typedef DWORD (WINAPI *lpGetIpAddrTable)(PMIB_IPADDRTABLE, PULONG, WINBOOL);

extern lpGetIpAddrTable GetIpAddrTable;

extern int iphlpapi_init(void);
extern void iphlpapi_deinit(void);
#endif
#endif
