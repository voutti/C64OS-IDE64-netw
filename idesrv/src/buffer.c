/*

 buffer.c - A mostly working PCLink server for IDEDOS 0.9x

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
#include "buffer.h"
#include <string.h>
#include <stdlib.h>
#include "partition.h"
#include "arguments.h"
#include "path.h"
#include "directory.h"

#if defined _WIN32 || defined __CYGWIN__
#define SYSTEMNAME "WIN32"
#elif defined __DJGPP__
#define SYSTEMNAME "DOS32"
#elif defined __FreeBSD__
#define SYSTEMNAME "FRBSD"
#elif defined __OpenBSD__
#define SYSTEMNAME "OPBSD"
#elif defined __NetBSD__
#define SYSTEMNAME "NTBSD"
#elif defined __linux__
#define SYSTEMNAME "LINUX"
#elif defined __APPLE__
#define SYSTEMNAME "MACOS"
#elif defined __HAIKU__
#define SYSTEMNAME "HAIKU"
#else
#define SYSTEMNAME "PCLNK"
#endif

int buffer_reserve(Buffer *buffer, size_t size) {
    if (buffer->capacity < size) {
        unsigned char *data = (unsigned char *)realloc(buffer->data, size);
        if (data == NULL) return 1;
        buffer->data = data;
        buffer->capacity = size;
    }
    return 0;
}

void buffer_free(Buffer *buffer) {
    if (buffer->data == NULL) return;
    buffer->capacity = 0;
    free(buffer->data);
    buffer->data = NULL;
}

static int buffer_append(Buffer *buffer, const unsigned char *data, unsigned int size) {
    size_t new_size = buffer->size + size;
    if (new_size < size) return 1;
    if (buffer->capacity < new_size) {
        new_size += 4096;
        if (new_size < 4096) return 1;
        if (buffer_reserve(buffer, new_size)) return 1;
    }
    memcpy(buffer->data + buffer->size, data, size);
    buffer->size += size;
    return 0;
}

#if 0
static int name_compare(const void *a, const void *b) {
    const Petscii *aa = a;
    const Petscii *bb = b;
    int a1, b1;
    for (a1 = 4; a1 < 32; a1++) {
        if (aa[a1] == '"') break;
    }
    for (b1 = 4; b1 < 32; b1++) {
        if (bb[b1] == '"') break;
    }
    for (; a1 < 31 && b1 < 31; a1++, b1++) {
        if (aa[a1] == bb[b1]) continue;
        if (aa[a1] == '"') return -1;
        if (bb[b1] == '"') return 1;
        return (aa[a1] < bb[b1]) ? -1 : 1;
    }
    return 0;
}
#endif

int buffer_cookeddir(Buffer *buffer, Directory *directory, unsigned int partition, const Petscii *outname) {
    Directory_entry dirent;
    unsigned char dirline[32];
    Petscii name[17], type[4] = {'*', 0};
    unsigned int sum = 0;

    if (outname != NULL) convertfilename(outname, '=', name, type, NULL);
    if (name[0] == 0) {
        name[0] = '*';
        name[1] = 0;
    }

    memcpy(&dirline[0x00], "\1\4\1\1\1\0\22\42", 8);
    dirline[0x04] = (unsigned char)partition;
    memset(&dirline[0x08], 32, 16);
    memcpy(&dirline[0x18], "\42\40" SYSTEMNAME "\0", 8);
    if (buffer_append(buffer, dirline, 32)) return 1;

    while (directory_read(directory, &dirent))
    {
        if (!matchname(dirent.name, name)) continue;
        if (!matchname(dirent.filetype, type)) continue;
        if (dirent.hidden) continue;

        sum += directory_entry_cook(&dirent, dirline);
        if (sum > 65535) sum = 65535;
        if (buffer_append(buffer, dirline, 32)) return 1;
    }
    /* qsort(buffer->data + 32, buffer->size / 32 - 1, 32, name_compare);*/

    dirline[0x00] = dirline[0x01] = 1;
    dirline[0x02] = (unsigned char)sum;
    dirline[0x03] = (unsigned char)(sum >> 8);
    memcpy(&dirline[0x04], "BLOCKS USED.             \0\0\0", 28);
    return buffer_append(buffer, dirline, 32);
}

int buffer_rawdir(Buffer *buffer, Directory *directory) {
    unsigned char dirline[33];

    dirline[0] = 'I';
    memset(dirline + 1, 32, 16);
    memset(dirline + 17, 0, 8);
    dirline[25] = A_DIR;
    memcpy(dirline + 26, "DIR", 3);
    memset(dirline + 29, 0, 4);
    if (buffer_append(buffer, dirline, 33)) return 1;

    while (directory_rawread(directory, dirline))
    {
        if (buffer_append(buffer, dirline, 32)) return 1;
    }
    return 0;
}

int buffer_partition(Buffer *buffer, unsigned int partition) {
    Directory_entry dirent;
    unsigned char dirline[32];
    unsigned int i, n = 0;
    memcpy(&dirline[0x00], "\1\4\1\1\377\0\22\42", 8);
    memcpy(&dirline[0x08], "IDESERVD " VERSION2 "  ", 16);
    memcpy(&dirline[0x18], "\42\40" SYSTEMNAME "\0", 8);
    if (buffer_append(buffer, dirline, 32)) return 1;
    memcpy(dirent.filetype, "NET", sizeof dirent.filetype);
    dirent.name[sizeof dirent.name - 1] = 0;
    for (i = 1; i < 255; i++) {
        const Partition *p = partition_get(i);
        if (p == NULL) continue;
        dirent.attrib = (i == partition) ? (A_WRITEABLE | A_DELETEABLE) : (A_WRITEABLE | A_DELETEABLE | A_CLOSED);
        dirent.size = (unsigned char)i << 8;
        memcpy(dirent.name, p->name, sizeof dirent.name);
        directory_entry_cook(&dirent, dirline);
        if (buffer_append(buffer, dirline, 32)) return 1;
        n++;
    }
    dirline[0x00] = dirline[0x01] = 1;
    dirline[0x02] = (unsigned char)n;
    dirline[0x03] = 0;
    memcpy(&dirline[0x04], "PARTITIONS.              \0\0\0", 28);
    return buffer_append(buffer, dirline, 32);
}

size_t buffer_read(Buffer *buffer, size_t bytes) {
    return fread(buffer->data, 1, bytes, buffer->file);
}

size_t buffer_write(Buffer *buffer, size_t bytes) {
    return fwrite(buffer->data, 1, bytes, buffer->file);
}

int buffer_open(Buffer *buffer, int fd, const char *path, const char *mode) {
    buffer->fd = fd;
    buffer->file = fdopen(fd, mode);
    if (buffer->file != NULL) {
        size_t size = strlen(path) + 1;
        char *data = (char *)realloc(buffer->path, size);
        if (data != NULL) {
            buffer->path = data;
            memcpy(data, path, size);
            return 0;
        }
    }
    return 1;
}

void buffer_close(Buffer *buffer) {
    if (buffer->file == NULL) return;
    fclose(buffer->file);
    buffer->file = NULL;
    buffer->fd = -1;
    free(buffer->path);
    buffer->path = NULL;
}

Buffer *buffers_get(unsigned int n) {
    static Buffer buff[16];
    if (n >= 16) return NULL;
    return &buff[n];
}

void buffers_close_name(const char *path) {
    unsigned int i;
    for (i = 0; i < 15; i++) {
        Buffer *buffer = buffers_get(i);
        if (buffer->path == NULL || strcmp(path, buffer->path) != 0) continue;
        buffer_close(buffer);
        buffer_free(buffer);
    }
}

int buffers_init(void) {
    Buffer *buffer;
    unsigned int i;
    for (i = 0; i < 15; i++) buffers_get(i)->mode = CM_CLOSED;
    buffer = buffers_get(15);
    buffer->mode = CM_ERR;
    return buffer_reserve(buffer, 256);
}

void buffers_free(void) {
    unsigned int i;
    for (i = 0; i < 16; i++) {
        Buffer *buffer = buffers_get(i);
        buffer_close(buffer);
        buffer_free(buffer);
    }
}

