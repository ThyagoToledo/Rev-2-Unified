# F1 Ep1 Runtime Capture Report (2026-12-28)

Author: ThyagoToledo
Target: Resident Evil Revelations 2 PC Steam build 3658995 (`rerev2.exe`)
Game path: `E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2`
Deployed proxy: `dinput8.dll` (version `0.3.7`, Wave 3 build `03F8A0C6090AF8C8230991221EFFFE8CEB705574B971632B20D13A7C08E01BF1`, `1190912` B)
Logs: `C:\dev\Rev2CoopPlus\logs\f1_ep1_capture.log` (`26085` B), `C:\dev\Rev2CoopPlus\logs\f1_ep1_console_capture.txt`

---

## 1. Integrity Verification (Pre and Post Run)

| File | SHA-256 (Pre) | SHA-256 (Post) | Status |
| --- | --- | --- | --- |
| `rerev2.exe` | `55AC7D2BD80704C6A8A1FA7BD2371726ADBAA01AE0FDA056198FB042404367F9` | `55AC7D2BD80704C6A8A1FA7BD2371726ADBAA01AE0FDA056198FB042404367F9` | UNTOUCHED |
| `steam_api.dll` | `D99D425793F588FBC15F91C7765977CDD642B477BE01DAC41C0388AB6A5D492D` | `D99D425793F588FBC15F91C7765977CDD642B477BE01DAC41C0388AB6A5D492D` | UNTOUCHED |
| `dinput8.dll` | `03F8A0C6090AF8C8230991221EFFFE8CEB705574B971632B20D13A7C08E01BF1` | `03F8A0C6090AF8C8230991221EFFFE8CEB705574B971632B20D13A7C08E01BF1` | MATCH |

Game directory contains only original files plus `dinput8.dll` (`1190912` B). No `rev2_coop.log`, no `steam_appid.txt`, and no writes to vanilla `DATA0.DAT` (`net w give` was never executed; `coopsave` showed `co-op save none yet, record none`).

---

## 2. Launch Configuration

Launched with env vars (no disk changes to game dir):
- `SteamAppId=287290`, `SteamGameId=287290`
- `REV2_LOG=C:\dev\Rev2CoopPlus\logs\f1_ep1_capture.log`
- `REV2_CONSOLE=19876`, `REV2_LAYPROBE=1`
- `REV2_WINSIZE=1280,720`, `REV2_WINPOS=80,60`
- `REV2_BACKGROUND=1`, `REV2_MUTE=1`

Result: `PID 18916` reached `92 frames presented` in `4 s`, served all `25` UDP console commands with `rc=0`, rendered `1649` frames total, and exited cleanly via `quit` (`WM_CLOSE posted` -> `SteamAPI_Shutdown` -> `ExitProcess(0)`, `CLEAN_EXIT=True EXIT_CODE=0`).

---

## 3. Console Command Discovery and Literal Outputs

### 3.1 Available Commands
- `help`: `ping version base stub frames window iat threads stacks readmem <a> [n] readstr <a> [n] dword <a> dump <a> <len> <file> classname <a> dtiname <a> objscan <file> [filter] pad/padtap/padhold key/keydown/keyup/wmkey mouse mbtn cursor dinput pads steam diag shot log <t> quit menu ...`
- `net help`: `net: unknown command 'help' (host join status char ready start stop session event say glue setup tp anim pads trace auto name simload; plain 'net' = capture counters)` (additional dispatched words include `lay`, `pitch`, `w`, `p2guns`, `motion`).

### 3.2 Safe Entry Check for Episode 1
- `gm`: `GameMan 2760f0b0: flag8f0=0 mode8f4=0 slot0(8f8)=-1 slot1(8fc)=-1 [+900..]= 0 0 0 0`
- `menu status`: `menu: on, hooks 1ff (...), lobby closed, scene 0, menu id 0, aDemo 27a4f9a0, common menu 2ab6ee50 (hidden 0), gate 0 (BC0=0), armed 0, starts 0, autoopen 0`
- `net status`: `net: no session`
- `warp`: `warp: story episode 0 stage 0 startpos 0 scene 0 part 4294967295; aGame 00000000 state 0 sub 0; warps 0 (restart requests 0) / restart copy: none (not in an episode)`

Finding: `warp` cannot load Episode 1 from the title screen because `aGame == 00000000` and there is no restart copy outside an active episode. Because `net status` is `no session` (`coopsave` inactive), blind menu navigation was intentionally NOT performed to avoid writing to vanilla `DATA0.DAT`.

### 3.3 Probe Sequence Executed (All `rc=0`)

| Command | Literal Result |
| --- | --- |
| `version` | `rev2-coop 0.3.7 pid=18916 exe_ok=1 sha=55ac7d2bd80704c6a8a1fa7bd2371726adbaa01ae0fda056198fb042404367f9` |
| `net pitch` | `pitch: on, stub NOT installed; pose calls 0, replaced on the puppet 0, other players / stale 0; last value 0.000 (none)` |
| `net lay` | `layout stock (installed 1, gui hook 1, dirty 0): rect calls 0, gui draws 4290, fitted 0, unstretched 0, refreshes 0; hud mode 1 k+0.000 yoff+0.0; fov ref 1.50 (0 raised of 506 camera calls), classes seen:` |
| `net lay hud 0` | `hud mode 0`, `gui draws 4415` |
| `net lay log 50` (hud 0) | `hud mode 0`, `gui draws 5057` (`layout_probe_lines=0` while in `layout stock`) |
| `net lay hud 1` | `hud mode 1`, `gui draws 6360` |
| `net lay log 50` (hud 1) | `hud mode 1`, `gui draws 7001` (`layout_gui_lines=1` hook banner only; `subtitle_lines=0` at title screen) |
| `net lay` (after waits) | `gui draws 8517`, `fov ref 1.50 (0 raised of 1016 camera calls)` |
| `net lay log 0` | `gui draws 9318` |
| `net w status` | `world: hooks not installed, sync off, guard 1; calls: AddItem 0 (remote replays 0), CreateEnemy 0 (refused 0), ApplyDamage 0; sEnemy 26ce0060: list1 0, list2 0; sItem 26ce5060: list1 0, list2 0` |
| `net w doors kinds all` | `doors: sync on, learned 0, ... weapon bench actions not replayed 0; kinds: plain 0, co-op door 0, shutter 0, pair 0, other co-op 0, push box 0, carried 0, other movable 0` |
| `net w doors info 100 9 0` | `... | no such set model` |
| `readmem 7ff919 8` | `8b 43 0c 33 ff 85 c0 74` |
| `net w probe 7ff919 7 20 stack` | `probe 0 installed at 007ff919 (7 bytes stolen), log 20 calls with stack walks` |
| `net w probes` (active) | `probe 0: 007ff919 n=7 hits 0 log 20 stack active` |
| `net w unprobe 7ff919` | `probe 007ff919 removed (0 hits)` |
| `net w probes` (removed) | `probe 0: 007ff919 n=7 hits 0 log 20 stack removed` |
| `net p2guns status` | `p2guns: mode 0 (off), loot 0 (shared), ammo 100%, hp 100%, bench idle (holder -1, tx 0)` |
| `frames` | `1649 frames presented` |
| `quit` | `WM_CLOSE posted` -> `CLEAN_EXIT=True EXIT_CODE=0` |

Note: `net w probe 7ff910 9` was NEVER invoked (avoids the un-relocated `E8` call at `0x7FF914`). The safe anchor `0x7FF919` (`N=7`, bytes `8b 43 0c 33 ff 85 c0`) installed, listed, and removed cleanly at runtime with zero crash.

---

## 4. Key Log Lines (`f1_ep1_capture.log`)

```text
10:23:58.307 RE Revelations 2 co-op proxy 0.3.7 loaded (pid 18916), before the Steam stub runs
10:23:58.375 gate: exe sha256 55ac7d2bd80704c6a8a1fa7bd2371726adbaa01ae0fda056198fb042404367f9 -> Steam build 3658995 (steam)
10:23:58.375 ach: writer calls BLOCKED (REV2_ACHBLOCK=unset, test console on)
10:23:58.379 console: listening on 127.0.0.1:19876
10:23:59.009 steam: SteamAPI_Init -> 1 in 59 ms
10:23:59.012 coopsave: ISteamRemoteStorage 05B909E0: FileWrite / FileRead / FileDelete / FileExists / GetFileSize wrapped; co-op save none yet, record none
10:23:59.316 iat(first DirectInput8Create): 31 of 31 patched import slots intact, 0 changed
10:24:01.033 first Present (the game renders) on thread 12916: .text sample: 13.7% zero bytes, 3.8% 0x8B -> code
10:24:01.033 iat(first Present): 31 of 31 patched import slots intact, 0 changed
10:24:01.033 coop3: logic-thread hook installed at 00c75578 (stub 51770000)
10:24:01.033 menu: installed: campaign row ok, hide-call ok, lobby object ok, pause rows ok, pause select ok, popup text ok, own texts ok, pause result ok, episode-end menu ok
10:24:01.128 p2guns: initialized safe defaults (mode=0 loot=0 ammo=100% hp=100%)
10:24:01.128 layout: viewport rect calls redirected: viewport 0 yes, viewport 1 yes
10:24:01.128 layout: GUI transform hook installed at 0xE182A3 (stub 52BF0000)
10:24:01.129 layout: look camera hook installed at 0x4B1790
10:24:02.333 layout: look camera 2AB804B0: fov 40.00 aspect 1.7778
10:24:24.143 steam: SteamAPI_Shutdown: the co-op session is closed first
10:24:24.144 ExitProcess(0) on thread 7552, caller 011457D2 (exe+d457d2)
```

---

## 5. Items Requiring Human In-Game Control (Co-op Save / Episode 1)

Because `warp` requires an active `aGame` and `coopsave` only isolates `DATA0.DAT` during a co-op session, these measurements require a human to start/join a co-op Episode 1 session:

1. **Moira flashlight vertical pitch:** control Moira aiming level/up/down and capture `net pitch`, `net w inv`, `net motion dump me/pup`, and `readmem <player+798C> 8` (plus A/B `net pitch 0|1`).
2. **`uBioGUISubtitles` in side-by-side:** activate split-screen with a visible subtitle line, then run `net lay 1`, `net lay hud 0`, `net lay log 50`, followed by `net lay hud 1`, `net lay log 50`, then `net lay log 0`.
3. **Weapon bench `uSm1857` lock hit:** stand next to a weapon bench, inspect `net w doors kinds all` and `net w doors info 100 9 0`, install `net w probe 7ff919 7 20 stack` (verified safe in this run), open/close the bench once, read `net w probes` and log stack walk, then `net w unprobe 7ff919`.
4. **Pending item IDs (`0x0208`, `0x0302`, `0x0501`, `0x0601`):** only with isolated `coopsave` active, run `net w give <hex> 1 put` and verify in-game name/category/icon and whether `PutItem` succeeds for P2.

Process state after run: `rerev2.exe` exited cleanly; `steam.exe` (PID `7964`) remains open.
