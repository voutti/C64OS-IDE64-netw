/*

 rs232.c - A mostly working PCLink server for IDEDOS 0.9x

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
#include "rs232.h"
#include <stdio.h>

#if defined _WIN32 || defined __CYGWIN__
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "message.h"
#define COMMAPI
static HANDLE commhandle = INVALID_HANDLE_VALUE;
static OVERLAPPED overlapped;
static COMMTIMEOUTS commtimeouts;
#else
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
static int fd = -1;
static struct termios options;
#ifndef FNDELAY
#define FNDELAY 0
#endif
#endif

#include "log.h"
#include "driver.h"
#include "timeout.h"

#if defined _WIN32 || defined __CYGWIN__ || defined __DJGPP__
#define DEFAULT_COMPORT "COM1"
#else
#define DEFAULT_COMPORT "/dev/ttyS0"
#endif

static const char *i_dev;
static int i_baudlow;
static int inited;
static Driver_errno driver_errno = DRIVER_EIO;

static int initialize(void) {
#ifdef COMMAPI
    DCB dcb;

    driver_errno = DRIVER_EIO;
    inited = 0;
// Open the serial port
    if (commhandle == INVALID_HANDLE_VALUE) {
        commhandle = CreateFile(i_dev, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    }
    if (commhandle == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        log_printf("Unable to open serial port: %s(%u)", errormsg(error), (unsigned int)error);
        return 1;
    }
// Initialize the DCBlength member
    dcb.DCBlength = sizeof dcb;
// Get the default port setting information
    if (!GetCommState(commhandle, &dcb)) {
        DWORD error = GetLastError();
        log_printf("Unable to get configuration of serial port: %s(%u)", errormsg(error), (unsigned int)error);
    }
//Change the DCB structure settings
    dcb.BaudRate = i_baudlow ? 38400 : 115200;// Current baud
    dcb.fBinary = TRUE;               	// Binary mode, (windows supports only binary)
    dcb.fParity = TRUE;               	// Enable parity checking 
    dcb.fOutxCtsFlow = TRUE;         	// CTS output flow control 
    dcb.fOutxDsrFlow = FALSE;         	// No DSR output flow control 
    dcb.fDtrControl = DTR_CONTROL_ENABLE; 	// Enable DTR signal while device open
    dcb.fDsrSensitivity = FALSE;      	// DSR sensitivity 
    dcb.fTXContinueOnXoff = TRUE;     	// XOFF continues Tx 
    dcb.fOutX = FALSE;                	// No XON/XOFF out flow control 
    dcb.fInX = FALSE;                 	// No XON/XOFF in flow control 
    dcb.fErrorChar = FALSE;           	// Disable error replacement 
    dcb.fNull = FALSE;                	// Disable null stripping 
    dcb.fRtsControl = RTS_CONTROL_HANDSHAKE;// RTS flow control 
    dcb.fAbortOnError = FALSE;        	// Do not abort reads/writes on error
    dcb.ByteSize = 8;                 	// Number of bits/byte, 4-8 
    dcb.Parity = NOPARITY;            	// 0-4=no,odd,even,mark,space 
    dcb.StopBits = ONESTOPBIT;        	// 0,1,2 = 1, 1.5, 2 
// Configure the port according to the specifications of the DCB structure
    if (!SetCommState(commhandle, &dcb)) {
        DWORD error = GetLastError();
        log_printf("Unable to configure serial port: %s(%u)", errormsg(error), (unsigned int)error);
        return 1;
    }
// Retrieve the timeout parameters for all read and write operations on the port
    if (!GetCommTimeouts(commhandle, &commtimeouts)) {
        DWORD error = GetLastError();
        log_printf("Unable to get the timeout parameters: %s(%u)", errormsg(error), (unsigned int)error);
        return 1;
    }

// Change the COMMTIMEOUTS structure settings
    commtimeouts.ReadIntervalTimeout = MAXDWORD;
    commtimeouts.ReadTotalTimeoutMultiplier = 0;
    commtimeouts.ReadTotalTimeoutConstant = 1000;       // MAXDWORD, 0, after x miliseconds read returns even if no bytes received
    commtimeouts.WriteTotalTimeoutMultiplier = 0;
    commtimeouts.WriteTotalTimeoutConstant = 1000;

// Set the timeout parameters for all read and write operations on the port
    if (!SetCommTimeouts(commhandle, &commtimeouts)) {
        DWORD error = GetLastError();
        log_printf("Unable to set the timeout parameters: %s(%u)", errormsg(error), (unsigned int)error);
        return 1;
    }
    if (overlapped.hEvent == NULL) {
        memset(&overlapped, 0, sizeof overlapped);
        overlapped.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
        if (overlapped.hEvent == NULL) {
            DWORD error = GetLastError();
            log_printf("CreateEvent failed: %s(%u)", errormsg(error), (unsigned int)error);
            return 1;
        }
    }
#else
    int flags;

    driver_errno = DRIVER_EIO;
    inited = 0;
    /// Changes by Silver Dream !
    if (fd == -1) {
        fd = open(i_dev, O_RDWR | O_NOCTTY | O_NONBLOCK);
    }
    if (fd == -1) {
        log_printf("Cannot open %s: %s(%d)", i_dev, strerror(errno), errno);
        return 1;
    }
#ifdef TIOCEXCL
    if (ioctl(fd, TIOCEXCL) == -1) {
        log_printf("Error setting TIOCEXCL on %s: %s(%d)", i_dev, strerror(errno), errno);
        return 1;
    }
#endif
    if (fcntl(fd, F_SETFL, 0) == -1) {
        log_printf("Error clearing O_NONBLOCK on %s: %s(%d)", i_dev, strerror(errno), errno);
        return 1;
    }

    if (tcgetattr(fd, &options) == -1) {
        log_printf("Cannot read params %s: %s(%d)", i_dev, strerror(errno), errno);
        return 1;
    }
    // End of changes by Silver Dream !

    /* baud rate */
#ifdef B115200
    if (!i_baudlow) {
        cfsetispeed(&options, B115200);
        cfsetospeed(&options, B115200);
    } else
#endif
    {
        cfsetispeed(&options, B38400);
        cfsetospeed(&options, B38400);
    }

    /* input options */

    options.c_iflag = 0;

    /* cout options */

    options.c_oflag = 0;

    /* control options */
    /* 8N1 */

    options.c_cflag &= ~PARENB;
    options.c_cflag &= ~CSTOPB;
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8;

    /* CTS/RTS flow control */

//    if (flowctrl)
//    {
//	printf("Enabling RTS/CTS flow control\n");
#ifdef CRTSCTS
    options.c_cflag |= CRTSCTS;
#endif
//    } else options.c_cflag &= ~CRTSCTS;

    /* line options */
    /* raw input */

//  options.c_lflag |= IEXTEN; /* leave enabled to get flow control */
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ECHOK | ISIG);

    /* control character */

//  options.c_cc[VMIN] = 1; /* minimum number of character to read */
    options.c_cc[VMIN] = 0; /* minimum number of character to read */
    options.c_cc[VTIME] = 10; /* time to wait for data */

    if (tcsetattr(fd, TCSANOW, &options) == -1) {
        log_printf("Cannot set params on %s: %s(%d)", i_dev, strerror(errno), errno);
        return 1;
    }

    /* turn turn O_NONBLOCK again for sure */
    /* O_NONBLOCK = O_NDELAY -> DOESNT CARE WHAT STATE DCD */


    flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        log_printf("Error executing fcntl on %s: %s(%d)", i_dev, strerror(errno), errno);
        return 1;
    }
    if (fcntl(fd, F_SETFL, flags & ~(O_NONBLOCK | FNDELAY)) == -1) {
        log_printf("Error executing fcntl on %s: %s(%d)", i_dev, strerror(errno), errno);
        return 1;
    }

//fcntl(fd, F_SETFL, (flags | O_NONBLOCK) & ~FNDELAY);
/* set the read function to return immediately */

//  fcntl(fd, F_SETFL, FNDELAY);
#endif
    inited = 1;
    return 0;
}

static int getb(int use_timeout) {
    unsigned char data;
#ifdef COMMAPI
    BOOL ok;
    DWORD bytesread;
#else
    int err;
#endif
    (void)use_timeout;

    if (driver_errno != DRIVER_SUCCESS) return EOF;
#ifdef COMMAPI
    ResetEvent(overlapped.hEvent);
    ok = ReadFile(commhandle, &data, 1, &bytesread, &overlapped);
    if (!ok) {
        if (GetLastError() != ERROR_IO_PENDING) {
            driver_errno = DRIVER_EIO;
            return EOF;
        }
        if (WaitForMultipleObjectsEx(1, &overlapped.hEvent, TRUE, INFINITE, TRUE) == WAIT_FAILED) {
            driver_errno = DRIVER_EIO;
            return EOF;
        }
        ok = GetOverlappedResult(commhandle, &overlapped, &bytesread, FALSE);
    }
    if (ok) {
        if (bytesread == 1) {
            return (unsigned char)data;
        }
        timeout_expired = 1;
    }
#else
    err = read(fd, &data, 1);
    if (err == 1) {
        return (unsigned char)data;
    }
#endif
    driver_errno = DRIVER_EIO;
    return EOF;
}

static void sendb(unsigned char a) {
#ifdef COMMAPI
    DWORD byteswritten;
    BOOL ok;
#else
    int err;
#endif
    if (driver_errno != DRIVER_SUCCESS) return;
#ifdef COMMAPI
    ok = WriteFile(commhandle, &a, 1, &byteswritten, NULL);
    if (!ok || byteswritten != 1) {
        driver_errno = DRIVER_EIO;
        return;
    }
#else
    do {
        err = write(fd, &a, 1);
        if (err < 0) {
            driver_errno = DRIVER_EIO;
            return;
        }
    } while (err != 1);
#endif
}

static void getbytes(unsigned char data[], unsigned int bytes) {
    if (driver_errno != DRIVER_SUCCESS) return;
    do {
#ifdef COMMAPI
        DWORD bytesread;
        BOOL ok;
        ResetEvent(overlapped.hEvent);
        ok = ReadFile(commhandle, data, bytes, &bytesread, &overlapped);
        if (!ok) {
            if (GetLastError() != ERROR_IO_PENDING) {
                driver_errno = DRIVER_EIO;
                return;
            }
            if (WaitForMultipleObjectsEx(1, &overlapped.hEvent, TRUE, INFINITE, TRUE) == WAIT_FAILED) {
                driver_errno = DRIVER_EIO;
                return;
            }
            ok = GetOverlappedResult(commhandle, &overlapped, &bytesread, FALSE);
        }
        if (!ok) {
            driver_errno = DRIVER_EIO;
            return;
        }
        if (bytesread == 0) {
            timeout_expired = 1;
            driver_errno = DRIVER_EIO;
            return;
        }
        bytes -= bytesread; data += bytesread;
#else
        unsigned int l;
        int err = read(fd, data, bytes);
        if (err <= 0) {
            driver_errno = DRIVER_EIO;
            return;
        }
        l = (unsigned int)err;
        bytes -= l; data += l;
#endif
    } while (bytes > 0);
}

static void sendbytes(const unsigned char data[], unsigned int bytes) {
    if (driver_errno != DRIVER_SUCCESS) return;
    do {
#ifdef COMMAPI
        DWORD byteswritten;
        BOOL ok = WriteFile(commhandle, data, bytes, &byteswritten, NULL);
        if (!ok || !byteswritten) {
            driver_errno = DRIVER_EIO;
            return;
        }
        bytes -= byteswritten; data += byteswritten;
#else
        unsigned int l;
        int err = write(fd, data, bytes);
        if (err < 0) {
            driver_errno = DRIVER_EIO;
            return;
        }
        l = (unsigned int)err;
        bytes -= l; data += l;
#endif
    } while (bytes > 0);
}

static void eshutdown(void) {
#ifdef COMMAPI
    if (commhandle != INVALID_HANDLE_VALUE) {
        if (inited) {
            CancelIo(commhandle);
        }
        CloseHandle(commhandle);
        commhandle = INVALID_HANDLE_VALUE;
    }
    if (overlapped.hEvent != NULL) {
        CloseHandle(overlapped.hEvent);
        overlapped.hEvent = NULL;
    }
#else
    if (fd != -1) {
        if (inited) {
            tcflush(fd, TCIOFLUSH);
        }
        close(fd);
        fd = -1;
    }
#endif
    inited = 0;
    return;
}

static Driver_errno flush(void) {
    int i;
    if (driver_errno == DRIVER_SUCCESS) {
#ifdef COMMAPI
        i = !FlushFileBuffers(commhandle);
#else
        i = tcdrain(fd);
#endif
        if (i != 0) return DRIVER_EIO;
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
    if (driver_errno == DRIVER_SUCCESS) {
#ifdef COMMAPI
        CancelIo(commhandle);
#else
        tcflush(fd, TCIOFLUSH);
#endif
    }
    return timeout_expired;
}

static int waitb(unsigned char ec) {
    int b;
    (void)ec;
    if (!inited) return DRIVER_ENODEV;
#ifdef COMMAPI
    commtimeouts.ReadIntervalTimeout = 0;
    if (!SetCommTimeouts(commhandle, &commtimeouts)) {
        driver_errno = DRIVER_ENODEV;
    } else {
        driver_errno = DRIVER_SUCCESS;
        b = getb(1);
        commtimeouts.ReadIntervalTimeout = MAXDWORD;
        if (!SetCommTimeouts(commhandle, &commtimeouts)) {
            driver_errno = DRIVER_ENODEV;
        } else {
            if (signal_received) return DRIVER_EINTR;
            timeout_expired = 0;
            if (b != EOF) return b;
        }
    }
#else
    options.c_cc[VMIN] = 1;
    if (tcsetattr(fd, TCSANOW, &options) == -1) {
        driver_errno = DRIVER_ENODEV;
    } else {
        driver_errno = DRIVER_SUCCESS;
        b = getb(1);
        options.c_cc[VMIN] = 0;
        if (tcsetattr(fd, TCSANOW, &options) == -1) {
            driver_errno = DRIVER_ENODEV;
        } else {
            timeout_expired = 0;
            if (b != EOF) return b;
        }
    }
#endif
    return driver_errno;
}

static void destroy(void) { }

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

static const Driver *rs232_driver_generic(const char *name, enum e_modes mode, const char *dev, int baudlow) {
    driver.name = name;
    driver.mode = mode;
    i_dev = dev != NULL ? dev : DEFAULT_COMPORT;
    i_baudlow = baudlow;
    log_printf("Using %s driver on device %s", name, i_dev);
    return &driver;
}

const Driver *rs232_driver(const char *dev) {
    return rs232_driver_generic("RS232", M_RS232, dev, 0);
}

const Driver *rs232s_driver(const char *dev) {
    return rs232_driver_generic("RS232S", M_RS232S, dev, 1);
}
