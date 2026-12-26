/*

 pc64.c - A mostly working PCLink server for IDEDOS 0.9x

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
#include "pc64.h"
#ifdef _PC64_H
#include <errno.h>
#include <unistd.h>
#include <stdio.h>

#include "log.h"
#include "driver.h"
#include "parport.h"
#include "timeout.h"

#define DEFAULT_IOPORT 0x378

static const Driver *driverp;
#ifdef PORTIO
static unsigned short int IOPORT, STATPORT;
#endif
static int pc64s;
static const char *i_dev;
static unsigned int i_port;
static int inited;
static Driver_errno driver_errno = DRIVER_EIO;

static int busy_wait;

static int initialize(void) {
    int ret;

    driver_errno = DRIVER_EIO;
    inited = 0;
    ret = parport_init(i_dev, i_port);
    if (ret != 0) return ret;
    timeout_init();
    inited = 1;
    return 0;
}

#ifdef INPOUT32
static int getbio32(int use_timeout) {
    unsigned char b, a;
    if (driver_errno != DRIVER_SUCCESS) return EOF;
    if (use_timeout) timeout_set(1);

    while (inp32(STATPORT) < 0x80 && !timeout_expired);
    if (!pc64s) {
        oup32(IOPORT, 0x80);
        b = inp32(STATPORT);
        oup32(IOPORT, 0x00);
        b = (b & 0x78) >> 3;
        while (inp32(STATPORT) >= 0x80 && !timeout_expired);
        oup32(IOPORT, 0x80);
    } else {
        b = inp32(STATPORT);
        oup32(IOPORT, 0x08);
        b = (b & 0x78) >> 3;
        while (inp32(STATPORT) >= 0x80 && !timeout_expired);
    }
    a = inp32(STATPORT);
    oup32(IOPORT, 0x00);
    b |= (a & 0x78) << 1;
    if (timeout_expired) {
        driver_errno = DRIVER_EIO;
        return EOF;
    }
    return b;
}

static void sendbio32(unsigned char b) {
    unsigned char a;
    if (driver_errno != DRIVER_SUCCESS) return;
    timeout_set(1);
    if (!pc64s) {
        a = (b & 0x0f) | 0x80;
        while (inp32(STATPORT) < 0x80 && !timeout_expired);
        oup32(IOPORT, a);
        oup32(IOPORT, a & 0x0f);
        b = (b >> 4) | 0x80;
        while (inp32(STATPORT) >= 0x80 && !timeout_expired);
        oup32(IOPORT, b);
        oup32(IOPORT, b & 0x0f);
    } else {
        a = (b & 0x07);
        while (inp32(STATPORT) < 0x80 && !timeout_expired);
        oup32(IOPORT, a);
        oup32(IOPORT, a | 8);
        a = (((b >> 3) & 3) | (b & 0x04)) ^ 0x0d;
        while (inp32(STATPORT) >= 0x80 && !timeout_expired);
        oup32(IOPORT, a);
        a = (b >> 5) ^ 3 ^ ((b >> 2) & 1);
        while (inp32(STATPORT) & 0x08 && !timeout_expired);
        oup32(IOPORT, a);
    }
    if (timeout_expired) driver_errno = DRIVER_EIO;
}

static int waitbio32(unsigned char ec) {
    unsigned int dyntime = 1;
    int i;
    (void)ec;
    if (!inited) return DRIVER_ENODEV;
    do {
        timeout_cancel();
        oup32(IOPORT, inp32(IOPORT) & (~8));
        do {
            while (inp32(STATPORT) < 0x80) {
                if (busy_wait) continue;
                udelay(dyntime);
                if (signal_received) return DRIVER_EINTR;
                if (dyntime < 16384) dyntime <<= 1;
            }
        } while ((inp32(STATPORT) & 0x78) == 0);
        timeout_expired = 0;
        driver_errno = DRIVER_SUCCESS;
        i = getbio32(1);
    } while (i == EOF);
    timeout_cancel();
    return (unsigned char)i;
}
#elif defined PARPORT
static int getbparport(int use_timeout) {
    unsigned char b, a;
    unsigned char c;
    if (driver_errno != DRIVER_SUCCESS) return EOF;
    if (use_timeout) timeout_set(1);

    do {
        parport(PARPORT_RSTATUS, &b);
        if (b & PARPORT_STATUS_BUSY) break;
    } while (!timeout_expired);
    if (!pc64s) {
        c = 0x80; parport(PARPORT_WDATA, &c);
        parport(PARPORT_RSTATUS, &b);
        c = 0x00; parport(PARPORT_WDATA, &c);
    } else {
        parport(PARPORT_RSTATUS, &b);
        c = 0x08; parport(PARPORT_WDATA, &c);
    }
    b = (b & 0x78) >> 3;
    do {
        parport(PARPORT_RSTATUS, &a);
        if (!(a & PARPORT_STATUS_BUSY)) break;
    } while (!timeout_expired);
    if (!pc64s) {
        c = 0x80; parport(PARPORT_WDATA, &c);
    }
    parport(PARPORT_RSTATUS, &a);
    c = 0x00; parport(PARPORT_WDATA, &c);
    b |= (a & 0x78) << 1;
    if (timeout_expired) {
        driver_errno = DRIVER_EIO;
        return EOF;
    }
    return b;
}

static void sendbparport(unsigned char b) {
    unsigned char a;
    if (driver_errno != DRIVER_SUCCESS) return;
    timeout_set(1);
    if (!pc64s) {
        a = (b & 0x0f) | 0x80;
    } else {
        a = (b & 0x07);
    }
    do {
        unsigned char c;
        parport(PARPORT_RSTATUS, &c);
        if (c & PARPORT_STATUS_BUSY) break;
    } while (!timeout_expired);
    parport(PARPORT_WDATA, &a);
    if (!pc64s) {
        a &= 0x0f; parport(PARPORT_WDATA, &a);
        b = (b >> 4) | 0x80;
    } else {
        a |= 8; parport(PARPORT_WDATA, &a);
        a = (((b >> 3) & 3) | (b & 0x04)) ^ 0x0d;
    }
    do {
        unsigned char c;
        parport(PARPORT_RSTATUS, &c);
        if (!(c & PARPORT_STATUS_BUSY)) break;
    } while (!timeout_expired);
    if (!pc64s) {
        parport(PARPORT_WDATA, &b);
        b &= 0x0f; parport(PARPORT_WDATA, &b);
    } else {
        parport(PARPORT_WDATA, &a);
        a = (b >> 5) ^ 3 ^ ((b >> 2) & 1);
        do {
            unsigned char c;
            parport(PARPORT_RSTATUS, &c);
            if (!(c & PARPORT_STATUS_ERROR)) break;
        } while (!timeout_expired);
        parport(PARPORT_WDATA, &a);
    }
    if (timeout_expired) driver_errno = DRIVER_EIO;
}

static int waitbparport(unsigned char ec) {
    unsigned int dyntime = 1;
    int i;
    (void)ec;
    if (!inited) return DRIVER_ENODEV;
    do {
        unsigned char b;
        timeout_cancel();
        if (parport(PARPORT_RDATA, &b) == -1) return DRIVER_ENODEV;
        b &= ~8; if (parport(PARPORT_WDATA, &b)) return DRIVER_ENODEV;
        for (;;) {
            if (parport(PARPORT_RSTATUS, &b) == -1) return DRIVER_ENODEV;
            if (b & PARPORT_STATUS_BUSY) {
                if (parport(PARPORT_RSTATUS, &b) == -1) return DRIVER_ENODEV;
                if (b & 0x78) break;
            }
            if (busy_wait) continue;
            udelay(dyntime);
            if (signal_received) return DRIVER_EINTR;
            if (dyntime < 16384) dyntime <<= 1;
        }
        timeout_expired = 0;
        driver_errno = DRIVER_SUCCESS;
        i = getbparport(1);
    } while (i == EOF);
    timeout_cancel();
    return (unsigned char)i;
}
#endif

#ifdef PORTIO
static int getb(int use_timeout) {
    unsigned char b, a;
    if (driver_errno != DRIVER_SUCCESS) return EOF;
    if (use_timeout) timeout_set(1);

    while (inb(STATPORT) < 0x80 && !timeout_expired);
    if (!pc64s) {
        outb(0x80, IOPORT);
        b = inb(STATPORT);
        outb(0x00, IOPORT);
        b = (b & 0x78) >> 3;
        while (inb(STATPORT) >= 0x80 && !timeout_expired);
        outb(0x80, IOPORT);
    } else {
        b = inb(STATPORT);
        outb(0x08, IOPORT);
        b = (b & 0x78) >> 3;
        while (inb(STATPORT) >= 0x80 && !timeout_expired);
    }
    a = inb(STATPORT);
    outb(0x00, IOPORT);
    b |= (a & 0x78) << 1;
    if (timeout_expired) {
        driver_errno = DRIVER_EIO;
        return EOF;
    }
    return b;
}

static void sendb(unsigned char b) {
    unsigned char a;
    if (driver_errno != DRIVER_SUCCESS) return;
    timeout_set(1);
    if (!pc64s) {
        a = (b & 0x0f) | 0x80;
        while (inb(STATPORT) < 0x80 && !timeout_expired);
        outb(a, IOPORT);
        outb(a & 0x0f, IOPORT);
        b = (b >> 4) | 0x80;
        while (inb(STATPORT) >= 0x80 && !timeout_expired);
        outb(b, IOPORT);
        outb(b & 0x0f, IOPORT);
    } else {
        a = (b & 0x07);
        while (inb(STATPORT) < 0x80 && !timeout_expired);
        outb(a, IOPORT);
        outb(a | 8, IOPORT);
        a = (((b >> 3) & 3) | (b & 0x04)) ^ 0x0d;
        while (inb(STATPORT) >= 0x80 && !timeout_expired);
        outb(a, IOPORT);
        a = (b >> 5) ^ 3 ^ ((b >> 2) & 1);
        while (inb(STATPORT) & 0x08 && !timeout_expired);
        outb(a, IOPORT);
    }
    if (timeout_expired) driver_errno = DRIVER_EIO;
}

static int waitb(unsigned char ec) {
    unsigned int dyntime = 1;
    int i;
    (void)ec;
    if (!inited) return DRIVER_ENODEV;
    do {
        timeout_cancel();
        outb(inb(IOPORT) & (~8), IOPORT);
        do {
            while (inb(STATPORT) < 0x80) {
                if (busy_wait) continue;
                udelay(dyntime);
                if (signal_received) return DRIVER_EINTR;
                if (dyntime < 16384) dyntime <<= 1;
            }
        } while ((inb(STATPORT) & 0x78) == 0);
        timeout_expired = 0;
        driver_errno = DRIVER_SUCCESS;
        i = getb(1);
    } while (i == EOF);
    timeout_cancel();
    return (unsigned char)i;
}
#else
static int getb(int use_timeout) {
    (void)use_timeout;
    return EOF;
}
static void sendb(unsigned char a) {
    (void)a;
    return;
}
static int waitb(unsigned char ec) {
    (void)ec;
    return DRIVER_ENODEV;
}
#endif

static void getbytes(unsigned char data[], unsigned int bytes) {
    unsigned int i;
    if (driver_errno != DRIVER_SUCCESS) return;
    for (i = 0; i < bytes; i++) {
        int j = driverp->getb((i & 255) == 0);
        if (j == EOF) return;
        data[i] = (unsigned char)j;
    }
}

static void sendbytes(const unsigned char data[], unsigned int bytes) {
    unsigned int i;
    for (i = 0; i < bytes; i++) {
        driverp->sendb(data[i]);
    }
}

static void eshutdown(void) {
    parport_deinit();
    timeout_deinit();
    inited = 0;
    return;
}

static Driver_errno flush(void) {
    timeout_cancel();
    return driver_errno;
}

static Driver_errno done(void) {
    timeout_cancel();
    return driver_errno;
}

static void turn(int m) {
    (void)m;
}

static int clean(void) {
    return timeout_expired;
}

static void destroy(void) {
#ifdef INPOUT32
    parport_libdeinit();
#endif
}

static Driver driver = {
    .mode         = M_NONE,
    .name         = "",
    .initialize   = initialize,
    .getb         = getb,
    .sendb        = sendb,
    .getbytes     = getbytes,
    .sendbytes    = sendbytes,
    .shutdown     = eshutdown,
    .flush        = flush,
    .done         = done,
    .turn         = turn,
    .wait         = waitb,
    .clean        = clean,
    .destroy      = destroy,
};

static const Driver *parport_driver_generic(const char *name, enum e_modes mode) {
    driver.name = name;
    driver.mode = mode;
#ifdef INPOUT32
    if (parport_libinit()) {
        driver.getb = getbio32;
        driver.sendb = sendbio32;
        driver.wait = waitbio32;
    } else {
        driver.getb = getb;
        driver.sendb = sendb;
        driver.wait = waitb;
    }
#elif defined PARPORT
    if (i_dev != NULL) {
        driver.getb = getbparport;
        driver.sendb = sendbparport;
        driver.wait = waitbparport;
    } else {
        driver.getb = getb;
        driver.sendb = sendb;
        driver.wait = waitb;
    }
#endif

    if (i_dev != NULL) {
        log_printf("Using %s driver on device %s", name, i_dev);
    } else {
        log_printf("Using %s driver at port %x", name, i_port);
    }
    driverp = &driver;
    return &driver;
}

const Driver *pc64_driver(const char *dev, int port, int hog) {
    busy_wait = hog;
    i_dev = dev;
    pc64s = 0;
    if (port == 0) port = DEFAULT_IOPORT;
    i_port = port & 0xffff;
#ifdef PORTIO
    IOPORT = (unsigned short int)port;
    STATPORT = (unsigned short int)(port + 1);
#endif
    return parport_driver_generic("PC64", M_PC64);
}

const Driver *pc64s_driver(const char *dev, int port, int hog) {
    busy_wait = hog;
    i_dev = dev;
    pc64s = 1;
    if (port == 0) port = DEFAULT_IOPORT;
    i_port = port & 0xffff;
#ifdef PORTIO
    IOPORT = (unsigned short int)port;
    STATPORT = (unsigned short int)(port + 1);
#endif
    return parport_driver_generic("PC64S", M_PC64S);
}
#endif
