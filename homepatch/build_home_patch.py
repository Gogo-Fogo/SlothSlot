"""Assemble the SlothSlot HOME Menu patch and write it as a Luma code.ips.

Usage: python build_home_patch.py <decompressed HOME code.bin> <out code.ips>

The code.bin is only used to check that every hooked instruction is what we expect, so the
patch can never be built against a different HOME Menu. The IPS contains only our code.
Uses the native devkitPro (DEVKITARM_BIN, or the one in %LOCALAPPDATA%/devkitPro).
"""
from pathlib import Path
import hashlib, os, struct, subprocess as sp, sys, tempfile

BASE = 0x100000
# Free space after .text (text ends 0x305174, page ends 0x306000). Other HOME patches (the battery
# percentage one, for example) start at its beginning, so ours sits at its very end.
FREE, FREE_END = 0x305180, 0x306000
HOME = {  # USA HOME Menu v30720
    'home_card_valid': 0x200C24,
    'home_card_list': 0x21BA74,
    'home_card_location': 0x1D9D8C,
    'home_confirm_tile': 0x1D8C10,
    'home_select_tile': 0x1DA32C,
    'home_app_suspended': 0x21BAA8,
}
# address: (expected original word, symbol to branch-link to)
HOOKS = {
    0x1F2BC0: (0xE3A08000, 'sloth_event'),  # mov r8, #0 in the cartridge refresh, events in r4 and r0
    0x296A4C: (0xE59F0248, 'sloth_idle'),   # ldr r0, =0x3fd4 in the idle-only block
}
EXPECT = {  # literals, helper entry points, the frame-update prologue our early return relies on, fs session
    0x296C9C: 0x3FD4,      # literal loaded by the instruction hook B replaces
    0x1F2BB8: 0xE1911005,  # orrs r1, r1, r5: sets the flags hook A keeps
    0x1F2BCC: 0x0A000015,  # beq on those flags
    0x1F2CB0: 0x32F588,    # the "inserted" event, result in r4
    0x1F2CB4: 0x32F590,    # the "removed" event, result in r0
    0x1F2CB8: 0x32F578,    # the cartridge record
    0x1D9D8C: 0xE92D4070,  # home_card_location
    0x200C24: 0xE59F0004,  # home_card_valid
    0x21BA74: 0xE59F0004,  # home_card_list
    0x21BAA8: 0xE59F0020,  # home_app_suspended
    0x2965F0: 0xE92D4FF3,  # frame update: push {r0, r1, r4-r11, lr}; sub sp, #0x1c
    0x1D8C10: 0xE92D47F0,  # home_confirm_tile
    0x1DA32C: 0xE92D4FFF,  # home_select_tile
    0x10EA30: 0x32EFC8,    # literal: HOME's fs:USER session object (FS_SESSION in sloth_home.s)
}
BIN = Path(os.environ.get('DEVKITARM_BIN') or
           Path(os.environ.get('LOCALAPPDATA', '/')) / 'devkitPro/msys64/opt/devkitpro/devkitARM/bin')


def bl(src, dst):
    off = (dst - (src + 8)) >> 2
    assert -(1 << 23) <= off < (1 << 23)
    return 0xEB000000 | (off & 0xFFFFFF)


def main():
    code = Path(sys.argv[1]).read_bytes()
    word = lambda a: struct.unpack_from('<I', code, a - BASE)[0]
    for a, (orig, _) in HOOKS.items():
        assert word(a) == orig, f'unexpected instruction at {a:#x}: not USA HOME v30720?'
    for a, v in EXPECT.items():
        assert word(a) == v, f'unexpected word at {a:#x}: {word(a):#x}'
    assert not any(code[FREE - BASE:FREE_END - BASE]), 'the free space is not empty'

    source = Path(__file__).resolve().parent / 'sloth_home.s'
    with tempfile.TemporaryDirectory() as t:
        def tool(name, *args):
            return sp.run([str(BIN / f'arm-none-eabi-{name}'), *args], check=True, cwd=t, stdout=sp.PIPE, text=True).stdout

        def link(cave):
            tool('ld', f'-Ttext={cave:#x}', '-e', 'sloth_event', *(f'--defsym={k}={v:#x}' for k, v in HOME.items()),
                 '-o', 'p.elf', 'p.o')
            tool('objcopy', '-O', 'binary', '-j', '.text', 'p.elf', 'p.bin')
            return Path(t, 'p.bin').read_bytes()

        tool('as', '-march=armv6k', '-o', 'p.o', str(source))
        cave = (FREE_END - len(link(FREE))) & ~15
        blob = link(cave)
        syms = {l.split()[2]: int(l.split()[0], 16) for l in tool('nm', 'p.elf').splitlines() if len(l.split()) == 3}
        listing = tool('objdump', '-d', 'p.elf')
    assert FREE <= cave and cave + len(blob) <= FREE_END, 'patch too large'

    records = [(a - BASE, struct.pack('<I', bl(a, syms[sym]))) for a, (_, sym) in HOOKS.items()]
    records.append((cave - BASE, blob))
    ips = bytearray(b'PATCH')
    for off, data in records:
        assert off != 0x454F46 and off < 1 << 24
        ips += off.to_bytes(3, 'big') + len(data).to_bytes(2, 'big') + data
    ips += b'EOF'
    out = Path(sys.argv[2])
    out.write_bytes(ips)
    out.with_suffix('.lst').write_text(listing)
    print(f'{out}: {len(ips)} bytes, code {len(blob)} bytes at {cave:#x}, sha256 {hashlib.sha256(ips).hexdigest()}')
    for a, (_, sym) in HOOKS.items():
        print(f'  {a:#x} -> bl {sym} ({syms[sym]:#x})')


if __name__ == '__main__':
    main()
