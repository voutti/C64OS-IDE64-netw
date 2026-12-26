# C64 OS networking over IDE64 USB

A network driver for [C64 OS](https://c64os.com) that uses the USB port of the
IDE64 cartridge. No WiFi modem or other network hardware is needed: the C64 goes
online through a PC running a modified version of the IDE64 PCLink server,
ideserv. The PC still serves files to the C64 over the same cable.

```
C64 OS app -> C64 OS driver -> IDE64 USB -> ideserv on the PC -> CNP server -> Internet
```

Tested on a real C64 with IDE64 V4.2, C64 OS 1.09 and ideserv on Linux: the
Wikipedia app works.

## What you need

- IDE64 cartridge **V4.1 or V4.2**, with its USB port connected to the PC
- C64 OS (tested with 1.09)
- A PC with Linux or Windows
- A CNP server to log in to, either
  - the OpCoders server `services.c64os.com`, port 6400, with a CNP account from
    [c64os.com](https://c64os.com), or
  - [your own](#your-own-cnp-server)

There are two parts to install: **ideserv** on the PC and the **driver** on the C64.
Run all commands below in the main folder of this project.

## 1. Build and run ideserv

The normal ideserv does not have network support, and neither does the
`idesrv/ideservd.exe` in this repository. Build the new one as shown here.

Replace these in the commands:

| Text | Meaning |
| --- | --- |
| `SERVER:6400` | Address and port of your CNP server, for example `services.c64os.com:6400`. The C64 can only connect to addresses given with `-c`. Repeat `-c` to allow more |
| `FOLDER` | The folder the C64 sees as the PCLink drive |

### Linux

Install the build tools (Debian and Ubuntu):

```
sudo apt install gcc make pkg-config libftdi1-dev
```

Build. The result is `idesrv/build/ideservd`:

```
sh idesrv/build.sh
```

Stop any ideserv that is already running, then start the new one:

```
sudo pkill ideservd
sudo idesrv/build/ideservd -I -u "$(id -un)" -g "$(id -gn)" -c SERVER:6400 -r FOLDER
```

`sudo` is needed to open the USB device; after that ideserv continues as your own
user. To run it without `sudo`, add the udev rule described in
[idesrv/src/README.md](idesrv/src/README.md).

### Windows

Install:

1. The [FTDI D2XX driver](https://ftdichip.com/drivers/d2xx-drivers/) for the USB
   port of the IDE64.
2. [MSYS2](https://www.msys2.org). Open its **UCRT64** shell and install the
   compiler:

   ```
   pacman -S make mingw-w64-ucrt-x86_64-gcc
   ```

Build in the same shell. The result is `idesrv/build-win/ideservd.exe`:

```
sh idesrv/build.sh windows
```

Close any ideserv that is already running, then start the new one from a Command
Prompt. It opens a window with its log:

```
idesrv\build-win\ideservd.exe -I -c SERVER:6400 -r FOLDER
```

The Windows program can also be built on Linux with the same command, after
`sudo apt install make gcc-mingw-w64-i686`.

> The Windows version has not been tried with a real IDE64 yet. It builds on Windows
> 11, and the network and file functions pass the automatic tests under Wine.

### Useful options

| Option | Meaning |
| --- | --- |
| `-c HOST[:PORT]` | Allow the C64 to connect to this address. The port is 6400 if left out |
| `-r FOLDER` | Folder to serve |
| `-I` | Hide PCLink from C64 OS. See below |
| `-v` | Show more in the log |

**About `-I`:** C64 OS may stop at "Drivers" while booting if ideserv is running.
`-I` prevents that. PCLink then works from BASIC as usual, but not as a drive inside
C64 OS. You can try without it: if C64 OS boots, you do not need it.

## 2. Build the C64 OS driver

You need:

- [64tass](https://tass64.sourceforge.net) and Python 3.10 or newer
- A copy of [c64os-util](https://github.com/gillham/c64os-util), which makes the
  installation file

```
git clone https://github.com/gillham/c64os-util
C64OS_UTIL_DIR="$PWD/c64os-util" sh c64/driver/build.sh
```

On Windows run this in the MSYS2 shell, with `64tass` and `python3` in the PATH.

The results are in `c64/driver/build`:

| File | Use |
| --- | --- |
| `nhd.i64u.car,prg` | Installation file for C64 OS |
| `nhd.i64u.pc` | The driver itself, for copying by hand to `//os/drivers/` |

Keep the `,prg` at the end of the name, it tells ideserv the C64 file type. If you
serve the driver itself with ideserv, rename it to `nhd.i64u.pc,prg` first.

## 3. Install the driver

1. Put `nhd.i64u.car,prg` in the folder ideserv serves.
2. On the C64, **before starting C64 OS**, copy `nhd.i64u.car` from the PCLink drive
   (normally 14) to the drive with C64 OS. `LOAD"$",14` and `LIST` show if the PC is
   found.
3. Start C64 OS and open `nhd.i64u.car` in the File Manager. It installs the driver
   to `//os/drivers/`.

## 4. Set up the network

Start the **Network** utility from the **App Launcher**. From the File Manager the
screen only flashes, because there is not enough free memory.

| Part | Setting | Value |
| --- | --- | --- |
| Drvr | Driver | `nhd.i64u.pc` |
| Drvr | Baud rates | Any, not used |
| WiFi | SSID and Pass | Anything, for example `usb`. Not used, but must not be empty |
| CNP | Host and Port | The same as after `-c` when starting ideserv |
| CNP | User and Pass | Your CNP login |

1. Press **TEST**. It passes when the driver gets an answer from ideserv.
2. Press **JOIN**.
3. Press **SAVE**. Apps use the saved settings.
4. Press **START**. ideserv shows `Network: Connected to ...`.

Now start Wikipedia. The status bar should say "Online".

## If it does not work

| Problem | What to do |
| --- | --- |
| C64 OS stops at "Drivers" | Start ideserv with `-I` |
| TEST fails | Check that the new ideserv is running, and not the old one, and that `LOAD"$",14` works in BASIC |
| Offline, ideserv shows `Network: Refused ...` | Host and Port in the Network utility must match the `-c` option |
| Offline, ideserv shows `Network: Connected ...` | Check the CNP User and Pass |
| Offline, ideserv shows nothing | Fill in all three parts and press SAVE |
| Wikipedia hangs while loading | The Documents place is on a drive that does not exist. Change it in the File Manager: Options, Places |
| READYChat does not start | It needs CNP server 2.0. The published server is 1.5, so use the OpCoders server. It also does not fit in memory with the File Manager |

## Your own CNP server

`server/cnp` sets up the
[OpCoders CNP server](https://github.com/OpCoders-Inc/network-proxy-cnp-server) on
Linux. You need Docker, and permission to use it without `sudo`.

```
sh server/cnp/setup.sh USERNAME
cat ~/.config/cnp-server/login
```

The first command installs and starts the server on port 6400, the second shows the
login for the Network utility. Start ideserv with `-c` and the address of that PC.

```
docker stop cnp-server cnp-db       # stop
docker start cnp-db cnp-server      # start
docker logs -f --tail 20 cnp-server # follow the log
```

The server starts by itself when the PC boots. Logins are not encrypted, so do not
open port 6400 to the Internet.

## More information

- [PROJECT_STATUS.md](PROJECT_STATUS.md): design, tests and known limits
- [idesrv/src/README.md](idesrv/src/README.md): all ideserv options
- [idesrv/src/NETWORK.md](idesrv/src/NETWORK.md): the protocol between C64 and PC

ideserv is written by Kajtar Zsolt (Soci) and licensed under the GPL, version 2 or
later. The changes to it here have the same license.
