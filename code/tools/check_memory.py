#!/usr/bin/env python3
"""Fail the build if the SDCC link or Intel HEX image overlaps reserved RAM."""
import re
import sys
from pathlib import Path

LIMITS = {
    "_CODE": (0x1000, 0x4000),
    "_DATA": (0x0400, 0x0800),
    "_ASSET_LOAD": (0x4000, 0x8000),
}

def check(map_path, ihx_path):
    text = map_path.read_text()
    areas = {}
    for m in re.finditer(r"^\s*(_[A-Za-z0-9_]+)\s+([0-9A-Fa-f]{8})\s+([0-9A-Fa-f]{8})\s+=", text, re.M):
        name, addr, size = m.groups()
        areas[name] = (int(addr, 16), int(size, 16))
    for name, (lo, hi) in LIMITS.items():
        if name not in areas:
            raise ValueError(f"missing linker area {name} in {map_path}")
        addr, size = areas[name]
        if addr != lo or addr + size > hi or size == 0:
            raise ValueError(f"{name}: {addr:04X}+{size:04X} outside {lo:04X}-{hi-1:04X}")
        print(f"{name}: {addr:04X}-{addr+size-1:04X}, {size} B, {hi-addr-size} B spare")
    for name, (addr, size) in areas.items():
        if size and name not in LIMITS:
            raise ValueError(f"unplanned nonempty linker area {name}: {addr:04X}+{size:04X}")

    # The uninitialised _DATA area must not produce load records, since
    # hex2bin would then prepend a gap below the executable entry point.
    ranges = [areas["_CODE"], areas["_ASSET_LOAD"]]
    low = None
    payload_bytes = 0
    for line in ihx_path.read_text().splitlines():
        if not line.strip():
            continue
        if not line.startswith(":"):
            raise ValueError("invalid Intel HEX line")
        record = bytes.fromhex(line[1:])
        count, addr, kind = record[0], int.from_bytes(record[1:3], "big"), record[3]
        if len(record) != count + 5 or sum(record) & 255:
            raise ValueError("invalid Intel HEX record/checksum")
        if kind == 1:
            break
        if kind in (2, 4):
            if any(record[4:-1]):
                raise ValueError("nonzero extended Intel HEX address")
            continue
        if kind != 0:
            continue
        if not count:
            continue
        if not any(start <= addr and addr+count <= start+size for start,size in ranges):
            raise ValueError(f"unexpected load record {addr:04X}+{count:02X}")
        low = addr if low is None else min(low,addr)
        if addr >= 0x4000:
            payload_bytes += count
    if low != 0x1000:
        raise ValueError(f"incorrect executable load address: {low!r}")
    if payload_bytes != areas["_ASSET_LOAD"][1]:
        raise ValueError("incomplete asset payload in Intel HEX")
    print("Memory map and disk load image checked.")

if __name__ == "__main__":
    try:
        check(Path(sys.argv[1]), Path(sys.argv[2]))
    except (ValueError,OSError,IndexError) as e:
        sys.exit(f"Memory check failed: {e}")
