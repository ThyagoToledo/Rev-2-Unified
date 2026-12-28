---
tags: [resident-evil, revelations-2, f2, otimizacao, performance, seguranca, safetyhook, rust]
updated: 2026-12-28
author: ThyagoToledo
---

# F2 - Otimizacoes de Infraestrutura e Modernizacao

Indice do roadmap: [[10_projects/Colaborador1/resident-evil-mods/01_plan/revelations2-preparacao-e-roadmap]].

## Objetivo

Aplicar as 6 otimizacoes auditadas no codigo real do `revelations2-coop` v0.3.7 com zero regressao (cada mudanca validada pela suite offline e benchmark simples antes/depois).

## Itens Priorizados

| ID | Alvo | Problema Confirmado | Solucao | Validacao |
| --- | --- | --- | --- | --- |
| **O1** | `proxy.c` (`r2_safe_read`) | Syscall `ReadProcessMemory` em loops de inimigos/frames (`world.inc`, `coop_game.inc`). | **Adiado (consciente):** Zig GNU nao tem MSVC `__try/__except` e cache de `VirtualQuery` pode correr com `VirtualFree`. Manter `ReadProcessMemory` ate eventual modulo MSVC/SEH. | Documentado em `03_context/f0-f2-execucao-e-metricas-2026-12-28.md`. |
| **O2** | `proxy.c` (`r2_log`) | `fopen`/`vfprintf`/`fclose` a cada linha sob `CRITICAL_SECTION`. | Handle `FILE *log_fp` persistente com `fflush` por linha e fechamento em `ExitProcess`. | **Aplicado** — `tests/build.sh` verde. |
| **O3** | `coop_net.c` (L140-229) | `malloc`/`calloc`/`free` por pacote + drop O(n) + `Sleep(1)` (ate ~15,6 ms jitter no Windows). | Free-list pool `qin` (`CN_IN_POOL_MAX = 384`), drop `in_tail` **O(1)** via `prev`, e `timeBeginPeriod(1)` escopado ao `net_thread`. | **Aplicado** — `test_session` 440/0, `test_steam` 168/0, `run_net_tests.py` em execucao. |
| **O4** | `world.inc` (`w_tramp`) | `VirtualAlloc` individual de 4 KB RWX permanente por trampoline de 32 bytes. | Arena unica que eleva para RWX apenas durante o emit e restaura `PAGE_EXECUTE_READ` (RX) ao concluir (sem DEP race nem RWX permanente); **SafetyHook** para hooks novos C++20. | **Aplicado** — build `dinput8.dll` verde. |
| **O5** | `d3d.c` (`save_frame`) | Screenshot F11 grava BMP cru (~8,3 MB em 1080p) sincronamente no `Present`. | Fila + thread de I/O `shot_writer_thread` (com fallback sincrono). | **Aplicado** — build `dinput8.dll` verde. |
| **O6** | `wrec_prio.h` / `world.inc` | Registros fixos de 32 bytes por inimigo mesmo parado/distante (24-28 KB/s em hordas). | Delta encoding (pular inimigo imutavel, refresh `1000 ms`) + prioridade por distancia (< 25 m de P1/P2). | **Aplicado** — `test_wrec_prio` 13/0 (`-Wall -Wextra -Werror`). |

## Nota sobre Rust e Modularidade

- Novos modulos logicos ficam pequenos (< 400 linhas, SRP, testes unitarios proprios).
- **Nao** reescrever `coop_session.c` / `world.inc` em Rust neste estagio (preservar os 45+ testes existentes). Reservar Rust para ferramentas externas de auditoria/empacotamento (e eventual modulo `i686` isolado apenas se houver ganho comprovado).

## Criterio de Saida (Gate F2)

Suite offline 100% verde + comparativo medido (antes vs depois) de allocs/jitter/log/banda salvo em `03_context/`.

