#!/usr/bin/env python3
"""Fire.dll (Deus Ex 1.112fm) without self-modifying code that Box64 cannot see.

    fire_smc.py SRC DST

Fire.dll draws the procedural textures (water, waves, ice, fire) with hand-written
x86 loops kept in its .data section. Before each loop runs, a setup routine writes
the texture's buffer addresses and bounds into the loop's own instructions, and two
of the loops also move their row bound inside the loop (add [cmp's immediate], eax).
On a PC the CPU sees those writes. Wine-NX's Box64 translates guest code once and
never write-protects it, so a change is only noticed when the program reports it
with FlushInstructionCache (wow64_box64_dynarec.c, top comment): the loops kept
running with the first texture's addresses and, once that texture was freed on a
level change, wrote past the end of a buffer (the crash loading Liberty Island).

The patched DLL:
  - reaches each of the 8 routines whose code gets rewritten through a small
    thunk that first calls FlushInstructionCache on the routines' range, so their
    translation is checked against the current bytes when they are entered
    (14 call sites; a new section holds the thunks and a KERNEL32 import);
  - keeps the two per-row bounds in variables instead of in the instructions:
    cmp ebp, imm32 becomes cmp ebp, [variable] (same length), and the setup,
    per-row and read-back accesses to the immediate go to that variable.
Everything else is byte for byte the original. The thunks are position independent;
the two new memory operands get relocation entries.
"""
import hashlib, struct, sys

STOCK_SHA256 = "64bdcd86329f205fbae1a1bbc55dfcc8d14de23be9b9c35331ff06ff03644d28"
BASE = 0x10500000                       # preferred image base (addresses below are RVAs)
CODE = (0x156a0, 0x17208)               # the asm routines in .data, first entry .. last ret + 1
# call rel32 sites (RVA of the E8) -> routine they call; routines whose code gets rewritten
CALLS = {0x15700: 0x157e4, 0x15726: 0x157e4, 0x15752: 0x157e4, 0x15923: 0x15990,
         0x15949: 0x15990, 0x15d50: 0x15e40, 0x15d76: 0x15e40, 0x15da2: 0x15e40,
         0x15f8f: 0x16000, 0x15fb5: 0x16000, 0x164a4: 0x164c3, 0x164bd: 0x1671c,
         0x16d23: 0x16f9c, 0x16d42: 0x16d48}
# per-row bounds: cmp ebp, imm32 at RVA -> the absolute references to its immediate
BOUNDS = {0x16969: (0x1649a, 0x16727),             # routine 0x1671c: setup mov, per-row add
          0x171e9: (0x16d06, 0x16d2f, 0x16fa7)}    # routine 0x16f9c: setup mov, read-back, per-row add

NEW_RVA, NEW_SIZE = 0x1c000, 0x1000     # the added section
VARS = NEW_RVA                          # one dword per bound
IMPORTS = NEW_RVA + 0x10                # the import descriptors, the stock three + KERNEL32
ILT, IAT, HINTNAME, DLLNAME = NEW_RVA + 0x80, NEW_RVA + 0x88, NEW_RVA + 0x90, NEW_RVA + 0xb0
FLUSH = NEW_RVA + 0x100                 # flush routine; thunks follow at 0x140, 16 bytes each
THUNKS = NEW_RVA + 0x140


def patch(src, dst):
    d = bytearray(open(src, "rb").read())
    if hashlib.sha256(d).hexdigest() != STOCK_SHA256:
        raise SystemExit(f"{src}: не тот Fire.dll (ожидался Deus Ex 1.112fm, sha256 {STOCK_SHA256[:16]}…)")
    pe = struct.unpack_from("<I", d, 0x3c)[0]
    nsec = struct.unpack_from("<H", d, pe + 6)[0]
    opt, optsz = pe + 24, struct.unpack_from("<H", d, pe + 20)[0]
    dirs, sechdr = opt + 96, opt + optsz
    assert struct.unpack_from("<I", d, opt + 28)[0] == BASE
    secs = [list(struct.unpack_from("<8sIIIIIIHHI", d, sechdr + i * 40)) for i in range(nsec)]
    def off(rva):
        for s in secs:
            if s[2] <= rva < s[2] + max(s[1], s[3]):
                return rva - s[2] + s[4]
        raise ValueError(hex(rva))
    def u32(rva):
        return struct.unpack_from("<I", d, off(rva))[0]
    def put(rva, data):
        d[off(rva):off(rva) + len(data)] = data

    # the added section: file end, one page
    assert len(d) == 0x1a000 and struct.unpack_from("<I", d, opt + 56)[0] == NEW_RVA
    assert sechdr + (nsec + 1) * 40 <= struct.unpack_from("<I", d, opt + 60)[0]
    d += bytes(NEW_SIZE)
    secs.append([b".nxsmc\0\0", NEW_SIZE, NEW_RVA, NEW_SIZE, 0x1a000, 0, 0, 0, 0, 0xe0000060])
    struct.pack_into("<8sIIIIIIHHI", d, sechdr + nsec * 40, *secs[-1])
    struct.pack_into("<H", d, pe + 6, nsec + 1)
    struct.pack_into("<I", d, opt + 56, NEW_RVA + NEW_SIZE)            # SizeOfImage

    # imports: the stock descriptors, then KERNEL32!FlushInstructionCache
    irva, isize = struct.unpack_from("<II", d, dirs + 8)
    stock = bytes(d[off(irva):off(irva) + isize])
    assert isize == 4 * 20 and stock[-20:] == bytes(20)
    put(IMPORTS, stock[:-20] + struct.pack("<IIIII", ILT, 0, 0, DLLNAME, IAT) + bytes(20))
    put(ILT, struct.pack("<II", HINTNAME, 0))
    put(IAT, struct.pack("<II", HINTNAME, 0))
    put(HINTNAME, b"\0\0FlushInstructionCache\0")
    put(DLLNAME, b"KERNEL32.dll\0")
    struct.pack_into("<II", d, dirs + 8, IMPORTS, 5 * 20)

    # flush routine: every register and flag kept
    here = FLUSH + 7                                                  # the address call/pop yields
    put(FLUSH, bytes([0x9c, 0x60, 0xe8, 0, 0, 0, 0, 0x5b])            # pushfd; pushad; call $+5; pop ebx
        + b"\x68" + struct.pack("<I", CODE[1] - CODE[0])              # push size
        + b"\x8d\x83" + struct.pack("<i", CODE[0] - here)             # lea eax, [ebx + routines]
        + b"\x50\x6a\xff"                                             # push eax; push -1 (this process)
        + b"\xff\x93" + struct.pack("<i", IAT - here)                 # call [ebx + FlushInstructionCache]
        + b"\x61\x9d\xc3")                                            # popad; popfd; ret
    # thunks: call flush; jmp routine
    for n, (site, target) in enumerate(sorted(CALLS.items())):
        thunk = THUNKS + 16 * n
        assert d[off(site)] == 0xe8 and site + 5 + struct.unpack_from("<i", d, off(site) + 1)[0] == target
        put(thunk, b"\xe8" + struct.pack("<i", FLUSH - (thunk + 5)) + b"\xe9" + struct.pack("<i", target - (thunk + 10)))
        put(site + 1, struct.pack("<i", thunk - (site + 5)))

    # per-row bounds into variables
    new_relocs = []
    for n, (cmp, refs) in enumerate(sorted(BOUNDS.items())):
        var = VARS + 4 * n
        assert bytes(d[off(cmp):off(cmp) + 6]) == b"\x81\xfd\0\0\0\0"       # cmp ebp, imm32
        for ref in refs:
            assert u32(ref) == BASE + cmp + 2
            put(ref, struct.pack("<I", BASE + var))
        put(cmp, b"\x3b\x2d" + struct.pack("<I", BASE + var))            # cmp ebp, [var]
        new_relocs.append(cmp + 2)

    # relocations: the stock ones plus the two new operands, blocks rebuilt
    rrva, rsize = struct.unpack_from("<II", d, dirs + 40)
    sites, p, end = set(), off(rrva), off(rrva) + rsize
    while p < end:
        page, bsize = struct.unpack_from("<II", d, p)
        for k in range((bsize - 8) // 2):
            e = struct.unpack_from("<H", d, p + 8 + 2 * k)[0]
            assert e >> 12 in (0, 3)
            if e >> 12 == 3:
                sites.add(page + (e & 0xfff))
        p += bsize
    assert not sites & set(new_relocs)
    sites |= set(new_relocs)
    blob = b""
    for page in sorted({s & ~0xfff for s in sites}):
        entries = [0x3000 | (s & 0xfff) for s in sorted(sites) if s & ~0xfff == page]
        if len(entries) % 2:
            entries.append(0)
        blob += struct.pack("<II", page, 8 + 2 * len(entries)) + struct.pack(f"<{len(entries)}H", *entries)
    reloc = next(s for s in secs if s[0].rstrip(b"\0") == b".reloc")
    assert reloc[2] == rrva and len(blob) <= reloc[3]
    d[reloc[4]:reloc[4] + reloc[3]] = blob + bytes(reloc[3] - len(blob))
    struct.pack_into("<II", d, dirs + 40, rrva, len(blob))
    reloc[1] = len(blob)
    idx = secs.index(reloc)
    struct.pack_into("<8sIIIIIIHHI", d, sechdr + idx * 40, *reloc)

    # PE checksum
    struct.pack_into("<I", d, opt + 64, 0)
    total = 0
    for (w,) in struct.iter_unpack("<H", d):
        total = (total + w) & 0xffffffff
        total = (total & 0xffff) + (total >> 16)
    total = (total & 0xffff) + (total >> 16)
    struct.pack_into("<I", d, opt + 64, (total & 0xffff) + len(d))
    with open(dst, "wb") as f:
        f.write(d)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__.split("\n\n")[1])
    patch(sys.argv[1], sys.argv[2])
