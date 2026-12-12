"""Assemble the SlothSlot HOME Menu patch and write it as a Luma code.ips.

Usage: python build_home_patch.py <decompressed HOME code.bin> <out code.ips>

The code.bin is only used to check that every hooked instruction is what we expect, so the
patch can never be built against a different HOME Menu. The IPS contains only our code.
"""
from pathlib import Path
import struct, subprocess as sp, sys, tempfile, hashlib

BASE = 0x100000
CAVE = 0x305180  # free space after .text (text ends 0x305174, page ends 0x306000)
CAVE_END = 0x306000
HOME = {  # USA HOME Menu v30720
    'home_card_valid': 0x200C24,
    'home_card_list': 0x21BA74,
    'home_card_location': 0x1D9D8C,
    'home_confirm_tile': 0x1D8C10,
    'home_select_tile': 0x1DA32C,
}
# address: (expected original word, symbol to branch-link to)
HOOKS = {
    0x2968E8: (0xE320F000, 'sloth_arm'),    # nop after "move cursor to card tile"
    0x2968F4: (0xE320F000, 'sloth_empty'),  # nop on the card-removed branch
    0x296A4C: (0xE59F0248, 'sloth_idle'),   # ldr r0, =0x3fd4 in the idle-only block
}
EXPECT = {  # literal, helper entry points, the frame-update prologue our early return relies on, fs session
    0x296C9C: 0x3FD4,      # literal loaded by the instruction hook C replaces
    0x1D9D8C: 0xE92D4070,  # home_card_location
    0x200C24: 0xE59F0004,  # home_card_valid
    0x21BA74: 0xE59F0004,  # home_card_list
    0x2965F0: 0xE92D4FF3,  # frame update: push {r0, r1, r4-r11, lr}; sub sp, #0x1c
    0x1D8C10: 0xE92D47F0,  # home_confirm_tile
    0x1DA32C: 0xE92D4FFF,  # home_select_tile
    0x10EA30: 0x32EFC8,    # literal: HOME's fs:USER session object (FS_SESSION in sloth_home.s)
}

code = Path(sys.argv[1]).read_bytes()
word = lambda a: struct.unpack_from('<I', code, a - BASE)[0]
for a, (orig, _) in HOOKS.items():
    assert word(a) == orig, f'unexpected instruction at {a:#x}: not USA HOME v30720?'
for a, v in EXPECT.items():
    assert word(a) == v, f'unexpected word at {a:#x}'
assert not any(code[CAVE - BASE:CAVE_END - BASE]), 'code cave is not empty'

here = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as t:
    t = Path(t)
    defs = [f'--defsym={k}={v:#x}' for k, v in HOME.items()]
    sp.run(['docker', 'run', '--rm', '--network', 'none', '-v', f'{here}:/src:ro', '-v', f'{t}:/out',
            'patapon-ctr-packaging:1', 'bash', '-c',
            'set -e; export PATH=$DEVKITARM/bin:$PATH; '
            'arm-none-eabi-as -march=armv6k -o /out/p.o /src/sloth_home.s; '
            f'arm-none-eabi-ld -Ttext={CAVE:#x} {" ".join(defs)} -o /out/p.elf /out/p.o; '
            'arm-none-eabi-objcopy -O binary -j .text /out/p.elf /out/p.bin; '
            'arm-none-eabi-nm /out/p.elf > /out/p.sym; '
            'arm-none-eabi-objdump -d /out/p.elf > /out/p.lst'], check=True)
    blob = (t / 'p.bin').read_bytes()
    syms = {l.split()[2]: int(l.split()[0], 16) for l in (t / 'p.sym').read_text().splitlines() if len(l.split()) == 3}
    listing = (t / 'p.lst').read_text()
assert CAVE + len(blob) <= CAVE_END, 'patch too large'

def bl(src, dst):
    off = (dst - (src + 8)) >> 2
    assert -(1 << 23) <= off < (1 << 23)
    return 0xEB000000 | (off & 0xFFFFFF)

records = [(CAVE - BASE, blob)]
for a, (_, sym) in HOOKS.items():
    records.append((a - BASE, struct.pack('<I', bl(a, syms[sym]))))
ips = bytearray(b'PATCH')
for off, data in records:
    assert off != 0x454F46 and off < 1 << 24
    ips += off.to_bytes(3, 'big') + len(data).to_bytes(2, 'big') + data
ips += b'EOF'
out = Path(sys.argv[2])
out.write_bytes(ips)
out.with_suffix('.lst').write_text(listing)
print(f'{out}: {len(ips)} bytes, cave {len(blob)} bytes, sha256 {hashlib.sha256(ips).hexdigest()}')
for a, (_, sym) in HOOKS.items():
    print(f'  {a:#x} -> bl {sym} ({syms[sym]:#x})')
