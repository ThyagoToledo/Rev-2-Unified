---
tags: [resident-evil, revelations-2, f0, f2, f3, metricas, testes, otimizacao]
updated: 2026-12-28
author: ThyagoToledo
---

# Execucao F0, F2 e Inicio de F3 (Evidencias Reais)

Data: 2026-12-28.
Workspace fora do OneDrive: `C:\dev\Rev-2-Unified\`.

---

## 1. F0 - Toolchain Instalada e Baseline Verde

| Ferramenta | Versao | Evidencia |
| --- | --- | --- |
| Eclipse Temurin JDK 25 | `25.0.5.1` | `openjdk version "25.0.5.1" 2026-11-17 LTS` |
| Ghidra | `12.2` | `C:\tools\Ghidra\ghidra_12.2_PUBLIC` (SHA-256 `2C2CD776DB3C1F6A097BA418922378AC3649CADD5E844A6F5F088AE628A7BE67`) |
| Zig | `0.16.0` | SHA-256 verificado `68659eb5f1e4eb1437a722f1dd889c5a322c9954607f5edcf337bc3684a75a7e` |
| ENet | `v1.3.18` | `C:\dev\tools\enet\enet-1.3.18` |
| x64dbg / x32dbg | `2026.05.27` | Instalado via `winget` com hash verificado |
| Backups de save | `config.ini` e `DATA0.DAT` | `C:\dev\backups\rev2-save-2026-12-28\` e `C:\dev\backups\rev2-steam-287290-<STEAM_USER_ID>-2026-12-28\` |

### Compilacao da Baseline (`revelations2-coop` v0.3.7)
- `C:\dev\Rev-2-Unified\native\build\dinput8.dll`: `1,185,792` bytes, `x86 (32-bit)`, SHA-256 `0C582CE3E94291C010603FF7294F15A0E5749C0E1E5BA9BBCFBCA0C`, `exit 0` (5 warnings pre-existentes).

### Testes Offline da Baseline
- `tests/build.sh`: **`exit code 0`**, todos os testes + modelos negativos aprovados:
  - `test_session` 440/0, `test_steam` 168/0, `test_wrec` 2545/0, `test_coopsave` 800/0, `test_lang` 3299/0, `test_resil` 943/0, `test_pausepanel` 248/0, `test_pmot` 227/0, `test_combat4` 172/0, `test_lobbymust` 133/0, `test_pad` 126/0, `test_scene` 121/0, `test_bomb` 68/0, `test_pgate` 40/0, `test_gate_exe` 34/0, `test_layout` 32/0, `test_pickup` 27/0, `test_gate` 26/0, `test_crashlog` 25/0, `test_chain` 19/19, `ual_test` 22/22, `test_raise2` 18/0, `test_gametex` 7/0, `overlay_preview --reset-cycle` ok (GDI 1 -> 1), `overlay_preview --banner-fit` 672/0.
- `tests/run_net_tests.py` (apos liberacao do Windows Firewall para `coop_bot.exe`): **`RESULT: all passed` (`exit code 0`)**:
  - `clean`: RTT `6 ms`, erro max `0.07`, media `0.041`/`0.047`, 0 gap/dup/old.
  - `lan`: RTT `15 ms`, erro max `0.07`, media `0.046`/`0.041`.
  - `wan`: RTT `102 ms`, erro max `0.92`/`1.28`, media `0.068`/`0.087`.
  - `loss15`: RTT `75`/`76 ms`, erro max `18.89`/`0.85`, media `0.351`/`0.065`.
  - `harsh`: RTT `205`/`204 ms`, erro max `3.81`/`2.81`, media `0.233`/`0.161`.
  - `build-gate OK`, `tag-ok OK`, `downed OK`, `bot-ctl OK`.

---

## 2. F2 - Otimizacoes Aplicadas em `C:\dev\Rev-2-Unified\native\`

| ID | Arquivo | Mudanca Real Aplicada | Status |
| --- | --- | --- | --- |
| **O1** | `proxy.c` (`r2_safe_read`) | **Adiado por seguranca:** Zig (`x86-windows-gnu`) nao suporta MSVC `__try/__except`, e cachear `VirtualQuery` pode correr com `VirtualFree` em outra thread. Mantido `ReadProcessMemory` ate eventual modulo MSVC/SEH ou fast-path restrito a `.text`/`.rdata`. | Adiado (consciente) |
| **O2** | `proxy.c` (`r2_log`, `r2_log_close`) | Handle `FILE *log_fp` persistente entre linhas (sem `fopen`/`fclose` por linha), mantendo `fflush` em cada linha e fechamento limpo em `ExitProcess`. | Implementado e compilado |
| **O3** | `coop_net.c` | Free-list pool `qin` (`CN_IN_POOL_MAX = 384`, zero `calloc`/`free` em trafego normal), atualizacao de `in_tail` em **O(1)** via `prev`, e `timeBeginPeriod(1)`/`timeEndPeriod(1)` escopado ao `net_thread`. | Implementado e compilado (`test_session` 440/0) |
| **O4** | `world.inc` (`w_tramp`) | Arena unica de 4 KB para trampolines de 32 bytes (mantem execute durante emit para evitar DEP fault em threads concorrentes, e sela em `PAGE_EXECUTE_READ` (RX) apos emit — zero paginas RWX permanentes). | Implementado e compilado |
| **O5** | `d3d.c` (`save_frame`) | Gravacao assincrona de screenshots F11 em `shot_writer_thread` (com fallback sincrono se `CreateThread` falhar). | Implementado e compilado |
| **O6** | `wrec_prio.h` / `world.inc` | Delta encoding (ignora jitter < 4 unidades e inimigos distantes imutaveis) + prioridade total (< 25 m de P1/P2 = 15 Hz) + refresh periodico de `1000 ms` (bem abaixo do timeout orphan de 10 s). | Implementado e testado (`test_wrec_prio` 13/0, `-Wall -Wextra -Werror`) |

### Comparativo Real `run_net_tests.py` (Baseline vs Pos-O3)

| Perfil | Metrica | Baseline | Pos-O3 |
| --- | --- | --- | --- |
| Total | Duracao | `3m05s` | **`2m46s`** (`-19 s`) |
| `clean` | RTT | `6 ms` | `6 ms` (erro max `0.07`) |
| `lan` | RTT | `15 ms` | **`14 ms`** |
| `wan` | RTT / erro max | `102 ms` / `0.92` & `1.28` | **`100 ms`** / **`0.29` & `0.74`** |
| `loss15` | Veredito | OK | OK |
| `harsh` | Veredito | OK | OK |

Build `dinput8.dll` apos **O2 + O3 + O4 + O5 + O6 + config/Equal Loot**:
- **`1,185,792` bytes** (`x86 32-bit`)
- SHA-256: `F81D2E7BD7A6A0368931A31945F7054E591F359363F3549B3BDE36F1E97A7085`
- Zero warnings novos.

---

## 3. F3/F4 - Modulo `p2guns_logic.h`, Config `rev2_coop.ini` e Hook Equal Loot

Criado e integrado sem quebrar o comportamento padrao (defaults `0`/`0`/`100`/`100`):
- `C:\dev\Rev-2-Unified\native\p2guns_logic.h` — politica de armas por personagem (`OFF`, `COMPACT` para Natalia / completo para Moira, `FULL`), preservacao do `slot 4` de suporte, classificador conservador `p2g_classify_item` (desconhecidos caem em `P2G_PICK_KEY` compartilhado ate confirmacao em runtime), *Equal Loot*, `ammo_mult`, `enemy_hp_mult`, limite de stack e lock de exclusao mutua da bancada (`P2G_BENCH_TIMEOUT_MS = 120000`).
- `C:\dev\Rev-2-Unified\tests\test_p2guns.c` — **`p2guns: 60 checks, 0 failed` (`-Wall -Wextra -Werror`)**.
- `C:\dev\Rev-2-Unified\native\menu.h` / `menu.c` — chaves persistentes em `rev2_coop.ini`: `p2_guns`, `loot_mode`, `ammo_mult`, `enemy_hp_mult`.
- `C:\dev\Rev-2-Unified\native\world.inc` — `EV_W_PICKUP` respeita `p2g_pickup_consumes_remote(menu_loot_mode(), p2g_classify_item(item))`.

Proximo passo pratico (requer execucao real do jogo em teste local controlado):
- Testar `dinput8.dll` em **copia local / sessao controlada do Episodio 1** com `REV2_CONSOLE` / `r2console.py` e `x32dbg` para:
  1. mapear os bytes exatos de classe de municao, ervas e `Parts Boxes` no `p2g_classify_item`;
  2. localizar o bloqueio de arma da Moira (`uPl2300/2310`) e Natalia (`uPl2400`) e testar carregamento do `.lmt` de Raid Mode (`FUN_00D422C0`);
  3. validar `cSmRemodelTableAction` (`0x7FF910`, bancada) para P2 e o pitch da lanterna da Moira.

