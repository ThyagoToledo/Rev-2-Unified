---
tags: [resident-evil, revelations-2, f4, bancada, equal-loot, municao, balanceamento]
updated: 2026-12-28
author: ThyagoToledo
---

# F4 - Bancada P2, Equal Loot, Mochila e Balanceamento

Indice do roadmap: [[10_projects/Colaborador1/resident-evil-mods/01_plan/revelations2-preparacao-e-roadmap]].

## Objetivo

Resolver os detalhes minimos que fazem o co-op parecer nativo da Capcom: acesso completo a bancada de armas para P2, loot justo sem disputa, espaco de mochila suficiente e dificuldade balanceada para dois atiradores.

## Subfases

- **F4A — Bancada de Armas (`uSmRemodelTable`) para P2:**
  - Remover restricao de abertura para P2 (com `p2_guns=1`) sem reintroduzir o crash `AV exe+2fcdb0` (v0.3.6).
  - Lock/exclusao mutua simples no host ("bancada ocupada pelo parceiro") para impedir race condition e duplicacao de pecas.
  - Sincronizar Custom Parts instaladas (dano, cadencia, recarga, capacidade, stun, critical, burst) entre os dois PCs para que `MHIT` e pente coincidam.
  - Permitir que P2 mexa no inventario/bancada sem pausar P1.
- **F4B — `loot_mode=equal|shared` (Equal Loot):**
  - Em `equal`: caixas de **municao**, **ervas** e **pecas (`Parts Boxes`)** somem **apenas para quem pegou** (nao disparar consumo global no `PICKUP 0x123`).
  - Itens-chave e arquivos continuam unicos e compartilhados.
  - Em `shared`: fallback classico com `ammo_mult` (`1.0` / `1.5` / `2.0`).
- **F4C — Mochila e Progressao de Armas:**
  - Elevar limite de empilhamento (`+0x10`) em municao ou redirecionar excedente ao bau.
  - Ao encontrar arma nova (ex.: `M147S`, `AK-7`, `M1891/30`, `Model 329`), liberar equivalente para P2 no bau da bancada.
  - Definir regra explicita de troca/passagem de armas via inventario (hoje `story.inc:322` nunca remove armas pelo espelho).
- **F4D — Balanceamento e Recursos Descartados Aprovados:**
  - `enemy_hp_mult` (`1.0` / `1.3` / `1.5`) opcional no menu "Co-op settings".
  - Integrar somente itens descartados/nao utilizados validados e aprovados na F1 (zero redistribuicao de assets da Capcom).

## Criterio de Saida (Gate F4)

1. Testes de logica puros para lock da bancada, *Equal Loot* e multiplicadores verdes.
2. P1 e P2 equipam, melhoram e testam armas na mesma bancada sem crash nem duplicacao.
3. Ambos os jogadores coletam a mesma caixa de municao/erva/peca em `loot_mode=equal`.

