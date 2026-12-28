---
tags: [resident-evil, revelations-2, f1, auditoria, assets, lmt, runtime, x32dbg]
updated: 2026-12-28
author: ThyagoToledo
---

# F1 - Auditoria de Assets, `.lmt`, Conteudo Nao Utilizado e Runtime

Indice do roadmap: [[10_projects/Colaborador1/resident-evil-mods/01_plan/revelations2-preparacao-e-roadmap]].

## Objetivo

Mapear com evidencia real (sem suposicoes) os arquivos do jogo e as rotinas em memoria que controlam armas, recarga, bancada, mochila e conteudo descartado/exclusivo do Raid Mode.

## Restricao de Seguranca (`SteamStub`)

A secao `.text` de `rerev2.exe` no disco e criptografada pelo SteamStub e descriptografada pelo proprio stub na inicializacao. Nao removemos DRM em disco; toda inspecao de codigo e feita em memoria na propria copia licenciada (`x32dbg`, `probe.inc`, `r2console.py`, `classes.c`).

## Frentes de Auditoria

### 1.1 Ferramenta CLI de Inventario (candidata ideal para **Rust**)
- Criar utilitario read-only em `C:\dev\Rev-2-Unified\tools\rev2_audit\` (Rust ou Python conforme rapidez) para listar sem modificar `nativePCNext\`:
  - todos os **75 `uWp*.arc`** (tamanho, ID, referencia em `WeaponPartsTable` e `TableData`);
  - arquivos `uPl2300/2310/2340/2350` (**Moira**), `uPl2400/2450/2490` (**Natalia**) e `uPlRaidCommon.arc`;
  - candidatos a conteudo descartado/teste: `em9999_local.tbl`, `sm1846\laserSightTest.sdl`, `s0001..s0007`, `s0060..s0062`, `s0071`, `em_cmn_soldier_death.xsew`, `damage_check.gdm`.
- Gerar relatorio em `03_context/` separando: `em uso na campanha`, `exclusivo Raid Mode`, `teste/debug`, `inutilizado/candidato`.

### 1.2 Engenharia Reversa Runtime (Armas P2, Bancada e Lanterna)
- [ ] Mapear onde a campanha bloqueia **Moira** e **Natalia** de receber/equipar armas (`FUN_00710360`, `PutItem 0x6ECE30`, `uGUIInventoryCampaign`, `AddWeaponToPlayer 0x874DE0`, flags de personagem em `player+0x7900..`).
- [ ] Confirmar qual banco `.lmt` de arma Moira usa no **Raid Mode** e em ***The Struggle*** e qual Natalia usa no **Raid Mode** (comparar com `pmot.inc` / `FUN_00D422C0`).
- [ ] Confirmar como `cSmRemodelTableAction` (`0x7FF910`, bancada de armas) verifica o jogador e armazena Custom Parts (`+0x18`, `0x601`/`0x602`) e armas guardadas no bau.
- [ ] Localizar o caminho de pose/angulo da **lanterna da Moira** (gap aberto do `pitch.inc`).
- [ ] Confirmar offset de `max_stack` (`+0x10`) e comportamento quando a mochila (`0..19`) enche.

## Criterio de Saida (Gate F1)

Relatorio em `03_context/` com todos os enderecos/IDs verificados em memoria e tabela clara de candidatos descartados aprovados/rejeitados para F3/F4.

