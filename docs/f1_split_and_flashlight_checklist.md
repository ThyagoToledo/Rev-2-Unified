# F1 Runtime Checklist: Split-Screen Subtitles, Moira Flashlight Pitch, Weapon Bench, Item IDs, and O6 Audit

Author: ThyagoToledo
Scope: Read-only runtime capture guide for `@deployer-runtime` and read-only audit of `native/wrec_prio.h` vs `native/world.inc`.
Target build: Resident Evil Revelations 2 PC Steam build 3658995 (`rerev2.exe`).
Console client: `C:\dev\Rev2CoopPlus\tools\r2console.py` (default port `28200`; pass `-p 19876` when launched with `REV2_CONSOLE=19876`).

---

## 1. Environment Variables (Launch Setup)

Set these before starting the game (no game files are modified):

| Variable | Value | Purpose |
| --- | --- | --- |
| `REV2_LOG` | `C:\dev\Rev2CoopPlus\logs\f1_runtime.log` | Captures all `layout:`, `pitch:`, `motion:`, `world:` and `probe` lines |
| `REV2_CONSOLE` | `19876` | Enables UDP test console on `127.0.0.1:19876` |
| `REV2_LAYPROBE` | `1` | Installs `splitlay.inc` GUI hook early so stock split draws can be probed (`splitlay.inc:268`) |
| `REV2_AIMPITCH` | `1` (default) | Ensures `pitch.inc` hook at `0x718610` is active (set `0` only for A/B comparison) |
| `REV2_MOTION` | `1` (default) | Ensures `pmot.inc` motion mirror and `net motion dump` are active |

Quick sanity check after game reaches title screen:

```powershell
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 ping version diag gm "net status" "net pitch" "net lay"
```

---

## 2. Live Capture Commands by Investigation Target

### 2.1 Moira Flashlight Vertical Pitch

Background (`native/pitch.inc:1-78`):
- `pitch.inc` hooks `0x718610` (`FUN_007153A0`, `7` bytes stolen) and replaces `xmm1` (aim pitch) only for the puppet (`player == g_pit_obj`) while fresh (`<= 400 ms`).
- The engine writes pitch to `player + 0x798C` (duplicate `+0x7990`) and aim camera `+0x828` / `+0x838`.
- `README.md` flags Moira's flashlight as unverified (possibly a separate pose path).

Commands while controlling Moira (aim level, full up, full down):

```powershell
# 1. Confirm hook installed and live counters
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net pitch"

# 2. Check equipped weapon slots, hand slot, and Moira's flashlight object
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w inv" "net w inv 0" "net w inv 1"

# 3. Dump active motion layers, action id, ctrl flags, and bank 15
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net motion dump me" "net motion dump pup"

# 4. Read raw float bytes at player+0x798C (+0x7990) once player addr is printed by `net w inv`
#    Example: if player=0x12345678, compute 0x12345678 + 0x798C = 0x1234D004
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "readmem <player+798C> 8"

# 5. Optional A/B test on puppet if two endpoints are linked
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net pitch 0"
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net pitch 1"
```

What to record in the F1 report:
- `pitch: on/off, stub installed/NOT installed; pose calls ..., replaced on the puppet ..., last value ...`.
- Raw floats at `+0x798C` and `+0x7990` for level, full up, and full down with flashlight OFF vs ON (aiming beam).
- Layer IDs and motion IDs from `net motion dump me` while shining flashlight up vs down (to see if a separate upper-body/arm layer overrides `FUN_007153A0`).
- Wait: if `+0x798C` changes with the stick/mouse while the beam stays level on the puppet, inspect the flashlight controller/transform path in F3.

---

### 2.2 `uBioGUISubtitles` Draw Calls and Viewports (Side-by-Side Seam Bug)

Background (`native/layout_logic.h:87-109`, `native/splitlay.inc:107-143`, `splitlay.inc:268`):
- `lay_hud_unstretch()` already maps a `1280x720` box strictly inside a `640x720` half viewport (`s=0.5`, `c=(1/640, -1/720, -1, 0)`, `x` in `[-1, +1]`).
- Crucial detail in `splitlay.inc:134`: `lay_gui_probe()` returns immediately when `(g_lay == LAY_SIDE && g_lay_hud_mode)`. To log raw pre-fit `probe` lines for `uBioGUISubtitles`, you MUST temporarily set `net lay hud 0` first.
- `lay_gui_adjust()` (`splitlay.inc:114-115`) returns early when `lay_vp_of(w, h) < 0` (e.g. if `uBioGUISubtitles` is drawn into a full-screen `1280x720` viewport).

Commands during local split screen while a subtitle line is visible on screen:

```powershell
# 1. Inspect current state and ensure side-by-side is active
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net lay" "net lay 1"

# 2. Capture raw pre-fit draws (requires hud=0 so lay_gui_probe executes at splitlay.inc:134)
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net lay hud 0" "net lay log 50"
Start-Sleep -Seconds 2

# 3. Restore hud=1 and capture post-adjust draws (`gui ... unstretched/fit/stretch`)
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net lay hud 1" "net lay log 50"
Start-Sleep -Seconds 2

# 4. Dump summary counters and list of seen GUI classes (note '*' = stretched)
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net lay"
```

What to extract from `f1_runtime.log`:
1. Exact `draw WxH` and `vp` returned by `lay_vp_of(w, h)` for every `uBioGUISubtitles` line (`vp=-1` confirms full-screen draw bypassing `lay_gui_adjust`; `vp=0`/`1` indicates per-viewport draw).
2. Exact `c[0..3]` before and after `lay_hud_unstretch`, plus `scale globals` (`0x153C628`, `0x153C62C`).
3. Number of `uBioGUISubtitles` calls per frame (1 shared draw vs 2 per viewport). Moving 1 shared full-screen draw into left half would hide subtitles from P2 unless `splitlay.inc` duplicates it.
4. Whether the subtitle text overflows the half visually even when `c[0..3]` maps `[0..1280]` to `[-1..+1]` (which would point to D3D9 viewport/scissor mismatch during `0xE18040`).

Restore when done:

```powershell
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net lay hud 1" "net lay log 0"
```

---

### 2.3 Weapon Bench Player Lock (`cSmRemodelTableAction::Start` at `0x7FF910`)

Background (`native/objsync_logic.h:33,63,90,111`, `native/door.inc:301-305,499`):
- `uSmRemodelTable` (example `uSm1857 (100,9,0)`) is currently classified `OS_REMODEL_OP` (never sent, never replayed) because a bare `ChangeAction` has no user (`action+0xC == NULL`), triggering AV at `exe+2fcdb0` (read `0x790C`).
- `probe_install()` (`native/probe.inc:76`) rejects lengths outside `5..14` or prologues starting with a branch (`E8`, `E9`, `EB`, `70..7F`, `0F`). Always inspect the bytes FIRST before probing.

Commands when standing next to a weapon bench:

```powershell
# 1. Inspect current door/bench counters and locate active uSmRemodelTable instances
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w doors" "net w doors kinds all"

# 2. Dump bench set-model state (replace 100 9 0 if `kinds all` reports another layout ID)
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w doors info 100 9 0"

# 3. MANDATORY: read prologue bytes at 0x7FF910 before installing any probe
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "readmem 7ff910 16"

# 4. ONLY after confirming an exact instruction boundary N in 5..14 and no leading branch:
#    Logs registers, stack walk, and 64 bytes of ecx (action object; user ptr at +0xC).
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w probe 7ff910 <N> 20 stack c 64"

# 5. Open and close the weapon bench once in-game, then inspect hits and remove probe
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w probes" "net w unprobe 7ff910" "net w doors"
```

What to record:
- Exact prologue bytes of `0x7FF910` and `N` used.
- `ecx` dump (specifically `+0x0C` user pointer) and `ret exe+...` / `stack:` call sites when P1 opens the bench.
- Confirm whether `weapon bench actions not replayed` increments if tested with a partner.
- Whether `net w doors info` reveals a user/lock field in the embedded action object (`+0x1A38`).

---

### 2.4 Pending Item IDs (`0x0208`, `0x0302`, `0x05xx`, `0x06xx`)

Background (from `docs/f1_item_weapon_report.md` / board #10, #14):
- `0x0201..0x020A` are ammo except `0x0208` (`stk=1` in `inventory.ivt`, kept conservative in `p2g_classify_item`).
- `0x0301..0x0305` are herbs/healing except `0x0302` (`stk=1`, kept conservative).
- `0x05xx` (34 IVT entries) and `0x06xx` (`0x0601`, `0x0602`) are pending runtime confirmation (parts/cases/containers vs shared keys).
- Safety (`native/world.inc:1349-1360`): `net w give <hex> <count> put` uses `h_putitem` (safe story grant path). NEVER pass `add` for `0x01xx` weapons (`AddItem` without a world object crashes at `0x40ACE3`). Use disposable test slot/state, never save over a vanilla campaign save.

Commands (in a safe co-op/test session, NOT overwriting vanilla saves):

```powershell
# 1. Baseline inventory snapshot for both slots
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w inv 0" "net w inv 1"

# 2. Grant one pending ID at a time via PutItem (safe path; check result `ok 1` vs `ok 0`)
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w give 0208 1 put" "net w inv"
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w give 0302 1 put" "net w inv"
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w give 0501 1 put" "net w inv"
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w give 0601 1 put" "net w inv"

# 3. Check `p2guns` status (should remain safe defaults 0/0/100/100 if integrated)
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net p2guns status"
```

What to record:
- Whether `PutItem` succeeded (`ok 1`), whether the item appeared in `inv_personal` (`[slot]<id> x<count>`), and its in-game name/category icon (screenshot or pause menu inspection).
- Confirm whether `0x0208` and `0x0302` are actual ammo/herb items or special/key/single-use upgrades.
- Confirm whether `0x05xx` / `0x06xx` are Weapon Parts / Parts Box / Expansion Kits and whether P2 receives them properly without consuming P1's copy.

---

## 3. Read-Only Audit: `native/wrec_prio.h` (O6) vs `native/world.inc`

Files audited:
- `C:\dev\Rev2CoopPlus\native\wrec_prio.h` (lines 1-97)
- `C:\dev\Rev2CoopPlus\native\wrec_logic.h` (lines 1-92)
- `C:\dev\Rev2CoopPlus\native\world.inc` (lines 1844-1940, 2004-2090)

### 3.1 Orphan Timeout Compatibility: PASS

- `wrec_orphan()` (`wrec_logic.h:83-89`) triggers only when:
  `now - last_seen >= WREC_ORPHAN_MS (10000 ms)` AND `batches_since >= WREC_ORPHAN_BATCHES (40)`.
- `wrec_should_send_delta()` (`wrec_prio.h:59-75`) enforces a mandatory keepalive whenever:
  `(uint32_t)(now_ms - prev->sent_ms) >= WREC_PRIO_REFRESH_MS (1000 ms)`.
- Worst-case visit interval with `WREC_LIVE_MAX = 128`, `WREC_PER_BATCH = 12`, `WREC_MAX_BATCHES = 4`: `ceil(128 / 48) = 3` ticks * `66 ms` = `~198 ms`. Even with a distant idle enemy, refresh happens at most every `~1.2 s`, which is **>8x below** the `10 s` orphan timeout.
- Empty ticks do not inflate `g_w_rx_batches`: `world.inc:1938` sends only `if (recs && ...)`.
- Slot collision safety: `win[i]` is bounded by `WREC_LIVE_MAX = 128 == WREC_PRIO_SLOTS = 128u`. If the enemy list shifts, `wrec_snap_matches_id()` (`wrec_prio.h:54`) checks `(valid, a, b, c)` and forces an immediate send on mismatch.
- Missing player positions fail safe: `wrec_is_near_any()` (`wrec_prio.h:42-51`) returns `1` (send every tick at full rate) when `!has_p0 && !has_p1`.

### 3.2 `w_flash_watch` Compatibility: PASS

- `w_flash_watch(o, &l, act, hp)` is called at `world.inc:1931`, AFTER the delta-skip check at `world.inc:1926`.
- `w_flash_watch` (`world.inc:1844-1883`) tracks ONLY:
  1. entry into `act == 0xA2` (`DmgFlash`), and
  2. subsequent `act != g_fw[k].act` transitions within `15000 ms`.
- Because `wrec_should_send_delta()` (`wrec_prio.h:69`) returns `1` immediately whenever `prev->act != act` (even for distant enemies), O6 does NOT drop or delay any transition observed by `w_flash_watch`.
- Note: if an enemy flips `0xA2 -> X -> 0xA2` between two `66 ms` ticks, both pre-O6 and post-O6 sample once per `66 ms` tick anyway (no regression).

### 3.3 Minor Non-Blocking Observations for Future Cleanup

1. `g_w_snaps` is never cleared on level reload. If a reloaded enemy reuses the same `(slot_idx, a, b, c, pos, hp, act, pstate, target)` within `1000 ms`, its first update is delayed by at most `1 s` (still safe vs `10 s` orphan timeout).
2. `g_w_prio_skip` (`world.inc:1886`, incremented at `:1927`) is never printed in `net w status` or reset, so runtime skip ratio cannot be queried from console yet.
3. `yaw` is omitted from `wrec_should_send_delta()`. A distant idle enemy that only rotates in place waits up to `1000 ms` (`WREC_PRIO_REFRESH_MS`) for its replica to reflect the new facing angle.
4. `world.inc:1908` reads `player_obj(0)` and `player_obj(1)` directly instead of `g_my_slot` / `g_rem_slot`. Works whenever players occupy slots 0/1; if either is in a different slot in a special mode, proximity falls back to the other player (or to `1` if neither is in 0/1).
5. `world.inc:1924` masks `win[i] & (WREC_PRIO_SLOTS - 1u)`. Keep `static_assert` or a comment tying `WREC_PRIO_SLOTS >= WREC_LIVE_MAX` if `WREC_LIVE_MAX` is ever raised above `128`.

---

## 4. Clean Teardown After Capture

```powershell
# Remove any active probe installed during section 2.3 and restore HUD/log flags
python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876 "net w unprobe 7ff910" "net w probes" "net lay hud 1" "net lay log 0" "net pitch 1"
```

Verify in `C:\dev\Rev2CoopPlus\logs\f1_runtime.log` that no crash/AV occurred and copy only the relevant excerpts into the F1 runtime report.
