/*

 arguments.h - A mostly working PCLink server for IDEDOS 0.9x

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
#ifndef _ARGUMENTS_H
#define _ARGUMENTS_H
#include "nameconversion.h"

#define VERSION2 "0.35I"
#define VERSION VERSION2 " 20250524 +net1"

typedef struct Arguments {
#if defined _WIN32 || defined __CYGWIN__
    int background;
#elif defined __DJGPP__
#else
    int background;
    int priority;
    int umask;
    int syslog;
    const char *user;
    const char *group;
#endif
    int default_partition;
    Nameconversion nameconversion;
    int debug, verbose;
    int no_identify;
    const char *root;
    const char *log;
    int hog;
    const char *device;
    unsigned short int lptport;
    const char *driver;
#ifndef __DJGPP__
    const char *sin_addr;
    unsigned char network;
#endif
} Arguments;

extern void init_arguments(Arguments *, int, char *[]);

#endif
