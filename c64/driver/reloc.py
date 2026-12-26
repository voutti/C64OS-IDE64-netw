"""Relocate like loadreloc of C64 OS 1.09 (service.cpu.o, $cc67-$cce5)."""


def relocate(prg, page):
    code = bytearray(prg[2:])
    pages = (len(code) + 255) // 256
    code += bytes(pages * 256 - len(code))
    first = code[2]                     # target page of the first jmp
    for i, v in enumerate(code):
        if first <= v < first + pages:
            code[i] = (v - first + page) & 255
    return bytes(code)
