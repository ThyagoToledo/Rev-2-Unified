---
tags: [resident-evil, revelations-2, f5, bugs, issue4, splitscreen, fusionfix, rejoin]
updated: 2026-12-28
author: ThyagoToledo
---

# F5 - Bugs Abertos do v0.3.7 e Polimento PC

Indice do roadmap: [[10_projects/Colaborador1/resident-evil-mods/01_plan/revelations2-preparacao-e-roadmap]].

## Objetivo

Corrigir pendencias conhecidas do `revelations2-coop` v0.3.7 e polir a experiencia PC/split-screen/rede.

## Escopo

- **Issue #4:** reproduzir e corrigir vidro de janela quebrando so em 1 PC, crashes em portas/gavetas/documentos e *sliding walk*.
- **Episodios 2-4 e extras:** validar e corrigir transicao `201 -> 203` (Ep 2), lutas de Barry Ep 2-4 e Claire Ep 3-4, portao do Ryan em *The Struggle* (`610`), stealth de *Little Miss*, chefes finais Ep 4 (`453`/`454`) e Continue em Ep 3 / fim de metade.
- **Cutscene pos-load:** pausar relogio da camera do diretor durante o hold do `scene gate` (eliminar drift de ate 6,6 s).
- **Poses do `pmot.inc`:** adicionar pose carregando caixa, escadas e escalada.
- **Rejoin em partida ativa:** testar e avaliar promover `REV2_REJOIN=1` para padrao seguro.
- **Split-screen side-by-side:** centralizar legendas (`uBioGUISubtitles`), corrigir vazamento 3D do inventario e validar convivencia com `FusionFix` (`winmm.dll`) em 16:9 e ultrawide.
- **QoL extra:** ping/marcador simples no mundo + teste real de **Steam Relay** entre duas redes distintas.

## Criterio de Saida (Gate F5)

Cada item corrigido possui teste de modelo/regressao ou registro de verificacao ao vivo em `03_context/` (sem marcar item nao reproduzido como corrigido).

