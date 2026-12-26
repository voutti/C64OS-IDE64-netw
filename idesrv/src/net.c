/*

 net.c - TCP connections for the C64 over PCLink

 Added to ideservd for the C64 OS network driver, 2026-12-26

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

 The protocol is described in NETWORK.md. Nothing here may block, as file
 serving waits meanwhile.
*/
#include "net.h"
#ifndef __DJGPP__
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include "driver.h"
#include "crc8.h"
#include "log.h"
#include "message.h"
#include "ideservd.h"

#define PROTOCOL_VERSION 1
#define DEFAULT_PORT 6400
#define CONNECT_TIMEOUT 10
#define MAX_ALLOWED 16

enum { CMD_HELLO, CMD_OPEN, CMD_CLOSE, CMD_EXCHANGE };
enum { NET_CLOSED, NET_CONNECTED, NET_CONNECTING, NET_DENIED, NET_FAILED };

#ifdef _WIN32
/* ws2.c has variables named like the winsock functions, so those can't be
   linked in directly. Look them up here as well. */
#define FUNCTIONS(F) F(WSAStartup) F(WSAGetLastError) F(gethostbyname) \
    F(htons) F(socket) F(ioctlsocket) F(setsockopt) F(getsockopt) \
    F(connect) F(select) F(send) F(recv) F(closesocket)
#define DECLARE(name) static __typeof__(name) *p_##name;
FUNCTIONS(DECLARE)
#define WS(name) p_##name
#define get_error() WS(WSAGetLastError)()
#define again(e) ((e) == WSAEWOULDBLOCK)
#define in_progress(e) ((e) == WSAEWOULDBLOCK)
#else
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define WS(name) name
#define closesocket(s) close(s)
#define get_error() (errno)
#define errormsg(e) strerror(e)
#define again(e) ((e) == EAGAIN || (e) == EWOULDBLOCK || (e) == EINTR)
#define in_progress(e) ((e) == EINPROGRESS || (e) == EINTR)
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static struct {
    char name[256]; /* "host:port" in lower case */
    struct sockaddr_in addr;
} allowed[MAX_ALLOWED];
static unsigned int allowed_count;

static SOCKET sock = INVALID_SOCKET;
static unsigned char state = NET_CLOSED;
static time_t started;
static const char *peer = "";

/* The last exchange, to be repeated if the C64 has not got the reply */
static unsigned char reply[3 + 255 + 2];
static unsigned int reply_len;
static unsigned char last_seq;

static int startup(void) {
#ifdef _WIN32
    static int started_up;
    WSADATA data;
    HINSTANCE lib;
    if (started_up) return 0;
    lib = LoadLibraryA("ws2_32.dll");
    if (lib == NULL) return 1;
#define LOOKUP(name) p_##name = (__typeof__(p_##name))(void *)GetProcAddress(lib, #name); \
    if (p_##name == NULL) return 1;
    FUNCTIONS(LOOKUP)
    if (WS(WSAStartup)(MAKEWORD(2, 2), &data) != 0) return 1;
    started_up = 1;
#endif
    return 0;
}

/* Lower case for ASCII and PETSCII, and the default port if there's none.
   Returns the port number or 0 if it's not usable. */
static unsigned int normalize(char out[256], const unsigned char *in, size_t len) {
    size_t i;
    char *colon, *end;
    unsigned long port;

    if (len == 0 || len > 240) return 0;
    for (i = 0; i < len; i++) {
        unsigned char c = in[i];
        if (c >= 0xc1 && c <= 0xda) c -= 0x80;
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c <= ' ' || c >= 0x7f) return 0;
        out[i] = (char)c;
    }
    out[len] = 0;
    colon = strchr(out, ':');
    if (colon == out) return 0;
    if (colon == NULL) {
        sprintf(out + len, ":%d", DEFAULT_PORT);
        return DEFAULT_PORT;
    }
    if (colon[1] < '0' || colon[1] > '9') return 0;
    port = strtoul(colon + 1, &end, 10);
    if (*end != 0 || port == 0 || port > 65535) return 0;
    sprintf(colon, ":%lu", port);
    return (unsigned int)port;
}

int net_allow(const char *dest) {
    char name[256], *colon;
    struct hostent *hp;
    unsigned int port;

    if (startup()) {
        message("Network not available\n");
        return 1;
    }
    if (allowed_count >= MAX_ALLOWED) {
        message("Too many network destinations\n");
        return 1;
    }
    port = normalize(name, (const unsigned char *)dest, strlen(dest));
    if (port == 0) {
        message("Not a valid network destination: %s\n", dest);
        return 1;
    }
    strcpy(allowed[allowed_count].name, name);
    colon = strchr(name, ':');
    *colon = 0;
    hp = WS(gethostbyname)(name);
    if (hp == NULL || hp->h_addrtype != AF_INET || hp->h_addr_list[0] == NULL) {
        message("Can't resolve address of %s\n", name);
        return 1;
    }
    allowed[allowed_count].addr.sin_family = AF_INET;
    allowed[allowed_count].addr.sin_port = WS(htons)((unsigned short)port);
    memcpy(&allowed[allowed_count].addr.sin_addr, hp->h_addr_list[0], sizeof allowed[0].addr.sin_addr);
    allowed_count++;
    return 0;
}

void net_log(void) {
    unsigned int i;
    for (i = 0; i < allowed_count; i++) {
        log_printf("Network: Connections allowed to %s", allowed[i].name);
    }
}

static void drop(unsigned char newstate) {
    if (sock != INVALID_SOCKET) {
        WS(closesocket)(sock);
        sock = INVALID_SOCKET;
    }
    state = newstate;
}

void net_close(void) {
    drop(NET_CLOSED);
    last_seq = 0;
}

static void failed(int error) {
    log_printf("Network: Connection to %s failed: %s(%d)", peer, errormsg(error), error);
    drop(NET_FAILED);
}

static void connected(void) {
    log_printf("Network: Connected to %s", peer);
    state = NET_CONNECTED;
}

static void open_connection(const unsigned char *dest, unsigned int len) {
    char name[256];
    unsigned int i;
    int one = 1, nonblock;

    net_close();
    if (normalize(name, dest, len) == 0) {
        log_print("Network: Not a valid destination requested");
        state = NET_DENIED;
        return;
    }
    for (i = 0; i < allowed_count; i++) {
        if (!strcmp(name, allowed[i].name)) break;
    }
    if (i == allowed_count) {
        log_printf("Network: Refused %s, allow it with --connect=%s", name, name);
        state = NET_DENIED;
        return;
    }
    peer = allowed[i].name;

    sock = WS(socket)(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        failed(get_error());
        return;
    }
#ifdef _WIN32
    {
        u_long on = 1;
        nonblock = WS(ioctlsocket)(sock, FIONBIO, &on);
    }
#else
    nonblock = fcntl(sock, F_SETFL, O_NONBLOCK);
#endif
    if (nonblock == SOCKET_ERROR) {
        failed(get_error());
        return;
    }
    WS(setsockopt)(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
    if (WS(connect)(sock, (struct sockaddr *)&allowed[i].addr, sizeof allowed[i].addr) == 0) {
        connected();
        return;
    }
    if (!in_progress(get_error())) {
        failed(get_error());
        return;
    }
    state = NET_CONNECTING;
    started = time(NULL);
}

static void check_connecting(void) {
    fd_set w, e;
    struct timeval tv = {0, 0};
    int error = 0;
#ifdef _WIN32
    int len = sizeof error;
#else
    socklen_t len = sizeof error;
    if (sock >= FD_SETSIZE) {
        failed(EMFILE);
        return;
    }
#endif
    FD_ZERO(&w); FD_SET(sock, &w);
    FD_ZERO(&e); FD_SET(sock, &e);
    if (WS(select)((int)sock + 1, NULL, &w, &e, &tv) > 0) {
        if (WS(getsockopt)(sock, SOL_SOCKET, SO_ERROR, (char *)&error, &len) == SOCKET_ERROR) error = get_error();
        if (error != 0) failed(error);
        else connected();
        return;
    }
    if (time(NULL) - started >= CONNECT_TIMEOUT) {
        log_printf("Network: Connection to %s timed out", peer);
        drop(NET_FAILED);
    }
}

static void lost(int error) {
    log_printf("Network: Connection to %s lost: %s(%d)", peer, errormsg(error), error);
    drop(NET_CLOSED);
}

int net_request(const Driver *driver, unsigned int flags) {
    unsigned char head[4] = {0, 0, 0, 0}; /* command, sequence, max, length */
    unsigned char data[255 + 2];
    int sent = 0, got = 0;

    driver->getbytes(head, sizeof head);
    if (driver->done() != DRIVER_SUCCESS) return 1;
    driver->getbytes(data, head[3] + 2u);
    if (driver->done() != DRIVER_SUCCESS) return 1;
    if (data[head[3] + 1] != 0x5a) {
        log_print("Network: Frame error");
        return 1;
    }
    crc_add_block(head, sizeof head);
    crc_add_block(data, head[3] + 1u);
    if (crc_get()) {
        log_print("Network: CRC error");
        return 1;
    }

    if (head[0] != CMD_EXCHANGE || head[1] == 0 || head[1] != last_seq) {
        if (state == NET_CONNECTING) check_connecting();

        switch (head[0]) {
        case CMD_HELLO:
            if (head[2] != 0) reply[3 + got++] = PROTOCOL_VERSION;
            break;
        case CMD_OPEN:
            open_connection(data, head[3]);
            break;
        case CMD_CLOSE:
            if (sock != INVALID_SOCKET) log_printf("Network: Closed %s", peer);
            net_close();
            break;
        case CMD_EXCHANGE:
            if (state == NET_CONNECTED && head[3] != 0) {
                sent = (int)WS(send)(sock, (const char *)data, head[3], MSG_NOSIGNAL);
                if (sent < 0) {
                    /* Not lost yet, there might be something left to read */
                    sent = 0;
                }
            }
            if (state == NET_CONNECTED && head[2] != 0) {
                got = (int)WS(recv)(sock, (char *)reply + 3, head[2], 0);
                if (got == 0) {
                    log_printf("Network: %s closed the connection", peer);
                    drop(NET_CLOSED);
                } else if (got < 0) {
                    int error = get_error();
                    got = 0;
                    if (!again(error)) lost(error);
                }
            }
            last_seq = head[1];
            break;
        default:
            log_printf("Network: Unknown request %02X", head[0]);
            break;
        }
        reply[0] = 0x80 | state;
        reply[1] = (unsigned char)sent;
        reply[2] = (unsigned char)got;
        reply_len = 3u + (unsigned int)got;
        crc_clear();
        crc_add_block(reply, reply_len);
        reply[reply_len++] = (unsigned char)crc_get();
        reply[reply_len++] = 0x5a;
        if ((flags & FLAG_DEBUG) && (sent || got)) log_printf("Network: Sent %d, received %d", sent, got);
    } else {
        log_print("Network: Reply repeated");
    }
    driver->sendbytes(reply, reply_len);
    return driver->flush() != DRIVER_SUCCESS;
}
#endif
