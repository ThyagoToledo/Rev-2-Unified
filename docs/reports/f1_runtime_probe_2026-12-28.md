# F1 Runtime Probe Report (2026-12-28)

Author: ThyagoToledo
Target: Resident Evil Revelations 2 PC Steam build 3658995 (`rerev2.exe`)
Game path: `E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2`
Deployed proxy: `dinput8.dll` (version `0.3.7`, baseline F0/F2 build)
Logs folder: `C:\dev\Rev2CoopPlus\logs\`

---

## 1. Integrity and Backup Verification

Pre-deploy and post-run SHA-256 checks passed with zero divergence:

| File | Expected SHA-256 | Observed (Pre & Post) | Status |
| --- | --- | --- | --- |
| `rerev2.exe` | `55AC7D2BD80704C6A8A1FA7BD2371726ADBAA01AE0FDA056198FB042404367F9` | `55AC7D2BD80704C6A8A1FA7BD2371726ADBAA01AE0FDA056198FB042404367F9` | UNTOUCHED |
| `dinput8.dll` (built & deployed) | `3DEFDCF0436E2128DFF03A5EACE21EB697CF07CAAE6DBF1050426898780F614A` | `3DEFDCF0436E2128DFF03A5EACE21EB697CF07CAAE6DBF1050426898780F614A` | MATCH |
| `steam_api.dll` | unmodified | `D99D425793F588FBC15F91C7765977CDD642B477BE01DAC41C0388AB6A5D492D` | UNTOUCHED |

Backups confirmed present in `C:\dev\backups\`:
- `C:\dev\backups\rev2-save-2026-12-28\config.ini` (`2739` bytes)
- `C:\dev\backups\rev2-steam-287290-1086055450-2026-12-28\remotecache.vdf` (`302` bytes)
- `C:\dev\backups\rev2-steam-287290-1086055450-2026-12-28\remote\DATA0.DAT` (`1211028` bytes)

Game directory top-level after cleanup contains only original files plus `dinput8.dll` (`1185792` bytes). No stray `rev2_coop.log`, no `steam_appid.txt`, and no `.arc`/`.lmt`/save modifications. `dinput8.dll` remains deployed because there were zero crashes and all SHA-256 checks matched (no rollback triggered).

---

## 2. Launch Behavior Discovery (SteamDRM Env Stripping)

Three controlled launch observations were logged:

1. **Pre-Steam direct launch** (`f1_pre_steam_2916.log`, PID `2916`):
   `dinput8.dll` loaded before Steam stub, passed SHA-256 gate, blocked achievement writes, and opened console on `127.0.0.1:19876`. Because Steam was not running, `rerev2.exe` triggered Steam (`PID 7964`) and exited so Steam could relaunch `rerev2.exe` (`PID 26284`).
2. **Steam-relaunched process** (`f1_steam_relaunch_26284.log`, PID `26284`):
   Because Steam relaunched `rerev2.exe` without inheriting `REV2_*` env vars, the game wrote to default `rev2_coop.log` (removed after archiving to `logs/`), did NOT open `127.0.0.1:19876`, and reached `first Present` and full menu/lobby hook installation cleanly. Even with Steam already running, launching `rerev2.exe` without `SteamAppId` caused SteamDRM to relaunch without env vars (`PID 8660 -> PID 22416`).
3. **Direct launch with `SteamAppId=287290` and `SteamGameId=287290` env vars** (`f1_runtime.log`, PID `20896`; prior check PID `21676`):
   Kept the exact same PID without creating `steam_appid.txt`, preserved all `REV2_*` env vars (`REV2_LOG`, `REV2_CONSOLE=19876`, `REV2_LAYPROBE=1`, `REV2_WINSIZE=1280,720`, `REV2_WINPOS=80,60`, `REV2_BACKGROUND=1`, `REV2_MUTE=1`), reached `94 frames presented` in 4 s (`1223` frames total), answered every UDP console command, and exited cleanly via `quit` (`WM_CLOSE` -> `ExitProcess(0)`).

Note: `REV2_WINDOWED` is not a recognized env var in `native/testmode.c`; windowed mode at `1280x720` was enforced via `REV2_WINSIZE=1280,720`, `REV2_WINPOS=80,60`, and `REV2_BACKGROUND=1`.

---

## 3. Key Runtime Log Lines (`f1_runtime.log`, PID `20896`)

```text
09:55:55.064 RE Revelations 2 co-op proxy 0.3.7 loaded (pid 20896), before the Steam stub runs
09:55:55.134 gate: exe sha256 55ac7d2bd80704c6a8a1fa7bd2371726adbaa01ae0fda056198fb042404367f9 -> Steam build 3658995 (steam)
09:55:55.135 ach: writer calls BLOCKED (REV2_ACHBLOCK=unset, test console on)
09:55:55.139 console: listening on 127.0.0.1:19876
09:55:55.788 steam: SteamAPI_Init -> 1 in 72 ms
09:55:55.789 coopsave: ISteamRemoteStorage 05B809E0: FileWrite / FileRead / FileDelete / FileExists / GetFileSize wrapped; co-op save none yet, record none
09:55:55.916 CreateDevice asked adapter 0, using 0 (AMD Radeon RX 6650 XT, vendor 0x1002) 1280x720 fmt=21 windowed=1 (was windowed) buffers=1 msaa=0 flags=0x46
09:55:55.990 CreateDevice -> hr=0x00000000
09:55:56.160 first DirectInput8Create (the game's own start-up code is running): .text sample: 13.7% zero bytes, 3.8% 0x8B -> code
09:55:56.160 iat(first DirectInput8Create): 31 of 31 patched import slots intact, 0 changed
09:55:57.738 first Present (the game renders) on thread 16064: .text sample: 13.7% zero bytes, 3.8% 0x8B -> code
09:55:57.738 iat(first Present): 31 of 31 patched import slots intact, 0 changed
09:55:57.738 coop3: logic-thread hook installed at 00c75578 (stub 51770000)
09:55:57.738 menu: settings C:\Users\thyag\AppData\Local\CAPCOM\RESIDENT EVIL REVELATIONS2\rev2_coop.ini: name '' character claire transport steam port 28410; entry on, autoopen 0
09:55:57.738 menu: installed: campaign row ok, hide-call ok, lobby object ok, pause rows ok, pause select ok, popup text ok, own texts ok, pause result ok, episode-end menu ok
09:55:57.814 layout: viewport rect calls redirected: viewport 0 yes, viewport 1 yes
09:55:57.814 layout: GUI transform hook installed at 0xE182A3 (stub 52BF0000)
09:55:57.814 layout: look camera hook installed at 0x4B1790
09:55:58.610 overlay: game material: fonts ok, title face ok, key caps ok, rust frame ok (E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\nativePCNext\arc\DX9NEXT)
09:55:58.620 overlay: tag drawn in the game's own face (sys_eng), 623x128, text 37 px
09:56:16.007 steam: SteamAPI_Shutdown: the co-op session is closed first
09:56:16.009 ExitProcess(0) on thread 8832, caller 011457D2 (exe+d457d2)
```

No crashes, exceptions, or Windows Error Reporting crash events occurred. (Only a routine `RADAR_PRE_LEAK_WOW64` informational event fired at `09:53:35`.)

---

## 4. UDP Console Probe Results (`f1_console_probe.txt`, port `19876`)

All 20 read-only commands returned `rc=0` via `python -I C:\dev\Rev2CoopPlus\tools\r2console.py -p 19876`:

| Command | Response Summary |
| --- | --- |
| `ping` | `pong` |
| `version` | `rev2-coop 0.3.7 pid=20896 exe_ok=1 sha=55ac7d2bd80704c6a8a1fa7bd2371726adbaa01ae0fda056198fb042404367f9` |
| `frames` | `272 frames presented` -> `1223 frames presented` (+2 s later) |
| `window` | `window 002803CC rect 72,29 1296x759 client 1280x720 visible=1 iconic=0 foreground=0 style=14ca0000` |
| `stub` | `.text sample: 13.7% zero bytes, 3.8% 0x8B -> code` |
| `diag` | `threads created 43, long waits 20` |
| `steam` | `2179093 RunCallbacks calls, 1 slow (>=100 ms), longest 301 ms, 315 ms in total` (routine boot callback wait) |
| `pads` | `xinput: hook in place, 44 calls of the game, 0 answered with a connected pad` |
| `dinput` | `keyboard ... GetDeviceState 555 (size 256); mouse ... GetDeviceState 555 (size 20)` |
| `gm` | `GameMan 275ff0b0: flag8f0=0 mode8f4=0 slot0(8f8)=-1 slot1(8fc)=-1` |
| `net status` | `net: no session` |
| `menu status` | `menu: on, hooks 1ff (1..256 all ok), lobby closed, scene 0, menu id 0, common menu 2ab5f080, gate 0, autoopen 0` |
| `net lay` | `layout stock (installed 1, gui hook 1, dirty 0): gui draws 5802, fov ref 1.50 (0 raised of 688 camera calls)` |
| `net pitch` | `pitch: on, stub NOT installed; pose calls 0` (expected before entering gameplay/session) |
| `net w doors` | `doors: sync on, learned 0, ... weapon bench actions not replayed 0` |
| `net w inv` | `inventory of slot -1 (personal 00000000, player 00000000)` (expected at title screen) |
| `net motion` | `motion mirror 1 (set models 1, hold 2, layers ffff)` |
| `help` | full command list returned |
| `quit` | `WM_CLOSE posted` -> `CLEAN_EXIT=True EXIT_CODE=0` |

Note: `r2console.py` uses UDP without handling `WSAECONNRESET` (`WinError 10054`) when the port is closed (observed only when probing `PID 22416` where Steam stripped `REV2_CONSOLE`).

---

## 5. Live Code-Byte Verification (Critical `probe.inc` Safety Finding)

Read directly from decrypted `.text` in `PID 20896`:

1. **`cSmRemodelTableAction::Start` (`0x7FF910`):**
   `53 57 8b d9 e8 f7 00 00 00 8b 43 0c 33 ff 85 c0`
   - `0x7FF910`: `push ebx` (1 B)
   - `0x7FF911`: `push edi` (1 B)
   - `0x7FF912`: `mov ebx, ecx` (2 B)
   - `0x7FF914`: `call 0x7FFA10` (`e8 f7 00 00 00`, 5 B relative call)
   - `0x7FF919`: `mov eax, [ebx+0x0c]; xor edi, edi; test eax, eax` (`8b 43 0c 33 ff 85 c0`, 7 B, zero branches)
   - **Critical safety warning:** `native/probe.inc:102` copies the stolen bytes verbatim into a `VirtualAlloc` trampoline without relocating relative `E8` calls and only checks `cur[0] == 0xE8` (`probe.inc:79`). Do NOT run `net w probe 7ff910 9`. Probe at **`0x7FF919` with `N=7`** instead (`net w probe 7ff919 7 20 stack` -- note `probe.inc:14,55` supports dumping `ecx`/`args[0..5]`, not `ebx`, so `0x7FF919` safely logs `ret`/call sites and `ecx`/`edx` without crashing).

2. **`pitch.inc` hook target (`0x718610`, `FUN_007153A0`):**
   `8b 84 24 50 01 00 00 f3 0f 11 88 38 08 00 00 f3`
   - `0x718610`: `mov eax, [esp+0x150]` (7 B) -- exact match to `pitch.inc`'s 7 stolen bytes.
   - `0x718617`: `movss [eax+0x838], xmm1` (8 B) -- exact match to aim camera `+0x838`.

---

## 6. Measured vs. Deferred (Requires Human Input / Gameplay Entry)

Confirmed live without human gameplay input:
- Full proxy load order, SHA-256 gate (build `3658995`), achievement write blocking, `coopsave` wrapping.
- `DirectInput8Create` `.text` decryption check (`13.7%` zero, `3.8%` `0x8B`), `31/31` IAT slots intact.
- `CreateDevice` (DX9 windowed `1280x720`, `hr=0x0`), `first Present`, smooth rendering (`1223` frames).
- `coop3` logic-thread hook, `menu` hooks (`1ff`, all 9 ok), `splitlay` hooks (`REV2_LAYPROBE=1`), `overlay` game materials.
- UDP console responsiveness (`20/20` commands `rc=0`), clean shutdown (`WM_CLOSE` -> `ExitProcess(0)`).
- Decrypted prologue bytes at `0x7FF910` and `0x718610` and the `probe.inc` `E8` safety trap at `0x7FF914`.
- `SteamAppId=287290` + `SteamGameId=287290` workaround to keep `REV2_*` env vars without creating `steam_appid.txt`.

Deferred (require a human click to enter Episode 1 / split-screen / safe test save, and were NOT forced against vanilla save):
- Moira flashlight vertical pitch (`+0x798C`, `net pitch`, `net motion dump me/pup`, A/B `net pitch 0|1`).
- `uBioGUISubtitles` draw calls and viewports in side-by-side (`net lay hud 0` + `net lay log 50`, then `net lay hud 1` + `net lay log 50`).
- Weapon bench player lock runtime hit (`net w probe 7ff919 7 20 stack` -- note safe offset `0x7FF919`, NOT `0x7FF910`, and `probe.inc` dumps `ecx`/`args[0..5]`, not `ebx`).
- Pending item IDs `0x0208`, `0x0302`, `0x0501`, `0x0601` via `net w give <hex> 1 put` (use co-op/test save only).
- `net p2guns status` (requires deploying the rebuilt `native/build-p2guns/dinput8.dll` from board `#27` after verifier gate).
- Note: `rerev2.exe` is NOT left running; `steam.exe` (PID `7964`) remains open as before shutdown.

---

## 7. Archived Artifacts

- `C:\dev\Rev2CoopPlus\logs\f1_pre_steam_2916.log` (`1920` B)
- `C:\dev\Rev2CoopPlus\logs\f1_steam_relaunch_26284.log` (`19508` B)
- `C:\dev\Rev2CoopPlus\logs\f1_prev_21676.log` (`20795` B)
- `C:\dev\Rev2CoopPlus\logs\f1_runtime.log` (`25904` B)
- `C:\dev\Rev2CoopPlus\logs\f1_console_probe.txt` (`4292` B)
