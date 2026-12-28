import json
from pathlib import Path

ROOT = Path(r"E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\nativePCNext")
DX9 = ROOT / "arc" / "DX9NEXT"
SOFT = ROOT / "soft"

def file_info(p: Path):
    return {"path": str(p.relative_to(ROOT)).replace("\\", "/"), "size": p.stat().st_size}

report = {
    "uWp_arcs": sorted([file_info(p) for p in DX9.glob("uWp*.arc")], key=lambda x: x["path"]),
    "uPl_body_arcs": sorted(
        [file_info(p) for p in DX9.glob("uPl*.arc") if "Hand" not in p.name and "Head" not in p.name and "Voice" not in p.name and "Gesture" not in p.name],
        key=lambda x: x["path"]
    ),
    "wp_table_files": sorted([file_info(p) for p in (SOFT / "chara" / "wp").rglob("*") if p.is_file() and ("Table" in str(p) or "Parts" in str(p))], key=lambda x: x["path"]),
    "em9999_files": sorted([file_info(p) for p in (SOFT / "chara" / "em" / "em9999").rglob("*") if p.is_file()], key=lambda x: x["path"]),
    "test_stage_dirs": {},
    "extra_candidates": []
}

for sd in ["s0001", "s0002", "s0003", "s0004", "s0006", "s0007", "s0060", "s0061", "s0062", "s0071"]:
    d = SOFT / "stage" / sd
    if d.exists():
        files = sorted([file_info(p) for p in d.rglob("*") if p.is_file()], key=lambda x: x["path"])
        report["test_stage_dirs"][sd] = {"count": len(files), "sample": files[:5]}

for rel in ["damage_check.gdm", "inventory.ivt", "key_item.key", "swap_path.sap", "soft/chara/sm/sm1846/laserSightTest.sdl", "sound/se/em/em_cmn/source/em_cmn_soldier_death.xsew"]:
    p = ROOT / rel
    if p.exists():
        report["extra_candidates"].append(file_info(p))

out = Path(r"C:\dev\Rev2CoopPlus\docs\asset_audit.json")
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(json.dumps(report, indent=2), encoding="utf-8")

print(f"uWp_arcs: {len(report['uWp_arcs'])}")
print(f"uPl_body_arcs: {len(report['uPl_body_arcs'])} -> {[x['path'].split('/')[-1] for x in report['uPl_body_arcs']]}")
print(f"wp_table_files: {len(report['wp_table_files'])}")
for x in report["wp_table_files"][:25]:
    print(f"  {x['path']} ({x['size']} B)")
print(f"em9999_files: {report['em9999_files']}")
print("test_stage_dirs:")
for k, v in report["test_stage_dirs"].items():
    print(f"  {k}: {v['count']} files, sample={[s['path'] for s in v['sample'][:2]]}")
print(f"extra_candidates: {report['extra_candidates']}")
