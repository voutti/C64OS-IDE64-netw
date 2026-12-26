#!/bin/sh
# Build the driver and drvtest.prg. Set TASS if 64tass is not in PATH.
set -e
cd "$(dirname "$0")"
sh ../driver/build.sh
mkdir -p build
python3 -B -c "
import sys; sys.path.insert(0, '../driver')
from reloc import relocate
open('build/driver.bin', 'wb').write(relocate(open('../driver/build/nhd.i64u.pc', 'rb').read(), 0x40))"
"${TASS:-64tass}" -a -Wall -q -o build/drvtest.prg -L build/drvtest.lst drvtest.asm
