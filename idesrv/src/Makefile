OBJS = ideservd.o crc8.o usb.o vice.o rs232.o x1541.o pc64.o parport.o \
 eth.o path.o partition.o my_getopt.o avl.o shorten.o compat.o normal.o \
 message.o wchar.o log.o arguments.o timeout.o buffer.o driver.o \
 directory.o petscii.o utf8.o ftd2xxl.o ws2.o iphlpapil.o net.o
LDLIBS =
LANG = C
CFLAGS = -O2
LDFLAGS =
TARGET = ideservd
RM ?= rm -f
PREFIX = $(DESTDIR)/usr/local
BINDIR = $(PREFIX)/bin

LIBFTDILIBS = (pkg-config --libs libftdi1 || pkg-config --libs libftdi || libftdi1-config --libs || libftdi-config --libs) 2>/dev/null
LIBFTDICFLAGS = (pkg-config --cflags libftdi1 || pkg-config --cflags libftdi || libftdi1-config --cflags || libftdi-config --cflags) 2>/dev/null && echo -D HAVE_USB
LIBFTDIVERSION = (pkg-config --modversion libftdi1 || pkg-config --modversion libftdi || libftdi1-config --version || libftdi-config --version) 2>/dev/null
LIBUSBLIBS = (pkg-config --libs libusb-1.0) 2>/dev/null
LIBUSBCFLAGS = (pkg-config --cflags libusb-1.0) 2>/dev/null && echo -D HAVE_LIBUSB

.SILENT:

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) $(LDLIBS) $(shell $(LIBFTDILIBS))$(LIBFTDILIBS:sh) $(shell $(LIBUSBLIBS))$(LIBUSBLIBS:sh) -o $@

usb.o:
	$(CC) $(CFLAGS) $(shell $(LIBFTDICFLAGS))$(LIBFTDICFLAGS:sh) $(shell $(LIBUSBCFLAGS))$(LIBUSBCFLAGS:sh) -DLIBFTDI_VERSION$(subst .,_,$(shell $(LIBFTDIVERSION)))$(LIBFTDIVERSION:sh:S/./_/g) -c -o $@ usb.c

arguments.o: arguments.c arguments.h nameconversion.h getopt.h \
 my_getopt.h message.h net.h
avl.o: avl.c avl.h
buffer.o: buffer.c buffer.h petscii.h partition.h arguments.h \
 nameconversion.h path.h directory.h
compat.o: compat.c compat.h driver.h path.h nameconversion.h petscii.h \
 crc8.h partition.h log.h arguments.h buffer.h ideservd.h directory.h \
 utf8.h
crc8.o: crc8.c crc8.h
directory.o: directory.c directory.h nameconversion.h petscii.h wchar.h \
 avl.h shorten.h utf8.h path.h log.h
driver.o: driver.c driver.h usb.h eth.h vice.h rs232.h x1541.h pc64.h \
 arguments.h nameconversion.h
eth.o: eth.c eth.h log.h driver.h
ftd2xxl.o: ftd2xxl.c ftd2xxl.h
ideservd.o: ideservd.c ideservd.h petscii.h path.h nameconversion.h \
 partition.h driver.h arguments.h crc8.h compat.h normal.h log.h \
 message.h buffer.h directory.h utf8.h timeout.h net.h
iphlpapil.o: iphlpapil.c iphlpapil.h
log.o: log.c log.h utf8.h
net.o: net.c net.h driver.h crc8.h log.h message.h ideservd.h
message.o: message.c message.h
my_getopt.o: my_getopt.c my_getopt.h message.h
normal.o: normal.c normal.h driver.h path.h nameconversion.h petscii.h \
 crc8.h partition.h log.h arguments.h buffer.h ideservd.h directory.h \
 utf8.h
parport.o: parport.c parport.h log.h
partition.o: partition.c partition.h petscii.h
path.o: path.c path.h nameconversion.h petscii.h partition.h log.h \
 ideservd.h directory.h wchar.h utf8.h
pc64.o: pc64.c pc64.h log.h driver.h parport.h timeout.h
petscii.o: petscii.c petscii.h
rs232.o: rs232.c rs232.h log.h driver.h timeout.h
shorten.o: shorten.c shorten.h petscii.h
timeout.o: timeout.c timeout.h
usb.o: usb.c usb.h log.h driver.h timeout.h
utf8.o: utf8.c utf8.h
vice.o: vice.c vice.h eth.h log.h driver.h timeout.h
wchar.o: wchar.c wchar.h
ws2.o: ws2.c ws2.h
x1541.o: x1541.c x1541.h log.h driver.h parport.h timeout.h

.PHONY: all clean distclean install install-strip uninstall

clean:
	-$(RM) $(OBJS)

distclean: clean
	-$(RM) $(TARGET)

install: $(TARGET)
	install -D $(TARGET) $(BINDIR)/$(TARGET)

install-strip: $(TARGET)
	install -D -s $(TARGET) $(BINDIR)/$(TARGET)

uninstall:
	-$(RM) $(BINDIR)/$(TARGET)
