#!/bin/sh
# Assemble usbtest.prg. Set TASS if 64tass is not in PATH.
set -e
cd "$(dirname "$0")"
mkdir -p build
"${TASS:-64tass}" -a -Wall -o build/usbtest.prg -L build/usbtest.lst usbtest.asm
