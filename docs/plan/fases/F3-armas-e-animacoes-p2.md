---
tags: [resident-evil, revelations-2, f3, armas, moira, natalia, lmt, animacoes, lanterna]
updated: 2026-12-28
author: ThyagoToledo
---

# F3 - Armas de Fogo, Animacoes `.lmt` Oficiais e Lanterna para P2

Indice do roadmap: [[10_projects/Colaborador1/resident-evil-mods/01_plan/revelations2-preparacao-e-roadmap]].

## Objetivo

Liberar uso real de armas de fogo para **Moira** e **Natalia** na campanha (`p2_guns=0|1`), reaproveitando as **animacoes oficiais da Capcom** (Raid Mode e *The Struggle*) para mira, disparo e recarga sem bugs visuais, preservando integralmente suas habilidades de suporte e sincronizando tudo no online.

## Modulos Novos (Clean Code, < 400 linhas cada)

- `native/p2guns_logic.h` — regras puras (tabela de armas permitidas por personagem/modo, alternancia slot 1..3 vs suporte slot 4, validacao de estado).
- `tests/test_p2guns.c` — testes unitarios C (incluindo modelo negativo que garante que `p2_guns=0` mantem comportamento v0.3.7).
- `native/p2guns.inc` — hooks/integracao com `FUN_00710360`, `PutItem`, `.lmt` loader (`FUN_00D422C0`), e `rev2_coop.ini` / pagina "Co-op settings".

## Subfases

- **F3A — Moira (`uPl2300/2310/2340/2350`):**
  - Liberar slots `1..3` e equipar pistola secundaria (`MPM` / `P10`) no Ep 1.
  - Carregar banco `.lmt` oficial de arma (Raid Mode / *The Struggle*) em memoria via `FUN_00D422C0` sem remover lanterna nem pe-de-cabra.
  - Atalho rapido/D-Pad entre armas e suporte (`slot 4`).
- **F3B — Natalia (`uPl2400/2450/2490`):**
  - Comecar com armas compactas (`MPM`, `P10`, `MP-AB50`) para evitar clipping pela estatura.
  - Ajustar hardpoint de mao e offset de camera; deixar armas longas como opcao "modo completo".
  - Preservar visao de pontos fracos/itens, tijolo e passagem em frestas.
- **F3C — Recarga, VFX e Espelho Online:**
  - Conferir alinhamento de mao, pente na recarga, recuo e muzzle flash em ambos os PCs.
  - Confirmar IDs de acao de mira/tiro/recarga na mascara de `coop_game.inc` / `pmot.inc`.
  - Confirmar dano via `MHIT` (`0x130`), municao via `INVMIRROR` (`0x131`-`0x133`) e kill credit no `ach.inc`.
- **F3D — Pitch da Lanterna da Moira:**
  - Estender `pitch.inc` para sincronizar o angulo vertical da lanterna (gap declarado no v0.3.7).

## Criterio de Saida (Gate F3)

1. `test_p2guns.c` e suite completa verdes.
2. Moira e Natalia miram, atiram, recarregam e matam inimigos no Ep 1 sem T-pose, clipping grave ou soft-lock de puzzle.
3. Dano, municao, kill credit e animacao sincronizam corretamente em 2 clientes.

