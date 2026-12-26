/*

 arguments.c - A mostly working PCLink server for IDEDOS 0.9x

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

#include "arguments.h"
#include <stdlib.h>
#ifdef __GNU_LIBRARY__
#include <getopt.h>
#else
#include "getopt.h"
#endif
#include "message.h"
#include "net.h"

enum {
    HELP = 256, USAGE, DEFAULT_PARTITION
};

static const struct option long_options[] = {
#if defined _WIN32 || defined __CYGWIN__
    {"background", no_argument, NULL, 'b'},
#elif defined __DJGPP__
#else
    {"background", no_argument, NULL, 'b'},
    {"foreground", no_argument, NULL, 'f'},
    {"user", required_argument, NULL, 'u'},
    {"group", required_argument, NULL, 'g'},
    {"nice", required_argument, NULL, 'n'},
    {"umask", required_argument, NULL, 'U'},
    {"syslog", no_argument, NULL, 's'},
#endif
    {"default-partition", required_argument, NULL, DEFAULT_PARTITION},
    {"root", required_argument, NULL, 'r'},
    {"log", required_argument, NULL, 'l'},
    {"allprg", no_argument, NULL, 'P'},
    {"dot-type", no_argument, NULL, 'F'},
    {"comma-type", no_argument, NULL, 'C'},
    {"help", no_argument, NULL, HELP},
    {"usage", no_argument, NULL, USAGE},
    {"version", no_argument, NULL, 'V'},
    {"hog", no_argument, NULL, 'h'},
    {"debug", no_argument, NULL, 'D'},
    {"verbose", no_argument, NULL, 'v'},
    {"no-identify", no_argument, NULL, 'I'},
    {"device", required_argument, NULL, 'd'},
    {"mode", required_argument, NULL, 'm'},
    {"lptport", required_argument, NULL, 'p'},
#ifndef __DJGPP__
    {"ipaddress", required_argument, NULL, 'i'},
    {"network", required_argument, NULL, 'N'},
    {"connect", required_argument, NULL, 'c'},
#endif
    {NULL, no_argument, NULL, 0}
};

void init_arguments(Arguments *arguments, int argc, char *argv[]) {
    int c;

    arguments->nameconversion = NC_FORCEDOT;
#if defined _WIN32 || defined __CYGWIN__
#elif defined __DJGPP__
#else
    arguments->umask = -1;
#endif

    for (;;) {
        int option_index = 0;

        c = getopt_long(argc, argv,
#if defined _WIN32 || defined __CYGWIN__
                        "m:r:l:CFP?VbhvDId:p:i:N:c:"
#elif defined __DJGPP__
                        "m:r:l:CFP?VhvDId:p:"
#else
                        "m:u:g:r:l:n:CfFPs?VbhvDId:p:i:N:U:c:"
#endif
                        , long_options, &option_index);
        if (c == -1) {
            if (optind == argc) break;
            c = '?';
        }

        switch (c) {
        case HELP:
        case '?':
            message(
                   "Usage: ideservd [OPTION...]\n"
                   "IDEDOS 0.9x PCLink fileserver\n"
                   "\n"
#if defined _WIN32 || defined __CYGWIN__
                   "  -b, --background   \t     Start minimized to tray\n"
                   "  -c, --connect=HOST[:PORT]  Allow the C64 to connect there (port 6400)\n"
                   "  -C, --comma-type  \t     Create comma file types\n"
                   "  -d, --device=COMx\t     Serial port device (COM1)\n"
                   "      --default-partition=n  Default partition\n"
                   "  -F, --dot-type\t     Create dot file types\n"
#elif defined __DJGPP__
                   "  -C, --comma-type\t     Create comma file types\n"
                   "  -d, --device=COMx\t     Serial port device (COM1)\n"
                   "      --default-partition=n  Default partition\n"
                   "  -F, --dot-type\t     Create dot file types\n"
#else
                   "  -b, --background\t     Fork into background\n"
                   "  -c, --connect=HOST[:PORT]  Allow the C64 to connect there (port 6400)\n"
                   "  -C, --comma-type\t     Create comma file types\n"
                   "  -d, --device=DEVICE\t     Device (/dev/parport0 or /dev/ttyS0)\n"
                   "      --default-partition=n  Default partition\n"
                   "  -f, --foreground\t     Single process, exit if device gone\n"
                   "  -F, --dot-type\t     Create dot file types\n"
                   "  -g, --group=GROUP\t     Group under we run (nogroup)\n"
#endif
                   "  -h, --hog\t\t     CPU hog (off)\n"
#ifndef __DJGPP__
                   "  -i, --ipaddress=IP\t     IP address of VICE or network card\n"
#endif
                   "  -I, --no-identify\t     Don't let programs know the drive type\n"
                   "  -l, --log=FILE\t     Logfile (stdout)\n"
#if defined _WIN32 || defined __CYGWIN__
                   "  -m, --mode=MODE\t     Mode (x1541, xe1541, xm1541, xa1541,\n"
                   "\t\t\t     pc64, pc64s, rs232, rs232s, usb, vice, eth)\n"
#elif defined __DJGPP__
                   "  -m, --mode=MODE\t     Mode (x1541, xe1541, xm1541, xa1541,\n"
                   "\t\t\t     pc64, pc64s, rs232, rs232s)\n"
#else
                   "  -m, --mode=MODE\t     Mode (x1541, xe1541, xm1541, xa1541,\n"
                   "\t\t\t     pc64, pc64s, rs232, rs232s, usb, vice, eth)\n"
                   "  -n, --nice=ADJUST\t     Adjust nice level (0)\n"
#endif
#ifndef __DJGPP__
                   "  -N, --network=NUM\t     Network number (0) or VICE (64245)\n"
#endif
                   "  -p, --lptport=IOPORT\t     Printer port address (0x378)\n"
                   "  -P, --allprg\t\t     Almost everything to PRG\n"
                   "  -r, --root=DIRECTORY\t     Root directory (.)\n"
#if defined _WIN32 || defined __CYGWIN__ || defined __DJGPP__
#else
                   "  -s, --syslog\t\t     Use syslog for logging\n"
                   "  -u, --user=USER\t     User under we run (nobody)\n"
                   "  -U, --umask=UMASK\t     Umask of file creation\n"
#endif
                   "  -v, --verbose\t\t     Verbose logging\n"
                   "  -?, --help\t\t     Give this help list\n"
                   "      --usage\t\t     Give a short usage message\n"
                   "  -V, --version\t\t     Print program version\n"
                   "\n"
                   "Mandatory or optional arguments to long options are also mandatory or optional\n"
                   "for any corresponding short options.\n"
                   "\n"
                   "Report bugs to <soci@c64.rulez.org>.\n"
                   );
            exit(EXIT_SUCCESS);
        case USAGE:
            message(
#if defined _WIN32 || defined __CYGWIN__
                   "Usage: ideservd [-CFhPv?V] [-m MODE] [-d COMx] [-p IOPORT] [-i IP] [-N NUM]\n"
                   "        [-r DIRECTORY] [-l FILE] [--mode MODE] [--allprg] [--comma-type]\n"
                   "        [--dot-type] [--device DEVICE] [--lptport=IOPORT] [--ipaddress IP]\n"
                   "        [--network NUM] [--root=DIRECTORY] [--background] [--log=FILE] [--hog]\n"
                   "        [--verbose] [--connect=HOST[:PORT]] [--no-identify] [--help]\n"
                   "        [--usage] [--version]\n"
#elif defined __DJGPP__
                   "Usage: ideservd [-CFhPv?V] [-m MODE] [-d COMx] [-p IOPORT] [-i IP] [-N NUM]\n"
                   "        [-r DIRECTORY] [-l FILE] [--mode MODE] [--allprg] [--comma-type]\n"
                   "        [--dot-type] [--device DEVICE] [--lptport=IOPORT] [--root=DIRECTORY]\n"
                   "        [--log=FILE] [--hog] [--verbose] [--no-identify] [--help] [--usage]\n"
                   "        [--version]\n"
#else
                   "Usage: ideservd [-bCfFhPsUv?V] [-m MODE] [-d DEVICE] [-p IOPORT] [-i IP] [-N NUM]\n"
                   "        [-r DIRECTORY] [-l FILE] [-u USER] [-g GROUP] [-n ADJUST] [--mode MODE]\n"
                   "        [--allprg] [--comma-type] [--dot-type] [--device DEVICE] [--foreground]\n"
                   "        [--lptport=IOPORT] [--ipaddress IP] [--network NUM] [--root=DIRECTORY]\n"
                   "        [--group=GROUP] [--syslog] [--user=USER] [--umask=UMASK] [--background]\n"
                   "        [--log=FILE] [--nice=ADJUST] [--hog] [--verbose]\n"
                   "        [--connect=HOST[:PORT]] [--no-identify] [--help] [--usage] [--version]\n"
#endif
                  );
            exit(EXIT_SUCCESS);
        case 'V':
            message("ideservd " VERSION "\n");
            exit(EXIT_SUCCESS);
#if defined _WIN32 || defined __CYGWIN__
        case 'b': arguments->background = 1; break;
#elif defined __DJGPP__
#else
        case 'b': arguments->background = 1; break;
        case 'f': arguments->background = -1; break;
        case 'u': arguments->user = optarg; break;
        case 'g': arguments->group = optarg; break;
        case 'n': arguments->priority = strtol(optarg, NULL, 0); break;
        case 'U': arguments->umask = strtol(optarg, NULL, 0); break;
        case 's': arguments->syslog = 1; break;
#endif
        case DEFAULT_PARTITION: arguments->default_partition = strtol(optarg, NULL, 0) & 0xff; break;
        case 'C': arguments->nameconversion = NC_FORCECOMMA; break;
        case 'P': arguments->nameconversion = NC_IGNOREDOT; break;
        case 'F': arguments->nameconversion = NC_FORCEDOT; break;
        case 'D': arguments->debug = 1; break;
        case 'v': arguments->verbose = 1; break;
        case 'I': arguments->no_identify = 1; break;
        case 'l': arguments->log = optarg; break;
        case 'r': arguments->root = optarg; break;
        case 'h': arguments->hog = 1; break;
        case 'd': arguments->device = optarg; break;
        case 'm': arguments->driver = optarg; break;
        case 'p': arguments->lptport = strtol(optarg, NULL, 0) & 0xffff; break;
#ifndef __DJGPP__
        case 'i': arguments->sin_addr = optarg; break;
        case 'N': arguments->network = strtol(optarg, NULL, 0) & 0xff; break;
        case 'c': if (net_allow(optarg)) exit(EXIT_FAILURE); break;
#endif
        default:
            exit(EXIT_FAILURE);
        }
    }
#if defined _WIN32 || defined __CYGWIN__
#else
#ifndef __DJGPP__
    if (!arguments->syslog)
#endif 
    {
        if (arguments->log == NULL) {
            arguments->log = "-";
        }
    }
#endif
}

