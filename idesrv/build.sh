#!/bin/sh
# Build ideserv with USB support, leaving src/ clean.
#   sh build.sh           Linux: build/ideservd
#   sh build.sh windows   Windows: build-win/ideservd.exe
# Linux needs gcc, make, pkg-config and libftdi-dev or libftdi1-dev.
# Windows needs make and gcc in an MSYS2 shell, or gcc-mingw-w64-i686 on Linux.
set -e
cd "$(dirname "$0")"
if [ "$1" = windows ]; then
	mkdir -p build-win
	cp src/*.c src/*.h src/resource.rc src/resource.xml src/pclink.ico src/Makefile.mingw32 build-win/
	cd build-win
	rm -f ./*.o ./*.res ideservd.exe
	if command -v i686-w64-mingw32-windres >/dev/null 2>&1; then
		make -f Makefile.mingw32
	else
		make -f Makefile.mingw32 CC=gcc WINDRES=windres
	fi
	echo "Built build-win/ideservd.exe"
	exit
fi
mkdir -p build
cp src/*.c src/*.h src/Makefile build/
cd build
rm -f ./*.o ideservd
make
ldd ./ideservd | grep -q ftdi || { echo "Built without USB support, is libftdi-dev installed?"; exit 1; }
./ideservd -V
