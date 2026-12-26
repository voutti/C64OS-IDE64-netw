/*

 message.c - A mostly working PCLink server for IDEDOS 0.9x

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
#include "message.h"
#include <stdarg.h>
#include <stdio.h>
#if defined _WIN32 || defined __CYGWIN__
#ifdef __CYGWIN__
#include <unistd.h>
#endif
#include <stdlib.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

void message(const char *format, ...) {
    va_list args;
    va_start(args, format);
#if defined _WIN32 || defined __CYGWIN__
#ifdef __CYGWIN__
    if (isatty(STDERR_FILENO)) {
        vfprintf(stderr, format, args);
    } else 
#endif
    {
        size_t s = vsnprintf(NULL, 0, format, args) + 1;
        char *str = (char *)malloc(s);
        if (str != NULL) {
            vsnprintf(str, s, format, args);
            MessageBox(NULL, str, "IDEservd", MB_OK);
            free(str);
        }
    }
#else
    vfprintf(stderr, format, args);
#endif
    va_end(args);
}

#if defined _WIN32 || defined __CYGWIN__
const char *errormsg(DWORD err) {
    static char msg[100];
    DWORD len = FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, err, MAKELANGID(LANG_ENGLISH, SUBLANG_DEFAULT), (LPSTR)&msg, sizeof msg, NULL);
    if (len == 0 && GetLastError() == ERROR_MR_MID_NOT_FOUND) return "Unknown error number";
    if (len > 0 && msg[len - 1] == '\n') len--;
    if (len > 0 && msg[len - 1] == '\r') len--;
    if (len > 0 && msg[len - 1] == '.') len--;
    msg[len] = 0;
    return msg;
}
#endif
