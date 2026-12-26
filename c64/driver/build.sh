#!/bin/sh
# Assemble the driver to build/nhd.i64u.pc and check that it can be relocated.
# Also makes build/nhd.i64u.car,prg to install it with C64 OS.
# Needs python3 and, for the CAR, a c64os-util checkout (C64OS_UTIL_DIR).
# Set TASS if 64tass is not in PATH.
set -e
cd "$(dirname "$0")"
mkdir -p build
T="${TASS:-64tass} -a -Wall -q nhd.i64u.pc.asm"
$T -o build/nhd.i64u.pc -L build/nhd.i64u.pc.lst
$T -D 'origin=$4000' -o build/moved.tmp
python3 -B - <<'E'
import sys
sys.path.insert(0, '.')
from reloc import relocate
a, b = (open('build/' + n, 'rb').read() for n in ('nhd.i64u.pc', 'moved.tmp'))
c = relocate(a, 0x40)
bad = [i for i in range(len(b) - 2) if b[i + 2] != c[i]]
for i in bad:
    print('Offset $%04x: $%02x would be damaged by relocation' % (i, a[i + 2]))
if bad:
    sys.exit('Use another origin')
print('nhd.i64u.pc: %d bytes, relocation OK' % (len(a) - 2))
E
rm build/moved.tmp

# INSTALL archive for the C64 OS Installer: folders below the root go to the
# system folder. ",prg" makes ideserv show the file as PRG.
UTIL="${C64OS_UTIL_DIR:-../../../../c64os-util}"
if [ -f "$UTIL/scripts/car.py" ]; then
	mkdir -p build/car/drivers
	cp build/nhd.i64u.pc "build/car/drivers/nhd.i64u.pc,prg"
	PYTHONPATH="$UTIL" python3 -B "$UTIL/scripts/car.py" create build/car --type install \
		--root-name "nhd.i64u.pc" --note "IDE64 USB network driver" --sort \
		--output "build/nhd.i64u.car,prg"
	chmod 644 "build/nhd.i64u.car,prg"
	PYTHONPATH="$UTIL" python3 -B "$UTIL/scripts/car.py" list "build/nhd.i64u.car,prg"
else
	echo "No CAR made: set C64OS_UTIL_DIR to a c64os-util checkout" >&2
fi
