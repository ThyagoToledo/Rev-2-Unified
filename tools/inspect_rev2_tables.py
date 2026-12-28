"""Read-only inspector for Resident Evil: Revelations 2 binary tables and LMT motion files.

Author: ThyagoToledo
Strictly read-only: never writes inside the game installation directory.
"""
from __future__ import annotations

import os
import re
import struct
import sys
from pathlib import Path

GAME_ROOT = Path(
    r"E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\nativePCNext"
)


def section(title: str) -> None:
    print(f"\n=== {title} ===")


def dump_key_item(path: Path) -> None:
    section(f"key_item.key ({path.stat().st_size} B)")
    data = path.read_bytes()
    magic = data[:4]
    ver, count = struct.unpack_from("<II", data, 4)
    expected = 12 + count * 40
    print(f"magic={magic!r} ver=0x{ver:08x} count={count} expected_size={expected} actual={len(data)}")
    by_cls: dict[int, list[int]] = {}
    all_ids: list[int] = []
    for i in range(count):
        off = 12 + i * 40
        item_id = struct.unpack_from("<I", data, off)[0]
        all_ids.append(item_id)
        by_cls.setdefault((item_id >> 8) & 0xFF, []).append(item_id)
    for cls in sorted(by_cls):
        arr = sorted(by_cls[cls])
        hx = ", ".join(f"0x{x:04x}" for x in arr)
        print(f"  class 0x{cls:02x} ({len(arr):3d}): {hx}")
    print(f"  duplicates: {len(all_ids) - len(set(all_ids))}")


def dump_inventory_ivt(path: Path) -> None:
    section(f"inventory.ivt ({path.stat().st_size} B)")
    data = path.read_bytes()
    magic, ver, sec_cnt, p0, p1, p2, n_items = struct.unpack_from("<4s6I", data, 0)
    print(f"magic={magic!r} ver=0x{ver:08x} hdr=({sec_cnt},{p0},{p1},{p2}) n_items={n_items}")
    pos = 28
    by_cls: dict[int, list[tuple[int, int, int, int, int, tuple[int, int, int]]]] = {}
    for _ in range(n_items):
        iid, msg_id, _b, _c, stk, f5, f6, _f7, f8, _f9 = struct.unpack_from("<10I", data, pos)
        flags = struct.unpack_from("<3B", data, pos + 40)
        by_cls.setdefault((iid >> 8) & 0xFF, []).append((iid, msg_id, stk, f5, f8, flags))
        pos += 43
    n_recipes = struct.unpack_from("<I", data, pos)[0]
    pos += 4
    recipes = []
    for _ in range(n_recipes):
        recipes.append(struct.unpack_from("<5I", data, pos))
        pos += 20
    expected = 28 + n_items * 43 + 4 + n_recipes * 20
    print(f"parsed={n_items} items + {n_recipes} recipes expected={expected} end_pos={pos} actual={len(data)}")
    if pos != len(data):
        raise ValueError(f"inventory.ivt size mismatch: parsed {pos} of {len(data)} bytes")
    for cls in sorted(by_cls):
        arr = sorted(by_cls[cls], key=lambda x: x[0])
        ids = ", ".join(f"0x{x[0]:04x}" for x in arr)
        print(f"  class 0x{cls:02x} ({len(arr):2d}): {ids}")
    print("  recipes:")
    for a, b, out_id, cnt, u in recipes:
        print(f"    0x{a:04x} + 0x{b:04x} -> 0x{out_id:04x} x{cnt} (u={u})")


def dump_mwp_full(path: Path) -> None:
    section(f"MenuWeaponParamCampaign.mwp ({path.stat().st_size} B)")
    data = path.read_bytes()
    off = data.index(b"mFireRate\x00") + len(b"mFireRate\x00") + 1
    unk_one, payload_sz, count = struct.unpack_from("<III", data, off)
    print(f"data_start=0x{off:x} header=({unk_one}, payload_sz=0x{payload_sz:x}, count={count})")
    p = off + 12
    wids = struct.unpack_from(f"<{count}I", data, p)
    p += count * 4
    c1 = struct.unpack_from("<I", data, p)[0]; p += 4
    dmg_base = struct.unpack_from(f"<{c1}I", data, p); p += c1 * 4
    c2 = struct.unpack_from("<I", data, p)[0]; p += 4
    dmg_bonus = struct.unpack_from(f"<{c2}I", data, p); p += c2 * 4
    c3 = struct.unpack_from("<I", data, p)[0]; p += 4
    fr_seq = struct.unpack_from(f"<{c3}f", data, p); p += c3 * 4
    c4 = struct.unpack_from("<I", data, p)[0]; p += 4
    fr = struct.unpack_from(f"<{c4}f", data, p); p += c4 * 4
    print(f"counts=({count},{c1},{c2},{c3},{c4}) end_pos={p}/{len(data)}")
    nonzero = [(i, wids[i], dmg_base[i], dmg_bonus[i], fr_seq[i], fr[i]) for i in range(count) if wids[i] != 0]
    print(f"non-zero weapon entries: {len(nonzero)}")
    print("  idx | id     | dmg_base | dmg_bonus | fr_seq | fire_rate")
    for idx, wid, db, dbon, fs, f in nonzero:
        print(f"  {idx:3d} | 0x{wid:04x} | {db:8d} | {dbon:9d} | {fs:6.1f} | {f:9.3f}")


def dump_lvt_full(path: Path) -> None:
    section(f"WeaponPartsTable.lvt ({path.stat().st_size} B)")
    data = path.read_bytes()
    magic, ver, unk0, ncols, nrows = struct.unpack_from("<4s4I", data, 0)
    col_types = struct.unpack_from(f"<{ncols}H", data, 20)
    pos = 20 + ncols * 2
    print(f"magic={magic!r} ver={ver} unk0={unk0} ncols={ncols} nrows={nrows} col_types={col_types} start={pos}")
    pos = 36
    rows = []
    for _ in range(nrows):
        chunk = data[pos : pos + 40]
        pos += 40
        row = [chunk[1], chunk[3], chunk[4]]
        for foff in (5, 10, 15, 20, 25, 30, 35):
            tag = chunk[foff]
            if tag == 2:
                row.append(struct.unpack_from("<i", chunk, foff + 1)[0])
            elif tag == 3:
                row.append(round(struct.unpack_from("<f", chunk, foff + 1)[0], 3))
            else:
                raise ValueError(f"Unexpected LVT tag {tag} at offset {pos - 40 + foff}")
        rows.append(row)
    print(f"parsed {len(rows)}/{nrows} rows, end_pos={pos}/{len(data)}")
    camp = [r for r in rows if 1 <= r[6] <= 4]
    raid = [r for r in rows if r[6] == 99]
    print(f"campaign_rows={len(camp)} (f4 groups={len({r[7] for r in camp})}) raid_or_tier99_rows={len(raid)}")
    print("first 5 rows:")
    for i, r in enumerate(rows[:5]):
        print(f"  [{i:3d}] {r}")
    print("last 5 rows:")
    for i, r in enumerate(rows[-5:], nrows - 5):
        print(f"  [{i:3d}] {r}")


def dump_lmt_details() -> None:
    section("LMT full details (AcA + KPK)")
    pl_root = GAME_ROOT / "soft" / "chara" / "pl"
    # Confirmed by native/coop3.c:464 (uPl2210 Claire, uPl2310 Moira) and native/warp.inc:272 (uPl2240 Claire family)
    names = {
        "pl2100": "Barry",
        "pl2200": "Claire",
        "pl2300": "Moira",
        "pl2400": "Natalia",
    }
    for kind in ("AcA", "KPK"):
        print(f"  -- {kind}.lmt --")
        sets = {}
        for pl, cname in names.items():
            p = pl_root / pl / "motsoft" / f"{pl}{kind}.lmt"
            if not p.exists():
                print(f"    {pl} ({cname:7s}): MISSING")
                continue
            data = p.read_bytes()
            ver, slots = struct.unpack_from("<HH", data, 4)
            ptrs = struct.unpack_from(f"<{slots}I", data, 8)
            pop = [i for i, x in enumerate(ptrs) if x != 0]
            # Read frame count / loop frame from each motion entry header if ptr valid
            # MT Framework LMT v67 motion header: +0x00 track_ptr, +0x04 track_cnt, +0x08 num_frames, +0x0c loop_frame
            sets[pl] = set(pop)
            print(
                f"    {pl} ({cname:7s}): size={len(data):6d} B ver={ver} slots={slots:3d} "
                f"populated={len(pop):2d} empty={slots - len(pop):3d} indices={pop}"
            )
        if kind == "AcA" and len(sets) == 3:
            b, c, m = sets["pl2100"], sets["pl2200"], sets["pl2300"]
            print(f"    AcA only in Barry (pl2100) vs Claire (pl2200):  {sorted(b - c)}")
            print(f"    AcA only in Claire (pl2200) vs Barry (pl2100):  {sorted(c - b)}")
            print(f"    AcA only in Moira (pl2300) vs Claire (pl2200):  {sorted(m - c)}")
            print(f"    AcA common to all 3: {len(b & c & m)} slots -> {sorted(b & c & m)}")
        if kind == "KPK" and len(sets) == 4:
            u = set.union(*sets.values())
            inter = set.intersection(*sets.values())
            print(f"    KPK common to all 4: {sorted(inter)}")
            for pl, cname in names.items():
                diff = sorted(sets[pl] - inter)
                if diff:
                    print(f"    KPK extra in {pl} ({cname}): {diff}")


def dump_em9999_tbl(path: Path) -> None:
    section(f"em9999_local.tbl ({path.stat().st_size} B)")
    data = path.read_bytes()
    print(f"magic={data[:4]!r} len={len(data)}")
    # Header looks like magic(4), ver(4), count(4), then records of 24 bytes? Let's print u32 + f32 view
    for off in range(0, min(200, len(data)), 16):
        u = struct.unpack_from("<4I", data, off)
        f = struct.unpack_from("<4f", data, off)
        fs = ", ".join(f"{x:.3f}" if (1e-3 <= abs(x) <= 1e4) else "-" for x in f)
        print(f"  0x{off:03x}: u32={u} | f32=[{fs}]")
    # Count distinct small ints and floats
    floats = []
    for off in range(12, len(data), 4):
        f = struct.unpack_from("<f", data, off)[0]
        if 0.05 <= abs(f) <= 100.0:
            floats.append(round(f, 3))
    print(f"plausible float count: {len(floats)}, unique sample: {sorted(set(floats))[:20]}")


def main() -> int:
    if not GAME_ROOT.is_dir():
        print(f"ERROR: game root not found: {GAME_ROOT}", file=sys.stderr)
        return 1
    dump_key_item(GAME_ROOT / "key_item.key")
    dump_inventory_ivt(GAME_ROOT / "inventory.ivt")
    dump_mwp_full(GAME_ROOT / "soft" / "chara" / "wp" / "TableData" / "MenuWeaponParamCampaign.mwp")
    dump_lvt_full(GAME_ROOT / "soft" / "chara" / "wp" / "WeaponPartsTable" / "WeaponPartsTable.lvt")
    dump_lmt_details()
    dump_em9999_tbl(GAME_ROOT / "soft" / "chara" / "em" / "em9999" / "em9999_local.tbl")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
