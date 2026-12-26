
IDEservd, the IDEDOS 0.9x PCLink server
=======================================

This PCLink server supports:

* X1541, XE1541, XM1541 and XA1541 cables connected to IEC bus
* Parallel PC64 cable with or without FLAG line
* Null modem connection to a Duart/SwiftLink/SilverSurfer serial card
* Ethernet connection over crosslink to ETH64, RR-net or ETFE card
* USB connection to IDE64 V4.1 card (or FT245 USB FIFO)
* TCP connection to VICE USB server (IDE64 V4.1 emulation)

0.35 supports both IDEDOS 0.90 and 0.91 beta.

General options
---------------

* -b Fork into background. It'll release the terminal or hide the window.
* -c {host[:port]} Allow the C64 to open network connections to this address. May
  be given more than once. The port defaults to 6400. See below.
* -C Always create comma style file types but accept dot style as well.
* -I Don't tell the drive type to programs which ask for it (M-R and UI
  commands). See "C64 OS" below.
* -f Run in foreground and exit when device disappears.
* -F Always create dot style file types but accept comma style as well.
* -g {group} The group to be used. Needed for dropping permissions when running
  as root.
* -u {user} The user to be used. Needed for dropping permissions when running
  as root.
* -l {file} The log file. Normally its stdout or ideservd.log.
* -n {nice} Nice level for improving reaction time.
* -P Create comma style file types if not a PRG. Only comma style file
  types are accepted. If omitted it's assumed to be PRG.
* -r {dir} Sets the root directory.
* -s Use syslog for logging
* --default-partition {num} The default partition on startup.
* -U {umask} Override file creation mask
* -v Verbose logging
* -? Help
* -V Version

File naming
-----------

All filenames are converted to 16 character maximum with a 3 letter file type.

Longer names are "creatively" truncated by deleting letters here and there.
Long file types are just truncated.

If duplicates come up they're filtered out, so some files might be missing.
This can only happen if the directory used was manipulated from outside and no
care was taken.

Try to avoid too long names and file types, as they're only supported for
convenience reasons.

File types are recognized after the last dot or comma. Using the '-P' option
disables dotted file types. New files are always created using a comma for file
type separation.

Simple ASCII filenames are converted to PETSCII in the range " "-"Z", "a"-"z",
"[", "]". The underscore is converted to $a4 (similar looking PETSCII
character).

PETSCII filenames are converted in the reverse way. Those not in the above
mentioned ranges are converted to Unicode equivalents (if any), or into the
0xE1xx Unicode range.

If the filesystem can't store some Unicode characters using the locale encoding
then escape sequences are used as "\uxxxx". This should normally not happen on
an UTF-8 locale (default on windows), but could happen on an ISO one for
example.

Unicode equivalents, 0xe1xx range characters and escape sequences are converted
back to PETSCII in a consistent way, so that it's not possible to tell from the
C64 side what's going on. Anything unrecognized comes up as an underscore.

Null characters are not accepted in filenames. Some reserved characters in
filenames might be converted into the 0xF0xx range by cygwin on windows.

Network connections
-------------------

With the '-c' option programs on the C64 can open a TCP connection through the
PC, while file serving continues as usual. It works with every connection type
except Ethernet, and is meant for the C64 OS network driver.

Only the addresses given are reachable, everything else is refused. There's no
network access at all without this option. Names are looked up once on startup.

Example: ideservd -c 192.168.1.10:6400 -r /home/pclink

The protocol is described in NETWORK.md.

C64 OS
------

C64 OS keeps a command channel open to every drive it can identify. IDEDOS
(seen with 20190819) then answers "70 NO CHANNEL" to every file opened on the
hard disk, and C64 OS crashes while booting ("Drivers"). If this happens use the
'-I' option: C64 OS then sees PCLink as an unknown drive and leaves it alone.
Network connections and file access from BASIC work as before.

The clock can be read with the T-RA, T-RB and T-RD commands, like on CMD drives.

PCLink over USB
---------------

* -m {mode} select mode, must be: usb
* -d {serial} serial number of IDE64 USB DEVICE. (optional)

On Linux the libftdi library is used, the kernel usually has the drivers.
Permissions are required for opening the device.

To give access to the IDE64 device to a regular user create an udev rule:
/etc/udev/rules.d/99-ide64.rules

99-ide64.rules content (single line):
SUBSYSTEM=="usb", ATTRS{idVendor}=="0403", ATTRS{idProduct}=="6001",
ATTRS{product}=="IDE64 USB DEVICE", OWNER="theusernametogiveaccessto"

Alternatively ideservd may be used as an automatic service which runs
until the IDE64 is plugged in. The necessary udev rule and systemd unit
file are as follows:

99-ideservd.rules content (single line):
SUBSYSTEM=="usb", ATTRS{idVendor}=="0403", ATTRS{idProduct}=="6001",
ATTRS{product}=="IDE64 USB DEVICE", TAG+="systemd",
ENV{SYSTEMD_WANTS}="ideservd.service"

Systemd ideservd.service content:
[Unit]
Description=Ideservd IDE64 PCLink server
After=remote-fs.target
After=syslog.target
[Service]
ExecStart=/usr/local/sbin/ideservd -f -r /home/pclink -u ideservd

The above assumes that an ideservd user exists with home as /home/pclink.

For windows the drivers from FTDI are used. The default Microsoft drivers (if
any) will not work, it needs the D2XX drivers. You may need to update your
system if it still does not work. (http://www.ftdichip.com/Drivers/D2XX.htm)

PCLink over Ethernet
--------------------

* -m {mode} select mode, must be: eth 
* -i {ip/name} Address of network interface where the C64 is attached
* -N {network} Network number set in C64 setup, defaults to 0

The address of the network interface decides where the C64 is
connected to. If specified that's the only interface where connections
are accepted. In some cases it may be mandatory to use it.

The communication is done on UDP port 6400x with broadcast queries and
multicast replies to 239.0.64.x where x is the network number selected.
This must match the one set as network address on the C64 side in the
setup/device numbers page.

IPtables rules (for network 0):
iptables -A INPUT -i eth0 --protocol UDP --dport 64000 --source 0.0.0.0 \
 --destination 255.255.255.255 -j ACCEPT
iptables -A OUTPUT -o eth0 --protocol UDP --sport 64000 \
 --destination 239.0.64.0 -j ACCEPT

Hardwiring is preferred as there are no retransmissions for lossy links like
wireless. For direct connections a crosslink cable might be required.

PCLink over RS232-C
-------------------

Related options:

* -m {mode} select mode, one of: rs232 or rs232s
* -d {device} Serial device, e.g. COM1 or /dev/ttyS0

Normally the speed is 115.2 Kbit/s, but for SwiftLink it needs to be reduced to
38.4 Kbit/s by using the "rs232s" mode.

Make sure to have enough permissions to use the serial device. A normal
user on Linux usually needs to be in group "dialout" to get access.

PCLink over IEC bus or PC64 cable
---------------------------------

Related options:

* -m {mode} select cable type, one of: x1541, xe1541, xa1541, xm1541, pc64 or pc64s
* -p {num} printer port I/O address, defaults to 0x378 if not given
* -h Poll aggressively. Slightly better performance, but spins CPU
* -d {device} Use parport device, e.g. /dev/parport0

Direct access to parallel port of x86 style hardware is supported, in this case
remove all printer and parallel port drivers from kernel. (like lp, parport,
parport\_pc, ppdev)

It also supports ppdev, the userspace parallel port driver, by using
/dev/parport[x]. It's slower, but works on non-x86 hardware, and with
non-standard printer ports like USB adapters. This driver might not work
with the X1541 cable.

Usually a normal user needs to be in the "lp" group to be able to access
the parallel port using ppdev. Direct port access needs root of course.

On windows the inpout32.dll is used for compatibility reasons by default.
(http://www.highrez.co.uk/Downloads/InpOut32/default.htm)

If it's not available then direct access is tried. This is faster but needs
PortTalk driver installed. (http://retired.beyondlogic.org/porttalk/)

If your PC64 cable does not have the FLAG line then please connect it. If
that's not an option there's a reduced performance mode called "pc64s".

PCLink over TCP
---------------

* -m {mode} select mode, must be: vice
* -i {ip/name} Address of VICE (defaults to 127.0.0.1)
* -N {port} port number of VICE (defaults to 64245)

This is used with VICE in combination with it's IDE64 USB Server and can be
used to have PCLink with an emulated V4.1 cartridge.

Make sure that your firewall does not block the connection. Otherwise it should
work.

Compiling
---------

For Linux (and similar systems), just type "make". Make sure to have libftdi-dev,
and some gcc packages are installed.

For windows cygwin needs to be installed and it's make and gcc packages. Use
"make -f Makefile.cygwin" for compiling. It's also possible to cross compile
with Mingw with "make -f Makefile.mingw32".

Other systems might need modifications. For example ripping out X1541/PC64 or
USB support might be required. The rest is mostly portable.

                                                                   -soci-
