#!/bin/sh
# List the origin pages at which the driver can be relocated. Use when build.sh
# says that the present one can't be used anymore.
cd "$(dirname "$0")" || exit 1
python3 -B - "${TASS:-64tass}" <<'E'
import subprocess, sys
sys.path.insert(0, '.')
from reloc import relocate


def build(page):
    subprocess.run([sys.argv[1], '-a', '-q', 'nhd.i64u.pc.asm', '-D', 'origin=$%x' % (page << 8),
                    '-o', 'build/origin.tmp'], check=True, capture_output=True)
    return open('build/origin.tmp', 'rb').read()


low, high = build(0x10)[2:], build(0xf0)[2:]
good = [p for p in range(0x11, 0xf0) if relocate(build(p), 0x10)[:len(low)] == low
        and relocate(build(p), 0xf0)[:len(low)] == high]
print(len(low), 'bytes, usable origins:', ' '.join('$%x00' % p for p in good))
E
rm -f build/origin.tmp
