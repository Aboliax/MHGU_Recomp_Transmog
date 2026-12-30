#!/usr/bin/env python3
"""ELF (ARM32 ET_DYN, vaddr 0 based, 3 PT_LOADs text/ro/data, linked with link.ld) -> NRO."""
import struct, sys
src, dst = sys.argv[1], sys.argv[2]
e = open(src, 'rb').read()
assert e[:4] == b'\x7fELF' and e[4] == 1
phoff, = struct.unpack_from('<I', e, 0x1C); phnum, = struct.unpack_from('<H', e, 0x2C)
loads = []
for i in range(phnum):
    t, off, va, pa, fs, ms, fl, al = struct.unpack_from('<8I', e, phoff + i * 32)
    if t == 1: loads.append((va, off, fs, ms))
assert len(loads) == 3, loads
A = lambda x: (x + 0xFFF) & ~0xFFF
segs = []
for va, off, fs, ms in loads: assert va % 0x1000 == 0
(tva, toff, tfs, _), (rva, roff, rfs, _), (dva, doff, dfs, dms) = loads
tsz, rsz, dsz = A(tfs), A(rfs), A(dfs)
assert tva == 0 and rva >= tsz and dva >= rva + rsz
img = bytearray(dva + dsz)
img[tva:tva + tfs] = e[toff:toff + tfs]
img[rva:rva + rfs] = e[roff:roff + rfs]
img[dva:dva + dfs] = e[doff:doff + dfs]
bss = A(max(0, dms - dsz)) if dms > dsz else 0
mod0, = struct.unpack_from('<I', img, 4)
assert img[mod0:mod0 + 4] == b'MOD0', hex(mod0)
struct.pack_into('<I', img, 0, 0)
img[0x10:0x14] = b'NRO0'
struct.pack_into('<III', img, 0x14, 0, len(img), 0)
struct.pack_into('<6I', img, 0x20, tva, tsz, rva, rsz, dva, dsz)
struct.pack_into('<I', img, 0x38, bss)
open(dst, 'wb').write(img)
print(f'{dst}: {len(img):#x} bytes text {tsz:#x} ro {rva:#x}+{rsz:#x} data {dva:#x}+{dsz:#x} bss {bss:#x} mod0 {mod0:#x}')
