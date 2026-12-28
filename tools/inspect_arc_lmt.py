"""Read-only MT Framework ARC (v7) and embedded LMT (v67) inspector for REV2.

Author: ThyagoToledo
Strictly read-only: never modifies or extracts files onto the game directory.
"""
from __future__ import annotations

import hashlib
import re
import struct
import sys
import zlib
from dataclasses import dataclass
from pathlib import Path

GAME_ROOT = Path(
    r"E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\nativePCNext"
)
ARC_DIR = GAME_ROOT / "arc" / "DX9NEXT"

# Common MT Framework v7 type hashes observed in REV2 DX9NEXT archives
KNOWN_TYPE_EXT = {
    0x76820D81: ".lmt",
    0x58A15856: ".mod",
    0x241F5DEB: ".tex",
    0x4E397417: ".mrl",
    0x2749C8A8: ".mfx",
    0x15302EF4: ".sdl",
    0x39C52040: ".fsm",
    0x3E363245: ".stp",
    0x215896C2: ".efl",
    0x31B81AA5: ".jex",
    0x6D5AE854: ".ean",
    0x22FA09C5: ".epv",
    0x272B80EA: ".sbc",
    0x167DBBFF: ".stq",
    0x12191BA1: ".e2d",
    0x07F768AF: ".lfd",
}

TARGET_ARCS = [
    "uPlRaidCommon.arc",
    "uPl2100.arc",
    "uPl2200.arc",
    "uPl2300.arc",
    "uPl2310.arc",
    "uPl2400.arc",
    "uPl2450.arc",
    "uPl2490.arc",
    "uSm1857.arc",
]


@dataclass(frozen=True)
class ArcEntry:
    path: str
    type_hash: int
    zsize: int
    usize: int
    flags: int
    offset: int


def parse_arc(path: Path) -> tuple[int, list[ArcEntry], bytes]:
    data = path.read_bytes()
    magic = data[:4]
    if magic != b"ARC\x00":
        raise ValueError(f"{path.name}: unexpected magic {magic!r}")
    ver, count = struct.unpack_from("<HH", data, 4)
    if ver != 7:
        raise ValueError(f"{path.name}: unsupported ARC version {ver}")
    entries: list[ArcEntry] = []
    pos = 8
    for _ in range(count):
        raw_name = data[pos : pos + 64]
        name = raw_name.split(b"\x00", 1)[0].decode("ascii", "replace")
        type_hash, zsize, raw_usize, offset = struct.unpack_from("<4I", data, pos + 64)
        usize = raw_usize & 0x1FFFFFFF
        flags = (raw_usize >> 29) & 0x7
        entries.append(ArcEntry(name, type_hash, zsize, usize, flags, offset))
        pos += 80
    return ver, entries, data


def read_entry_bytes(arc_data: bytes, ent: ArcEntry) -> bytes:
    chunk = arc_data[ent.offset : ent.offset + ent.zsize]
    if ent.zsize == ent.usize and (len(chunk) == 0 or chunk[:1] != b"\x78"):
        return chunk
    try:
        out = zlib.decompress(chunk)
    except zlib.error:
        if ent.zsize == ent.usize:
            return chunk
        raise
    if len(out) != ent.usize:
        raise ValueError(
            f"{ent.path}: decompressed size {len(out)} != header usize {ent.usize}"
        )
    return out


def parse_lmt_summary(lmt: bytes) -> dict[str, object]:
    if len(lmt) < 8 or lmt[:4] != b"LMT\x00":
        return {"valid": False, "magic": lmt[:4]}
    ver, slots = struct.unpack_from("<HH", lmt, 4)
    if 8 + slots * 4 > len(lmt):
        return {"valid": False, "ver": ver, "slots": slots, "error": "truncated"}
    ptrs = struct.unpack_from(f"<{slots}I", lmt, 8)
    pop = [i for i, x in enumerate(ptrs) if x != 0]
    # Count total track headers/frames for quick sanity check
    total_frames = 0
    for i in pop:
        off = ptrs[i]
        if off + 16 <= len(lmt):
            # LMT v67 motion entry: +0x00 tracks_ptr, +0x04 num_tracks, +0x08 num_frames
            n_frames = struct.unpack_from("<I", lmt, off + 8)[0]
            if n_frames < 100000:
                total_frames += n_frames
    return {
        "valid": True,
        "ver": ver,
        "slots": slots,
        "populated": len(pop),
        "empty": slots - len(pop),
        "indices": pop,
        "size": len(lmt),
        "total_frames": total_frames,
    }


def compact_ranges(nums: list[int]) -> str:
    if not nums:
        return "[]"
    ranges: list[str] = []
    start = prev = nums[0]
    for n in nums[1:]:
        if n == prev + 1:
            prev = n
        else:
            ranges.append(f"{start}" if start == prev else f"{start}..{prev}")
            start = prev = n
    ranges.append(f"{start}" if start == prev else f"{start}..{prev}")
    return "[" + ", ".join(ranges) + "]"


def inspect_arc(arc_name: str, show_all_entries: bool = False) -> list[tuple[str, dict[str, object]]]:
    path = ARC_DIR / arc_name
    print(f"\n=== {arc_name} ({path.stat().st_size} B) ===")
    ver, entries, arc_data = parse_arc(path)
    print(f"ver={ver} entries={len(entries)}")
    type_counts: dict[int, int] = {}
    lmt_results: list[tuple[str, dict[str, object]]] = []
    for ent in entries:
        type_counts[ent.type_hash] = type_counts.get(ent.type_hash, 0) + 1
        ext = KNOWN_TYPE_EXT.get(ent.type_hash, f".0x{ent.type_hash:08x}")
        if show_all_entries:
            print(f"  [{ext:12s}] {ent.path} (z={ent.zsize}, u={ent.usize}, f={ent.flags})")
        if ent.type_hash == 0x76820D81:
            raw = read_entry_bytes(arc_data, ent)
            info = parse_lmt_summary(raw)
            info["sha10"] = hashlib.sha256(raw).hexdigest()[:10]
            lmt_results.append((ent.path, info))
    summary = ", ".join(
        f"{KNOWN_TYPE_EXT.get(h, f'0x{h:08x}')}={c}"
        for h, c in sorted(type_counts.items(), key=lambda kv: -kv[1])
    )
    print(f"types: {summary}")
    if lmt_results:
        print(f"embedded LMTs ({len(lmt_results)}):")
        for lpath, info in lmt_results:
            if not info.get("valid"):
                print(f"  {lpath}: INVALID {info}")
                continue
            idx_list = info["indices"]
            assert isinstance(idx_list, list)
            print(
                f"  {lpath:48s} size={info['size']:7d} B sha={info['sha10']} ver={info['ver']} "
                f"slots={info['slots']:3d} pop={info['populated']:3d} "
                f"empty={info['empty']:3d} frames={info['total_frames']:6d} "
                f"idx={compact_ranges(idx_list)}"
            )
    else:
        print("embedded LMTs: 0")
    return lmt_results


def scan_extra_raid_arcs() -> None:
    print("\n=== OTHER uPl*.arc LMT QUICK CHECK ===")
    for p in sorted(ARC_DIR.glob("uPl*.arc")):
        if p.name in TARGET_ARCS or any(k in p.name for k in ("Hand", "Head", "Voice", "Gesture")):
            continue
        if not p.name.startswith(("uPl21", "uPl22", "uPl23", "uPl24", "uPl20")):
            continue
        _, entries, _ = parse_arc(p)
        lmts = [e.path.split("\\")[-1] for e in entries if e.type_hash == 0x76820D81]
        print(f"  {p.name:20s} entries={len(entries):3d} lmts({len(lmts)}): {lmts}")


def inspect_weapon_arcs() -> None:
    print("\n=== WEAPON ARCHIVE LMT SUMMARY ===")
    for name in (
        "uWp0100.arc", "uWp0200.arc", "uWp0300.arc", "uWp0400.arc",
        "uWp0500.arc", "uWp0600.arc", "uWp0710.arc", "uWp0800.arc",
        "uWp0950.arc", "uWp1000.arc", "uWp1100.arc", "uWp1200.arc",
        "uWp1400.arc", "uWp1420.arc", "uWp1460.arc", "uWp1500.arc",
        "uWp1600.arc", "uWp1800.arc",
    ):
        p = ARC_DIR / name
        if not p.exists():
            continue
        _, entries, data = parse_arc(p)
        lmts = []
        for e in entries:
            if e.type_hash == 0x76820D81:
                info = parse_lmt_summary(read_entry_bytes(data, e))
                lmts.append(f"{e.path.split(chr(92))[-1]}({info['slots']}/{info['populated']})")
        print(f"  {name:14s} entries={len(entries):2d} lmts={lmts}")


def inspect_sm1857_ahs() -> None:
    ahs = GAME_ROOT / "soft" / "chara" / "sm" / "sm1857" / "hit" / "sm1857.ahs"
    print(f"\n=== sm1857.ahs ({ahs.stat().st_size} B) ===")
    data = ahs.read_bytes()
    strs = [s.decode("ascii", "replace") for s in re.findall(rb"[\x20-\x7e]{3,}", data)]
    print(f"magic={data[:4]!r} u32[0..7]={[hex(x) for x in struct.unpack_from('<8I', data, 0)]}")
    print(f"strings={strs}")


def main() -> int:
    if not ARC_DIR.is_dir():
        print(f"ERROR: ARC dir not found: {ARC_DIR}", file=sys.stderr)
        return 1
    for name in TARGET_ARCS:
        inspect_arc(name, show_all_entries=(name in ("uPlRaidCommon.arc", "uSm1857.arc")))
    scan_extra_raid_arcs()
    inspect_weapon_arcs()
    inspect_sm1857_ahs()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
