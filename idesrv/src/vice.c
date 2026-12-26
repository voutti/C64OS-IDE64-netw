/*

 vice.c - A mostly working PCLink server for IDEDOS 0.9x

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
#include "vice.h"
#ifdef _VICE_H
#include <string.h>
#ifdef HAVE_WS2
#include "ws2.h"
#include "message.h"
#include "message.h"
#define SHUT_RDWR SD_BOTH
#else
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#endif
#include <stdio.h>

#include "eth.h"
#include "log.h"
#include "driver.h"
#include "timeout.h"

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 64245

#ifdef WSAAPI
#define REFUSED WSAECONNREFUSED
static SOCKET sock = INVALID_SOCKET;
static WSABUF wsabuf;
static WSAOVERLAPPED overlapped;
static int wsainited;
#ifdef _WS2_H
static int ws2_loaded;
#endif
#define sa_family_t short
#else
#define closesocket(s) close(s)
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define REFUSED ECONNREFUSED
static int sock = INVALID_SOCKET;
#endif
static unsigned char ebufi[1024], ebufo[1024];
static unsigned int ebufip, ebufop, ebufil;
static const char *i_addr;
static unsigned short i_port;
static int inited;
static Driver_errno driver_errno = DRIVER_EIO;

#ifdef WSAAPI
#define get_error() WSAGetLastError()
#else
#define get_error() (errno)
#define errormsg(err) strerror(err)
#endif

static Driver_errno flush(void);

static int initialize(void) {
    static struct sockaddr_in addr;
#ifdef WSAAPI
    BOOL tr = 1;
#else
    int tr = 1;
#endif

    driver_errno = DRIVER_EIO;
    inited = 0;

#ifdef WSAAPI
#ifdef _WS2_H
    if (!ws2_loaded) {
        log_print("Winsock 2 not found");
        return 1;
    }
#endif
    if (wsainited == 0) {
        WORD versionWanted = MAKEWORD(1, 1);
        WSADATA wsaData;
        int wsaerrno = WSAStartup(versionWanted, &wsaData);
        if (wsaerrno != 0) {
            log_printf("Cannot start winsock: %s(%d)", errormsg(wsaerrno), wsaerrno);
            return 1;
        }
        wsainited = 1;
    }
#endif

    if (addr.sin_family != AF_INET) {
        if (i_addr != NULL) {
            addr.sin_addr.s_addr = inet_addr(i_addr);
            if (addr.sin_addr.s_addr == INADDR_NONE) {
                static struct hostent *hp;
                if (hp == NULL) {
                    hp = gethostbyname(i_addr);
                    if (hp == NULL) {
#ifdef WSAAPI
                        int error = get_error();
                        log_printf("Can't resolve address of %s: %s(%d)", i_addr, errormsg(error), error);
#else
                        log_printf("Can't resolve address of %s: %s(%d)", i_addr, hstrerror(h_errno), h_errno);
#endif
                        return 1;
                    }
                }
                if (hp->h_addrtype != AF_INET || hp->h_addr == NULL || hp->h_length != sizeof addr.sin_addr) {
                    log_printf("Can't resolve address of %s", i_addr);
                    return 1;
                }
                memcpy(&addr.sin_addr, hp->h_addr, sizeof addr.sin_addr);
            }
        } else {
            addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        }
        addr.sin_port = htons(i_port);
        addr.sin_family = AF_INET;
    }

    if (sock == INVALID_SOCKET) {
        sock = socket(AF_INET, SOCK_STREAM, 0);
    }
    if (sock == INVALID_SOCKET) {
        int error = get_error();
        log_printf("Cannot open socket: %s(%d)", errormsg(error), error);
        return 1;
    }
#ifdef WSAAPI
    if (overlapped.hEvent == WSA_INVALID_EVENT) {
        memset(&overlapped, 0, sizeof overlapped);
        overlapped.hEvent = WSACreateEvent();
        if (overlapped.hEvent == WSA_INVALID_EVENT) {
            int error = get_error();
            log_printf("WSACreateEvent failed: %s(%d)", errormsg(error), error);
            return 1;
        }
    }
#endif

    if (connect(sock, (struct sockaddr *)&addr, sizeof addr) == SOCKET_ERROR) {
        int error = get_error();
        if (error == REFUSED) {
            log_printf("Waiting for VICE to show up");
        } else {
            log_printf("Cannot connect to %s:%u: %s(%d)", i_addr != NULL ? i_addr : "127.0.0.1", i_port, errormsg(error), error);
        }
        closesocket(sock);
        sock = INVALID_SOCKET;
        return 1;
    }
    if (setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (char *)&tr, sizeof tr) == SOCKET_ERROR) {
        int error = get_error();
        log_printf("Setting socket options failed: %s(%d)", errormsg(error), error);
    }

#ifdef WSAAPI
    memset(&wsabuf, 0, sizeof wsabuf);
    wsabuf.buf = (char *)ebufi;
    wsabuf.len = sizeof ebufi;
#endif
    log_printf("Connected to %s:%u", i_addr != NULL ? i_addr : "127.0.0.1", i_port);
    inited = 1;
    return 0;
}

static Driver_errno refill(int to) {
    if (driver_errno == DRIVER_SUCCESS) {
#ifdef WSAAPI
        int ret;
        DWORD n, f = 0;
        ebufip = ebufil = 0;
        WSAResetEvent(overlapped.hEvent);
        ret = WSARecv(sock, &wsabuf, 1, &n, &f, &overlapped, NULL);
        if (ret == SOCKET_ERROR) { 
            if (WSAGetLastError() != WSA_IO_PENDING) return DRIVER_EIO;
            n = WSAWaitForMultipleEvents(1, &overlapped.hEvent, TRUE, to != 0 ? (unsigned)to : WSA_INFINITE, TRUE);
            if (n == WSA_WAIT_TIMEOUT) {
                /* don't leave it pending, it'd take the data of the next one */
                CancelIo((HANDLE)sock);
                if (WSAGetOverlappedResult(sock, &overlapped, &n, TRUE, &f) == FALSE || n == 0) {
                    timeout_expired = 1;
                    return DRIVER_EIO;
                }
            }
            if (n == WSA_WAIT_FAILED) return DRIVER_EIO;
            if (WSAGetOverlappedResult(sock, &overlapped, &n, FALSE, &f) == FALSE) return DRIVER_EIO;
        } else if (ret != 0) return DRIVER_EIO;
        if (n == 0) return DRIVER_EIO;
#else
        int n;
        if (to) {
            struct pollfd poll_fd;
            memset(&poll_fd, 0, sizeof poll_fd);
            poll_fd.fd = sock;
            poll_fd.events = POLLIN;
            if (poll(&poll_fd, 1, to) == 0) {
                timeout_expired = 1;
                return DRIVER_EIO;
            }
        }
        n = recv(sock, (char *)ebufi, sizeof ebufi, 0);
        ebufip = ebufil = 0;
        if (n == SOCKET_ERROR || n <= 0) return DRIVER_EIO;
#endif
        ebufil = (unsigned int)n;
    }
    return driver_errno;
}

static int getb(int use_timeout) {
    unsigned char a;
    (void)use_timeout;
    if (ebufip >= sizeof ebufi || ebufip >= ebufil) {
        driver_errno = refill(1000);
        if (driver_errno != DRIVER_SUCCESS) return EOF;
    }
    a = ebufi[ebufip++];
    return a;
}

static void sendb(unsigned char a) {
    if (ebufop >= sizeof ebufo) {
        driver_errno = flush();
        if (driver_errno != DRIVER_SUCCESS) return;
    }
    ebufo[ebufop++] = a;
}

static void getbytes(unsigned char data[], unsigned int bytes) {
    while (ebufip + bytes > ebufil) {
        ebufil -= ebufip;
        memcpy(data, ebufi + ebufip, ebufil);
        data += ebufil; bytes -= ebufil;
        driver_errno = refill(1000);
        if (driver_errno != DRIVER_SUCCESS) return;
    }
    memcpy(data, ebufi + ebufip, bytes);
    ebufip += bytes;
}

static void sendbytes(const unsigned char data[], unsigned int bytes) {
    while (ebufop + bytes > sizeof ebufo) {
        memcpy(ebufo + ebufop, data, sizeof(ebufo) - ebufop);
        data += sizeof(ebufo) - ebufop;
        bytes -= sizeof(ebufo) - ebufop;
        ebufop = sizeof ebufo;
        driver_errno = flush();
        if (driver_errno != DRIVER_SUCCESS) return;
    }
    memcpy(ebufo + ebufop, data, bytes);
    ebufop += bytes;
}

static void eshutdown(void) {
    if (sock != INVALID_SOCKET) {
        if (inited) {
            shutdown(sock, SHUT_RDWR);
        }
        closesocket(sock);
        sock = INVALID_SOCKET;
    }
#ifdef WSAAPI
    if (overlapped.hEvent != WSA_INVALID_EVENT) {
        WSACloseEvent(overlapped.hEvent);
        overlapped.hEvent = WSA_INVALID_EVENT;
    }
    if (wsainited == 1) {
        WSACleanup();
        wsainited = 0;
    }
#endif
    inited = 0;
    return;
}

static Driver_errno flush(void) {
    if (ebufop && driver_errno == DRIVER_SUCCESS) {
        if (send(sock, (char *)ebufo, ebufop, MSG_NOSIGNAL) == SOCKET_ERROR) {
            int error = get_error();
            log_printf("Couldn't send: %s(%d)", errormsg(error), error);
            ebufop = 0;
            return DRIVER_EIO;
        }
        ebufop = 0;
    }
    return driver_errno;
}

static Driver_errno done(void) {
    return driver_errno;
}

static void turn(int m) {
    (void)m;
}

static int clean(void) {
    int result = timeout_expired;
    driver_errno = DRIVER_SUCCESS;
    do { 
        driver_errno = refill(20);
    } while (driver_errno == DRIVER_SUCCESS);
    timeout_expired = result;
    ebufip = 0;
    ebufop = 0;
    ebufil = 0;
    return result;
}

static int waitb(unsigned char ec) {
    int i;
    (void)ec;
    if (!inited) return DRIVER_ENODEV;
    driver_errno = DRIVER_SUCCESS;
    driver_errno = refill(0);
    if (driver_errno != DRIVER_SUCCESS) i = EOF;
    else i = getb(1);
    timeout_expired = 0;
    return (i != EOF) ? i : driver_errno;
}

static void destroy(void) { 
#ifdef _WS2_H
    if (ws2_loaded) {
        ws2_deinit();
        ws2_loaded = 0;
    }
#endif
}

static const Driver driver = {
    .mode         = M_VICE,
    .name         = "VICE",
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

const Driver *vice_driver(const char *addr, int port) {
    i_addr = addr;
    i_port = (port > 0 && port <= 65535) ? (unsigned short)port : SERVER_PORT;
#ifdef _WS2_H
    if (!ws2_loaded) {
        ws2_loaded = ws2_init();
    }
#endif
    log_printf("Using %s driver connecting to %s:%u", driver.name, i_addr ? i_addr : "127.0.0.1", i_port);
    return &driver;
}
#endif
