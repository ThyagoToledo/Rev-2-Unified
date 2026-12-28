---
tags: [resident-evil, revelations-2, f6, qa, review, release]
updated: 2026-12-28
author: ThyagoToledo
---

# F6 - QA Final, Revisao Multi-Agente e Release

Indice do roadmap: [[10_projects/Colaborador1/resident-evil-mods/01_plan/revelations2-preparacao-e-roadmap]].

## Objetivo

Homologar o `Rev-2-Unified` em rede real, passar pela revisao rigorosa de engenharia (`clean-code-ai-engine` + `code-review-orchestrator`) e empacotar uma release `.zip` limpa e reproduzivel.

## Checklist de Homologacao

- [ ] Playthrough completo (humano) do Ep 1 (Claire/Moira e Barry/Natalia) em rede real com `p2_guns=1`, `loot_mode=equal`, bancada P2 e `enemy_hp_mult`.
- [ ] Teste de transicao Campanha -> Raid Mode (auto-desativacao e integridade de `DATA0.DAT`).
- [ ] Teste de convivencia com `FusionFix` (`winmm.dll`).
- [ ] Suite completa offline verde (`tests/build.sh`, `run_net_tests.py`, `test_installer.ps1`).
- [ ] Auditoria de codigo (`inspect_diff_metrics.py` + subagentes Clean Code, Arquitetura, Seguranca, Testes).
- [ ] Empacotar `.zip` limpa (sem executaveis nem assets da Capcom; manter `LICENSE` MIT, `ENET-LICENSE.txt`, guia de instalacao/desinstalacao, hashes SHA-256 e aviso `buildid 3658995`).

