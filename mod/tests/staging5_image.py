"""Read a Windows EXE as data. Never load it, run it, or learn a digest from the input."""
import hashlib
from pathlib import Path
import re
import struct
import sys

# veilednet/DirtTownModLoader f60fa7c, src/kit.cpp, kit_spawner.cpp, kit_bring.cpp and luau_bridge.cpp.
BUILD = b"d92831bb5c11"
SIZE = 31_951_640
SHA256 = "e657244cd510d797dbb0f9dce853051fdbb509ecb1f228be1060a4d8a7b14dcc"  # Steam depot 5275592 manifest 248104323712822514
CALLS = {0xE514A4: 0xC54450, 0xE54317: 0xC54450, 0x92498D: 0x9075A0, 0x924A18: 0xC60EA0}
CODE = {
    "late HUD arguments": (0x924A18 - 11, "4889fa488d8c2490320000"),
    "mouse compare": (0x92006F, "3a842460040000"),
    "figure centre": (0x1A317F0, "56534881ece8000000c5f811742440c5"),
    "rotation": (0x1A31D90, "4881ecb8000000c5f811742410c5f811"),
    "ground": (0xC39920, "c5d857e4448b81f8100000c5fa109964"),
    "terrain cell": (0x8B6410, "4883ec2889d04189d131d24989c8f7b19c000000"),
    "terrain set": (0x8B6C00, "41574156555756534883ec580f11742440"),
    "terrain caller": (0x8CAD28, "e8d3befeff"),
    "control and online fields": (0xD697FC, "488bb1201a01004989ca4889d34d89c380b9c021010000"),
}

def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def relative(at, target):
    return struct.pack("<i", target - at - 4)


def contract(read):
    for site, target in CALLS.items():
        require(read(site, 5) == b"\xe8" + relative(site + 1, target), f"event at {site:#x}")
    for name, (rva, pattern) in CODE.items():
        data = bytes.fromhex(pattern)
        require(read(rva, len(data)) == data, name)
    size = 0x1718A90
    ctx = 0x176ACCE
    a = b"\x48\x8b\x05" + relative(size + 3, 0x2065CC8) + bytes.fromhex("488b09838858200000024889887c200000")
    b = b"\x48\x8b\x15" + relative(ctx + 3, 0x2065D40) + bytes.fromhex("4889cbb9602d0000ff15") + relative(ctx + 17, 0x1B56C98)
    require(read(size, len(a)) == a and read(ctx, len(b)) == b, "ImGui context or allocator")


def examine(data):
    digest = hashlib.sha256(data).hexdigest()
    print(f"{len(data)} bytes, SHA-256 {digest}")
    require(len(data) == SIZE, "wrong executable size")
    require(data[:2] == b"MZ", "DOS header")
    nt, = struct.unpack_from("<I", data, 60)
    require(data[nt:nt + 4] == b"PE\0\0", "PE header")
    arch, count, _, _, _, opt, flags = struct.unpack_from("<HHIIIHH", data, nt + 4)
    require(arch == 0x8664 and 0 < count <= 96 and opt >= 112 and flags & 2 and not flags & 0x2000, "expected x64 EXE")
    require(struct.unpack_from("<H", data, nt + 24)[0] == 0x20b, "PE32+")
    limit, headers = struct.unpack_from("<II", data, nt + 24 + 56)
    table = nt + 24 + opt
    require(table + count * 40 <= headers <= len(data), "section table")
    print(f"mapped size {limit:#x}")
    require(limit == 0x20B0000, "mapped size mismatch")
    sections, ids = [], []
    for i in range(count):
        at = table + 40 * i
        virtual, va, size, off = struct.unpack_from("<IIII", data, at + 8)
        attr, = struct.unpack_from("<I", data, at + 36)
        require(va >= headers and va + max(virtual, size) <= limit and
                (not size or headers <= off <= len(data) - size), "section bounds")
        for start, end, raw, length, *_ in sections:
            require(va >= end or va + max(virtual, size) <= start, "overlapping sections")
            require(not size or not length or off >= raw + length or off + size <= raw, "overlapping raw sections")
        n = min(virtual, size)
        sections.append((va, va + max(virtual, size), off, size, n, attr))
        if attr & 0x40 and not attr & 0xA0000000:
            for m in re.finditer(rb"(?<=\x00)([0-9a-f]{12})\x00(\d+\.\d+\.\d+)\x00", data[off:off+n]):
                ids.append((m[1], m[2], va + m.start()))
    print("read-only version markers", [(k.decode(), v.decode(), hex(r)) for k, v, r in ids])
    require(sorted(ids) == [(BUILD, b"0.2.0", r) for r in (0x1BF26C1, 0x1C3777B)], "missing or conflicting ID")

    def read(rva, n):
        for va, _, off, _, size, attr in sections:
            if va <= rva and rva + n <= va + size and attr & 0x20000000 and not attr & 0x80000000:
                return data[off+rva-va:off+rva-va+n]
        raise ValueError(f"no bounded code at {rva:#x}")

    contract(read)
    print("Published host and terrain checks matched. No S&D runtime or write proof.")
    require(SHA256 and digest == SHA256, "no verified digest match")
    return digest


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: staging5_image.py PATH_TO_READ_ONLY_EXE")
    try:
        examine(Path(sys.argv[1]).read_bytes())
    except (OSError, ValueError, struct.error) as e:
        sys.exit(f"REFUSE: {e}")
