---
tags: [resident-evil, revelations-2, plano, roadmap, f1, f3, f4, f5, f6, rollback, qa]
updated: 2026-12-28
author: ThyagoToledo
status: ativo
---

# Plano Refinado Pos-F2: Rev-2-Unified (2026-12-28)

Especificacao canonica: [[10_projects/Colaborador1/resident-evil-mods/00_spec/revelations2-coop-plus-spec]].
Roadmap mestre: [[10_projects/Colaborador1/resident-evil-mods/01_plan/revelations2-preparacao-e-roadmap]].
Evidencias F0/F2: [[10_projects/Colaborador1/resident-evil-mods/03_context/f0-f2-execucao-e-metricas-2026-12-28]].
Auditoria estatica F1 parcial: [[10_projects/Colaborador1/resident-evil-mods/03_context/f1-auditoria-assets-e-lmt-2026-12-28]].

---

## 1. Estado Real de Partida (Baseline Pos-F2)

### 1.1 Concluido e Verificado

- **F0 (Ambiente e Baseline):** toolchain instalada fora do OneDrive (`C:\dev\Rev-2-Unified\`, `C:\dev\tools\zig\zig-x86_64-windows-0.16.0`, `C:\dev\tools\enet\enet-1.3.18`, Ghidra `12.2` com JDK `25.0.5.1`, `x64dbg/x32dbg 2026.05.27`), backups de save em `C:\dev\backups\rev2-save-2026-12-28\` e `C:\dev\backups\rev2-steam-287290-<STEAM_USER_ID>-2026-12-28\`. Baseline v0.3.7 compilada (`1,185,792` B, digest registrado em `03_context/f0-f2-execucao-e-metricas-2026-12-28.md` como `0C582CE3E94291C010603FF7294F15A0E5749C0E1E5BA9BBCFBCA0C` -- recomputar SHA-256 completo de 64 hex se arquivar artefato de referencia). `tests/build.sh` e `run_net_tests.py` verdes.
- **F2 (Otimizacoes O2-O6):** aplicadas em `proxy.c` (O2 `log_fp` persistente), `coop_net.c` (O3 pool free-list `qin` `CN_IN_POOL_MAX=384`, `in_tail` O(1), `timeBeginPeriod(1)`), `world.inc` (O4 arena RX unica para trampolines de 32 B; O6 delta/prioridade de inimigos via `wrec_prio.h`), `d3d.c` (O5 screenshot assincrono). **O1 (`r2_safe_read`) conscientemente adiado** (Zig GNU nao tem MSVC `__try/__except` e cachear `VirtualQuery` cria corrida com `VirtualFree`).
- **Build atual pos-F2 + base F3/F4:** `C:\dev\Rev-2-Unified\native\build\dinput8.dll` (`1,185,792` B, x86 32-bit, SHA-256 `F81D2E7BD7A6A0368931A31945F7054E591F359363F3549B3BDE36F1E97A7085`). `run_net_tests.py`: `3m05s -> 2m46s`, `wan` RTT `102 -> 100 ms`, erro max `0.92/1.28 -> 0.29/0.74`.
- **Fundacao F3/F4 ja no codigo (defaults seguros `0/0/100/100`):** `native/p2guns_logic.h` (204 linhas), `tests/test_p2guns.c` (`60/0`), chaves em `native/menu.h`/`menu.c` (`p2_guns`, `loot_mode`, `ammo_mult`, `enemy_hp_mult`), gate de `EV_W_PICKUP` em `native/world.inc`.
- **F1 estatico parcial:** `tools/audit_assets.py` e `docs/asset_audit.json` gerados. **Achado critico:** Moira possui `pl2300AcA.lmt` (`238,664` B) e `pl2300KPK.lmt` (`67,032` B) soltos, mas **`pl2400AcA.lmt` da Natalia nao esta solto** em `soft\chara\pl\pl2400\motsoft\`.

### 1.2 Gate Offline do Swarm (Concluido e Aprovado por `verifier`)

| Agente | Entregavel aprovado | Evidencia verificada |
| --- | --- | --- |
| `auditor-assets` | `C:\dev\Rev-2-Unified\docs\f1_item_weapon_report.md` (165 linhas) e `tools/inspect_rev2_tables.py` (212 linhas) | `key_item.key` `5932/5932`, `inventory.ivt` `7353/7353` (167 itens + 7 receitas), `.mwp` `2248/2248`, `WeaponPartsTable.lvt` `4436/4436` (32 campanha + 78 tier99). `pl2100=Barry`, `pl2200=Claire`, `pl2300=Moira` (30 slots AcA vs 18 de Claire), `pl2400=Natalia` (AcA ausente). **`0x08xx` sao materiais de crafting**, nao files (`story.inc:81`). |
| `p2guns-core` | `native/p2guns_logic.h` (394 linhas), `native/p2guns.inc` (163 linhas, autocontido), `tests/test_p2guns.c` (316 linhas) | `p2guns: 254 checks, 0 failed` (`-Wall -Wextra -Werror`, x86/x64); defaults `0/0/100/100`; `0x02xx` exc. `0x0208` -> AMMO, `0x03xx` exc. `0x0302` -> HERB, resto compartilhado. |
| `split-net-coder` | `tests/bench_coop_net.c` (370 linhas); `native/layout_logic.h` intacto (125 linhas) | `bench_coop_net: 36 checks, 0 failed` (`sim-mixed` `live_peak=756 > pool_cap=384`, `110000 = 108464 + 1536`, `warm_avg=4.50ms`, `best=219 ns/pkt`). Bug de legenda requer telemetria ao vivo (`REV2_LAYPROBE=1`). |
| `verifier` | Bateria completa offline | `dinput8.dll` (`1,185,792` B, SHA-256 `3DEFDCF0436E2128DFF03A5EACE21EB697CF07CAAE6DBF1050426898780F614A`), `tests/build.sh` exit 0, `test_wrec_prio` 13/0, `run_net_tests.py` `RESULT: all passed`. |

---

## 2. Grafo de Dependencias Pos-F2

```mermaid
flowchart TD
    SW["Swarm Offline Atual (auditor-assets, p2guns-core, split-net-coder, verifier)"]
    F1R["F1 Runtime (Deploy controlado + x32dbg / r2console.py)"]
    F3["F3 Armas P2, .lmt Oficial e Pitch da Lanterna"]
    F4["F4 Bancada P2, Equal Loot Exato, Stack e Balanceamento"]
    F5A["F5A Issue #4, Ep 2-4, Ryan 610, Little Miss, Chefes 453/454"]
    F5B["F5B Cutscene Clock, Poses pmot.inc e Rejoin"]
    F5C["F5C Split-screen Legenda/3D, FusionFix e Steam Relay"]
    F6["F6 QA Humano Completo, Revisao Multi-Agente e Release ZIP"]

    SW --> F1R
    F1R -->|"enderecos bloqueio arma, .lmt, pitch lanterna"| F3
    F1R -->|"cSmRemodelTableAction, bytes classe item, +0x10"| F4
    F3 -->|"P2 com armas funcional"| F4
    F3 -->|"smoke de rede + animacoes"| F5B
    SW -->|"bench_coop_net + layout_logic"| F5C
    F1R -->|"sessao controlada ativa"| F5A
    F4 --> F6
    F5A --> F6
    F5B --> F6
    F5C --> F6
```

**Regras de ordenacao:**
1. Nenhum hook em `coop_game.inc` / `world.inc` / `pitch.inc` / `door.inc` que altere comportamento padrao entra sem o mapeamento real de **F1 runtime**.
2. **F3** e pre-requisito funcional de **F4A** (bancada P2) e **F4C** (progressao de armas equivalentes). **F4B** (Equal Loot exato) depende apenas dos IDs confirmados em `auditor-assets` + F1 runtime, podendo rodar em paralelo com F3C/F3D.
3. **F5C** (split-screen/FusionFix/Steam Relay) pode iniciar logo apos o gate offline do swarm, sem bloquear F3/F4.
4. **F6** so abre com F3, F4 e os itens criticos de F5 fechados e com `R2_VERSION` alinhado em `native/r2.h`.

---

## 3. Detalhamento Acionavel por Fase

### 3.1 F1 Runtime -- Deploy Controlado e Mapeamento Dinamico

**Objetivo:** coletar em memoria (sem remover `SteamStub` em disco) todos os enderecos, flags e IDs que destravam F3 e F4 com evidencia de execucao real.

**Pre-requisitos:**
- Gate do swarm offline aprovado pelo `verifier` (DLL limpa + `f1_item_weapon_report.md` lido).
- Backup confirmado de saves (`C:\dev\backups\rev2-save-2026-12-28\` e `rev2-steam-287290-<STEAM_USER_ID>-2026-12-28\`).
- Verificar previamente se existe `dinput8.dll` de terceiros (ex.: FusionFix) na pasta Steam antes do deploy.

**Alvos e arquivos:**
- Deploy controlado (somente sob autorizacao explicita do usuario): `C:\dev\Rev-2-Unified\native\build\dinput8.dll` -> `E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\dinput8.dll` (salvando eventual `dinput8.dll` anterior em `coop-backup\`).
- Ferramentas read-only/probe: `C:\dev\Rev-2-Unified\tools\r2console.py` (`REV2_CONSOLE=28200`), `x32dbg` (`2026.05.27`), `native/probe.inc`, `native/classes.c`, `native/trace.c`.
- Registro canonico de saida: `doc\10_projects\Colaborador1\resident-evil-mods\03_context\f1-runtime-mapa-2026-12-28.md` (ou data da execucao).

**Tarefas exatas:**
1. **Validar boot da DLL pos-F2** com `p2_guns=0`, `loot_mode=0`, `ammo_mult=100`, `enemy_hp_mult=100` (garantir `r2_text_decrypted()`, `ping`, `version`, log persistente O2 gravando sem erro, F11 gravando BMP assincrono O5, Raid Mode desligando netcode).
2. **Mapear bloqueios de arma P2 (Moira `uPl2300/2310` e Natalia `uPl2400`):**
   - Testar no console existente `net w equip <hex item> [slot_type 1..3] [slot]` (`native/world.inc:1236`) e observar `FUN_00710360`, `PutItem` (`0x6ECE30`), `AddItem` (`0x6EA6A0`), `FUN_006FB060` (slot na mao), `FUN_006FB270` (indice por slot) e `uGUIInventoryCampaign`.
   - Localizar checagens de personagem/slot (`player+0x7900..`, `player+0x7380`) que impedem P2 de equipar ou disparar armas na campanha.
3. **Mapear bancos `.lmt` de Raid Mode / The Struggle:**
   - Identificar o recurso `.lmt` real anexado no **Raid Mode** para Moira (`uPl2300/2310/2340/2350`) e Natalia (`uPl2400/2450/2490` -- crucial porque `pl2400AcA.lmt` nao esta solto) e em *The Struggle* (Moira).
   - Comparar com `FUN_00D422C0` e `PM_BANK_EVENT = 15u` (`native/pmot_logic.h:24`).
4. **Mapear pose da lanterna da Moira:**
   - Breakpoint/probe em `FUN_007153A0` (`0x718610`) e nos campos de camera/osso da lanterna para identificar o site exato que controla pitch da lanterna (fora de `pitch.inc`).
5. **Mapear bancada (`uSmRemodelTable`):**
   - Alcancar bancada real em Ep 1 e inspecionar `cSmRemodelTableAction` Start (`0x7FF910`), checagem de usuario em `action+0xC`, getter `0x6FCDB0` (leitura de `0x790C`, causa do crash `AV exe+2fcdb0`), armazenamento de Custom Parts em `cPersonalInventory` (`0x157D3F4 + 0x418`, entry `+0x18`, registros `0x601`/`0x602`) e armas guardadas no bau.
6. **Validar IDs de item e stack `+0x10`:**
   - Coletar ao vivo IDs ainda pendentes (`0x0208` e `0x0302` com `stk=1`, `0x0140..0x0142` / `0x0160..0x0161` possiveis arremessaveis extras, `0x0454` ausente no `.ivt`, `0x05xx`/`0x06xx`/`0x09xx..0x11xx` e `Parts Boxes`), confirmando `max_stack` (`+0x10`) e comportamento de overflow da mochila (`0..19`). `0x0201..0x020A` (exc. `0x0208`), `0x0301..0x0305` (exc. `0x0302`) e `0x08xx` (materiais de crafting) ja foram confirmados estaticamente em `docs/f1_item_weapon_report.md`.

**Riscos e mitigacoes:**
- *Crash/hang ao anexar `x32dbg` (anti-debug ou SteamStub inicial):* esperar o menu principal carregar (`r2_text_decrypted()` = 1) antes de anexar; nunca modificar `rerev2.exe` em disco.
- *Corrupcao acidental de save vanilla:* rodar sempre em save co-op isolado (`rev2_coop_save_<n>.dat`) e manter backups de `DATA0.DAT` fora da pasta Steam Cloud.
- *Perda de tempo em `AV exe+2fcdb0`:* manter `OS_REMODEL_OP` ativo ate confirmar via breakpoint exatamente o que `0x7FF910` exige quando o usuario e o jogador local P2.

**Criterios de aceite:**
- DLL pos-F2 carrega e opera normalmente no Ep 1 sem regressao de audio/video/log/screenshot.
- Tabela documentada em `03_context/` contendo: (a) enderecos verificados de bloqueio P2, (b) nomes/ponteiros dos `.lmt` de Moira e Natalia, (c) endereco de pitch da lanterna, (d) mapa de `cSmRemodelTableAction` + Custom Parts, (e) mapa de classes de IDs de item e `+0x10`.

**Rollback:**
- Remover `dinput8.dll` da pasta Steam (e restaurar eventual DLL de `coop-backup\`), mantendo pasta do jogo identica ao vanilla.
- Desativar probes via variaveis de ambiente (nao setar `REV2_CONSOLE`).

**Checklist de entrada / saida:**
- Entrada: `[ ]` Swarm offline verde (`verifier`) | `[ ]` `f1_item_weapon_report.md` revisado | `[ ]` Autorizacao do usuario para deploy controlado na Steam | `[ ]` Backups de save verificados.
- Saida: `[ ]` Boot pos-F2 validado ao vivo | `[ ]` Bloqueios P2 mapeados | `[ ]` `.lmt` Raid Mode/The Struggle mapeados | `[ ]` Pitch lanterna localizado | `[ ]` Bancada `0x7FF910` e `+0x18` mapeados | `[ ]` IDs de item e `+0x10` confirmados em `03_context/`.

---

### 3.2 F3 -- Armas, Animacoes `.lmt` Oficiais e Lanterna P2

**Objetivo:** permitir que Moira (`uPl2300/2310`) e Natalia (`uPl2400`) equipem, mirem, atirem e recarreguem armas com animacoes oficiais limpas (`p2_guns=1` compacto / `2` completo), preservando `slot 4` de suporte e sincronizando o pitch da lanterna da Moira.

**Dependencias:** F1 runtime (enderecos de bloqueio, `.lmt` real de Moira/Natalia, site de pitch da lanterna) + `p2guns-core` (`p2guns_logic.h` e `p2guns.inc`).

**Arquivos-alvo:**
- `C:\dev\Rev-2-Unified\native\p2guns_logic.h` (regras puras e tabela de armas por episodio/modo)
- `C:\dev\Rev-2-Unified\native\p2guns.inc` (hooks de desbloqueio + loader `.lmt` via `FUN_00D422C0` + comando `net p2guns`)
- `C:\dev\Rev-2-Unified\native\coop_game.inc` (include de `p2guns.inc`, mascara de animacao mira/tiro/recarga, dispatch de `net p2guns`)
- `C:\dev\Rev-2-Unified\native\pitch.inc` (extensao para pitch da lanterna da Moira)
- `C:\dev\Rev-2-Unified\native\menu.c` / `native/lobby_text.c` (opcao `p2_guns` em "Co-op settings", 12 idiomas)
- `C:\dev\Rev-2-Unified\tests\test_p2guns.c` e `tests\test_pmot.c`

**Subfases e entregas:**
- **F3A (Integracao Moira):** conectar `p2guns.inc` em `coop_game.inc`, liberar slots `1..3` com `MPM`/`P10` inicial, carregar `.lmt` oficial de Raid Mode/*The Struggle* via `FUN_00D422C0` sem colidir com `PM_BANK_EVENT = 15u`, preservar lanterna/pe-de-cabra via `slot 4` (`FUN_006FB060`) e atalho dedicado/D-Pad.
- **F3B (Integracao Natalia):** liberar `P2G_MODE_COMPACT` primeiro (`MPM`, `P10`, `MP-AB50`) com ajuste de hardpoint de mao e offset de camera pela estatura; armas longas apenas em `P2G_MODE_FULL`. Preservar visao de pontos fracos, tijolo e passagem em frestas.
- **F3C (Recarga, VFX e Sync Online):** conferir alinhamento de mao/coldre, pente na recarga, recuo, muzzle flash, IDs de acao na mascara de `coop_game.inc` / `pmot.inc`, dano via `MHIT (0x130)`, municao via `INVMIRROR (0x131-0x133)` e kill credit em `ach.inc`.
- **F3D (Lanterna Moira):** adicionar hook/copia de pitch da lanterna em `pitch.inc` (mantendo fallback limpo e `REV2_AIMPITCH=0`).

**Riscos e mitigacoes:**
- *T-pose ou falta de `.lmt` de Natalia (`pl2400AcA.lmt` ausente solto):* se o banco nao estiver residente em campanha, carregar do `.arc` oficial em memoria via loader nativo ou documentar override externo via Fluffy Mod Manager (nunca redistribuir assets da Capcom).
- *Colisao de `PM_BANK_EVENT = 15u` com `pmot.inc`:* usar slot/referencia balanceada (`pm_bank_*`, `ADDREF`/`RELEASE`) ou banco distinto confirmado na F1; testar transicao arma <-> alavanca/caixa.
- *Soft-lock de puzzle:* manter invariante `p2g_slot_allowed_for_gun(..., 4) == 0` para Moira/Natalia; regressao automatica em `test_p2guns.c`.
- *Hooks em codigo compartilhado quebrando `p2_guns=0`:* toda interceptacao deve ter clausula de guarda `if (!menu_p2_guns()) return o_fn(...);` e teste de modelo negativo.

**Criterios de aceite:**
- `test_p2guns.c`, `test_pmot.c` e `tests/build.sh` 100% verdes.
- Em 2 clientes no Ep 1: Moira equipa, mira, atira, recarrega e mata inimigo preservando lanterna e pe-de-cabra; Natalia usa armas compactas preservando visao, tijolo e frestas.
- Pitch da lanterna da Moira visivel em ambos os PCs.
- `p2_guns=0` reproduz comportamento v0.3.7 e Raid Mode nao e alterado.

**Rollback:**
- Runtime/usuario: `p2_guns=0` em `rev2_coop.ini` ou `net p2guns mode 0`; `REV2_AIMPITCH=0` para pitch.
- Codigo: reverter include/call-sites em `coop_game.inc` e `pitch.inc`, mantendo `p2guns.inc` desacoplado e DLL anterior `F81D2E7B...` guardada.

**Checklist de entrada / saida:**
- Entrada: `[ ]` F1 runtime concluida | `[ ]` `p2guns_logic.h` + `p2guns.inc` aprovados pelo `verifier` | `[ ]` Decisao de banco `.lmt` para Natalia tomada.
- Saida: `[ ]` F3A Moira validada ao vivo | `[ ]` F3B Natalia compacta validada ao vivo | `[ ]` F3C recarga/VFX/MHIT/kill credit em 2 PCs | `[ ]` F3D pitch lanterna sincronizado | `[ ]` `p2_guns=0` e Raid Mode regressao zero.

---

### 3.3 F4 -- Bancada P2, Equal Loot Exato, Stack e Balanceamento

**Objetivo:** concluir economia co-op e personalizacao de armas para P2 sem duplicacao, sem crash e sem disputa por recursos.

**Dependencias:**
- **F4A (Bancada P2):** F1 runtime (`cSmRemodelTableAction 0x7FF910` + Custom Parts `+0x18`, `0x601`/`0x602`) + F3A/F3B.
- **F4B (Equal Loot exato):** `f1_item_weapon_report.md` + F1 runtime (bytes de classe de municao, erva e `Parts Boxes`).
- **F4C (Stack `+0x10`, bau e troca de armas):** F1 runtime (`+0x10`) + `p2guns_logic.h` (tabela de progressao).
- **F4D (Balanceamento):** `menu.c` + hook de spawn/HP de inimigo em `world.inc`.

**Arquivos-alvo:**
- `C:\dev\Rev-2-Unified\native\p2guns_logic.h` e `native/p2guns.inc` (maquina transacional `LOCK -> SWAP/EQUIP -> COMMIT/ABORT`, progressao de bau, `p2g_classify_item` refinado)
- `C:\dev\Rev-2-Unified\native\objsync_logic.h` e `native/door.inc` (manter `OS_REMODEL_OP` bloqueando replay cego no parceiro, mesmo com bancada P2 liberada localmente)
- `C:\dev\Rev-2-Unified\native\world.inc` (`EV_W_PICKUP`, `ammo_mult`, `enemy_hp_mult`)
- `C:\dev\Rev-2-Unified\native\story.inc` (reavaliar regra explicita de troca de armas frente a `IM_OP_KEEPW` na linha 321 e revisao de `0x08xx` materiais de crafting vs comentario em `item_unique()` na linha 81)
- `C:\dev\Rev-2-Unified\native\menu.c` e `native/lobby_text.c` (`loot_mode`, `ammo_mult`, `enemy_hp_mult` na pagina "Co-op settings", 12 idiomas)
- `C:\dev\Rev-2-Unified\tests\test_p2guns.c`, `tests/test_objsync.c`, `tests/test_pickup.c`

**Tarefas exatas:**
1. **F4A (Bancada P2):** liberar abertura local para P2 (`p2_guns >= 1`) mantendo o guard `OS_REMODEL_OP` (nunca enviar `ChangeAction` cru ao parceiro). Implementar lock host-authoritative (`P2G_BENCH_TIMEOUT_MS = 120000`) com aviso "bancada ocupada pelo parceiro", sincronizar Custom Parts instaladas (`+0x18`, dano/cadencia/recarga/capacidade/stun/crit/burst) para que `MHIT` e pente coincidam nos dois PCs, e confirmar que abrir bancada/inventario por P2 nao pausa P1.
2. **F4B (Equal Loot exato):** substituir fallback conservador de `p2g_classify_item` apenas para IDs provados na F1 (`P2G_PICK_AMMO`, `P2G_PICK_HERB`, `P2G_PICK_PARTS`, `P2G_PICK_THROWABLE`). Desconhecidos continuam em `P2G_PICK_KEY` (consumo compartilhado) para nunca desincronizar progressao.
3. **F4C (Mochila e troca de armas):** aplicar `p2g_effective_stack_limit` no limite `+0x10` (ou envio automatico ao bau se mochila `0..19` encher). Ao desbloquear `M147S`, `AK-7`, `M1891/30`, `Model 329`, disponibilizar equivalente para P2 sem roubar a de P1. Documentar e implementar regra de transferencia/duplicacao controlada de armas (nao remover acidentalmente via `INVMIRROR`).
4. **F4D (Balanceamento e descartados):** ligar `ammo_mult` (`100`/`150`/`200`) e `enemy_hp_mult` (`100`/`130`/`150` apenas no host autoritativo, replicado pela vida enviada em `world.inc`). Avaliar candidatos residuais da F1 (`laserSightTest.sdl`, etc.) apenas se provarem ganho real e estabilidade.

**Riscos e mitigacoes:**
- *Retorno do crash `AV exe+2fcdb0`:* jamais remover `OS_REMODEL_OP` do espelho de portas; bancada abre somente para o operador local valido.
- *Duplicacao ou perda de Custom Parts:* usar exclusivamente a transacao `LOCK -> SWAP/EQUIP -> COMMIT/ABORT` com timeout e liberacao em desconexao/mudanca de area.
- *Desincronizacao de HP em `enemy_hp_mult`:* aplicar multiplicador somente no host na criacao/reset do inimigo e manter `MHIT` autoritativo no host.
- *Soft-lock de item-chave em Equal Loot:* whitelist estrita de itens instanciados; qualquer ID nao catalogado cai em `P2G_PICK_KEY`.

**Criterios de aceite:**
- Testes unitarios verdes para lock concorrente, abort/timeout, `p2g_classify_item` real, `ammo_mult`, `enemy_hp_mult`, stack `+0x10` e `OS_REMODEL_OP`.
- Em 2 PCs: P1 e P2 acessam a mesma bancada alternadamente sem crash nem duplicacao; Custom Parts refletem dano/pente identicos nos dois PCs.
- Em `loot_mode=equal`: ambos coletam a mesma caixa de municao/erva/peca; itens-chave e files somem globalmente.

**Rollback:**
- Runtime/usuario: `loot_mode=0`, `ammo_mult=100`, `enemy_hp_mult=100`, `p2_guns=0`.
- Codigo: desligar hook de bancada/stack/HP por flag individual sem remover F3.

**Checklist de entrada / saida:**
- Entrada: `[ ]` F1 runtime concluida (bancada, IDs, `+0x10`) | `[ ]` F3A/F3B funcionando | `[ ]` Testes offline da maquina transacional verdes (`verifier`).
- Saida: `[ ]` F4A bancada P2 + Custom Parts testados em 2 PCs | `[ ]` F4B Equal Loot exato validado | `[ ]` F4C stack `+0x10` + progressao/troca validados | `[ ]` F4D `ammo_mult` / `enemy_hp_mult` + UI 12 idiomas prontos.

---

### 3.4 F5 -- Bugs Abertos do v0.3.7 e Polimento PC

**Objetivo:** atacar sistematicamente as pendencias listadas no `README.md` v0.3.7 e no vault, registrando apenas o que for efetivamente reproduzido e provado.

**Dependencias:**
- **F5A** depende de F1 runtime (sessao controlada ativa).
- **F5B** depende de F3 (para testar poses e cutscene com P2 equipado) e pode rodar em paralelo com F4.
- **F5C** depende da entrega de `split-net-coder` (`layout_logic.h` + `bench_coop_net.c`) e requer testes manuais com `FusionFix` e 2 redes reais.

**Arquivos-alvo:**
- **F5A (Issue #4 e Ep 2-4):** `native/door.inc`, `native/raise2.inc` (`R2R_SITE = 0x7FD550u`), `native/objsync_logic.h`, `native/story.inc`, `native/scen.inc`, `native/warp_logic.h` (stages `201->203`, `610`, `453`/`454`, `700`/`701`/`711`).
- **F5B (Cutscene, `pmot.inc`, Rejoin):** `native/scene.inc` (`g_sc_hold_on`, `g_sc_gate_on`), `native/scene_logic.h`, `native/pmot.inc` / `native/pmot_logic.h`, `native/coop_game.inc:217` (`REV2_REJOIN`), `native/coop_session.c:566,815`, `native/lobbymust.inc`.
- **F5C (Split-screen, FusionFix, Steam Relay, QoL):** `native/splitlay.inc` (`0x4AE6E8`, `0x4AE732`, `0xE182A3`), `native/layout_logic.h`, `native/kbsplit.inc`, `native/overlay.c`, `native/coop_steam_real.c`, `tests/test_layout.c`, `tests/bench_coop_net.c`.

**Itens e estrategia tecnica:**
1. **F5A -- Issue #4:**
   - Reproduzir com tecla fisica (e com host como 2o personagem) o armario 2p de `raise2.inc`.
   - Coletar logs (`Collect logs.bat`) para tentar reproduzir: vidro quebrando em 1 PC, crashes em portas/gavetas/documentos e *sliding walk*. Corrigir apenas causas raiz provadas.
2. **F5A -- Episodios 2-4 e extras:**
   - Testar transicao real `201 -> 203` (Ep 2, botao no norte apos Pedro), lutas Barry Ep 2-4 e Claire Ep 3-4, portao do Ryan em *The Struggle* (`610`), stealth de *Little Miss* (`700/701/711`), chefes finais Ep 4 (`453`/`454`) e Continue ao fim de metade/Ep 3.
3. **F5B -- Pausa do relogio na 1a cutscene pos-load:**
   - Em `scene.inc`, `g_sc_hold_on` e `g_sc_gate_on` estao desligados (`0`) porque o camera director avanca durante o hold (ate 6.6 s / 137.2 frames). Mapear o tick/step da camera do director e congela-lo enquanto o gate aguarda `SREADY` (com timeout de seguranca).
4. **F5B -- Poses faltantes no `pmot.inc`:**
   - Validar ao vivo `pm_enter_id` para carregar caixa, escadas e escalada; ajustar transicoes de bank 15 se necessario.
5. **F5B -- Rejoin (`REV2_REJOIN=1`):**
   - Executar matriz de reconexao em partida ativa (queda do guest, restart, re-sync de `INVMIRROR` / flags / inimigos / area). Manter `no_rejoin = 1` por padrao ate a matriz passar 100% sem soft-lock ou duplicacao de personagem/itens.
6. **F5C -- Split-screen legenda/3D + FusionFix:**
   - Em `splitlay.inc` (`REV2_LAYPROBE=1` + `net lay log 50`), medir para `uBioGUISubtitles`: `draw WxH` e `vp` de `lay_vp_of(w, h)`, `c[0..3]` antes/depois + globais `0x153C628`/`0x153C62C`, numero de chamadas por frame (1 compartilhada vs 2 por viewport) e viewport/scissor D3D9 ativo em `0xE18040`. So entao corrigir legenda e recorte 3D do inventario sem quebrar `lay_hud_unstretch()`.
   - Testar convivencia real com `FusionFix` (`winmm.dll`) em `16:9` (`1280x720`, `1920x1080`) e `21:9` ultrawide.
7. **F5C -- Steam Relay fora da LAN e QoL:**
   - Testar par Steam real em duas redes distintas (ex.: Wi-Fi + hotspot 4G/5G) validando `ISteamNetworkingMessages002`.
   - Ping/marcador simples no mundo (opcional se sobrar margem sem atrasar F6).

**Riscos e mitigacoes:**
- *Marcar bug nao reproduzido como corrigido:* regra estrita -- cada item exige teste de modelo/regressao ou log ao vivo em `03_context/`.
- *Congelar diretor na cutscene causando deadlock:* timeout duro no gate + tecla de escape/diagnostico (`REV2_SCENE=0`).
- *Rejoin introduzindo estado sujo/corrompido:* manter atras de `REV2_REJOIN=1` ate aprovacao dedicada.
- *Quebrar os 32 checks existentes de `test_layout.c`:* validar cada ajuste de legenda/recorte com testes unitarios + captura visual F11.

**Criterios de aceite:**
- Cada sub-item fechado possui evidencia objetiva (teste automatizado ou log/screenshot ao vivo em `03_context/`).
- Pendencias nao reproduzidas permanecem listadas explicitamente como "nao reproduzido / conhecido" no README de release.

**Rollback:**
- Kill-switches individuais ja existentes: `REV2_RAISE2=0`, `REV2_SCENE=0`, `REV2_PGATE=0`, `REV2_REJOIN=0`, `net lay 0`, `split_layout=0`.
- Reverter patches especificos de F5 isoladamente sem impactar F3/F4.

**Checklist de entrada / saida:**
- Entrada: `[ ]` `bench_coop_net` e analise de `layout_logic.h` entregues | `[ ]` F1 runtime concluida | `[ ]` F3 concluida para F5B.
- Saida: `[ ]` Status real de Issue #4 documentado | `[ ]` Ep 2-4 / `610` / Little Miss / `453`/`454` verificados | `[ ]` Relogio da cutscene pos-load resolvido ou justificado | `[ ]` Poses `pmot.inc` validadas | `[ ]` Decisao formal sobre `REV2_REJOIN` | `[ ]` Split-screen + FusionFix + Steam Relay testados.

---

### 3.5 F6 -- QA Final, Revisao Multi-Agente e Release Limpa

**Objetivo:** homologar `Rev-2-Unified` de ponta a ponta, cumprir a revisao rigorosa de engenharia (`clean-code-ai-engine` + `code-review-orchestrator`) e gerar `.zip` reproduzivel e seguro.

**Dependencias:** F3, F4 e sub-itens planejados de F5 concluidos; `R2_VERSION` atualizado em `native/r2.h` e `docs/release-readme.txt` revisado (sem emojis, creditos MIT + `ThyagoToledo`).

**Arquivos-alvo:**
- `C:\dev\Rev-2-Unified\native\r2.h` (`R2_VERSION`)
- `C:\dev\Rev-2-Unified\docs\release-readme.txt` (aviso `buildid 3658995`, limites reais, instrucoes de rollback)
- `C:\dev\Rev-2-Unified\tools\package.ps1` (atencao: exige `-LogCollector <pasta>` se `tools\log-collector` nao estiver 3 niveis acima de `C:\dev\Rev-2-Unified\`)
- `C:\dev\Rev-2-Unified\tests\test_installer.ps1`, `tests/build.sh`, `tests/run_net_tests.py`

**Etapas exatas:**
1. **Bateria automatizada completa:** `sh native/build.sh`, `sh tests/build.sh` (incluindo modelos negativos), `test_p2guns.exe`, `test_wrec_prio.exe`, `bench_coop_net.exe` (`-Wall -Wextra -Werror`), `python -I tests/run_net_tests.py`, `tests/test_installer.ps1`.
2. **QA humano em rede real:**
   - Playthrough completo do Ep 1 (Claire/Moira e Barry/Natalia) com `p2_guns=1`, `loot_mode=equal`, bancada P2, `ammo_mult`, `enemy_hp_mult`.
   - Teste Campanha -> Raid Mode (auto-desativacao e integridade de `DATA0.DAT`).
   - Teste com `FusionFix` (`winmm.dll`).
   - Teste de instalacao e desinstalacao limpa (`Install Co-op.bat` / `Uninstall Co-op.bat`).
3. **Auditoria de engenharia (`clean-code-ai-engine`):**
   - Verificar tamanho de arquivos novos (< 500 linhas, ideal 150-300), SRP, ausencia de numeros magicos sem constante, comentarios de *porque* apenas, zero warnings novos.
4. **Revisao paralela (`code-review-orchestrator`):**
   - Despachar 4 subagentes independentes sobre o diff completo desde a baseline v0.3.7:
     1. Clean Code e Proveniencia
     2. Arquitetura e Persistencia (saves isolados, locks, `p2guns` vs `objsync`)
     3. Seguranca Zero-Trust (zero segredos, bounds check em pacotes de rede, RX sem RWX permanente, zero redistribuicao de assets Capcom)
     4. Testes e Regressao (cobertura negativa, `run_net_tests`, `test_installer`)
5. **Empacotamento limpo:**
   - Localizar ou fornecer `-LogCollector` antes de rodar `tools\package.ps1 -Version <X.Y.Z>`.
   - Auditar conteudo do `.zip`: somente proxy/scripts/licencas (`dinput8.dll`, `LICENSE.txt`, `ENET-LICENSE.txt`, `README-COOP.txt`, `payload.txt`, `exe-variants.h`), **zero** executaveis/assets da Capcom, **zero** `REV2_*` lab vars setadas por padrao.
   - Gerar e registrar SHA-256 final da DLL e do `.zip` no vault (`03_context/`).

**Riscos e mitigacoes:**
- *`package.ps1` falhar por `tools\log-collector` ausente:* validar caminho antecipadamente ou criar/passar `-LogCollector` antes do release freeze.
- *Desalinhamento entre `R2_VERSION` e `-Version`:* `package.ps1` ja bloqueia sem `-AnyDllVersion`; nunca usar `-AnyDllVersion` em release real.
- *Vazamento de assets da Capcom ou mudancas nao revisadas:* checagem automatica do `payload.txt` + auditoria do subagente Zero-Trust.
- *Regressao de `DATA0.DAT`:* comparar hash do backup pre-QA com save pos-Raid Mode.

**Criterios de aceite:**
- Zero blockers/high findings nos 4 subagentes de `code-review-orchestrator`.
- 100% das suites automatizadas verdes e checklist de QA humano assinado em `03_context/`.
- `.zip` gerado, verificado por `test_installer.ps1`, sem assets proprietarios e com SHA-256 registrado.

**Rollback:**
- Manter artefato da baseline v0.3.7 (`C:\dev\refs\revelations2-coop`) e pacote anterior intactos; desinstalador `Uninstall Co-op.bat` restaura pasta Steam e backup `coop-backup\`.

**Checklist de entrada / saida:**
- Entrada: `[ ]` F3, F4 e escopo decidido de F5 concluidos | `[ ]` `R2_VERSION` e `release-readme.txt` atualizados | `[ ]` Caminho de `log-collector` resolvido.
- Saida: `[ ]` Suites automaticas 100% verdes | `[ ]` Playthrough Ep 1 + Raid Mode + FusionFix aprovados | `[ ]` 4 subagentes `code-review-orchestrator` aprovados | `[ ]` `.zip` limpo auditado com SHA-256 no vault | `[ ]` Documentacao canonica atualizada.

---

## 4. Divisao Clara de Tarefas por Agente

### 4.1 Onda Atual (Swarm Ativo -- Offline)

| Agente | Escopo Exclusivo (Write) | Proibicoes | Criterio de Entrega |
| --- | --- | --- | --- |
| `auditor-assets` | `docs/f1_item_weapon_report.md`, `tools/inspect_rev2_tables.py` | Steam read-only; nao editar `native/` | Fatos vs hipoteses, tabela IDs, contagem `.lmt`, recomendacao residuais |
| `p2guns-core` | `native/p2guns_logic.h`, `native/p2guns.inc`, `tests/test_p2guns.c` | Nao editar `coop_game.inc`, `world.inc`, Steam | Progressao P2, lock transacional bancada, parser `net p2guns`, testes `-Werror` |
| `split-net-coder` | `native/layout_logic.h`, `tests/test_layout.c`, `tests/bench_coop_net.c` | Nao editar `coop_net.c`, `splitlay.inc`, Steam | Bug legenda (ou medicao pendente) + benchmark O3 `CN_IN_POOL_MAX=384` |
| `planner-refiner` | `doc/.../01_plan/plano-refinado-pos-f2-2026-12-28.md` | Nao editar `native/`, `tests/`, Steam | Este plano refinado completo e sem emojis |
| `verifier` | Nenhum arquivo de codigo/plano (somente execucao e reporte) | Nao editar codigo; nao tocar Steam | Revisao critica + build DLL + `tests/build.sh` + `run_net_tests.py` + SHA-256 |

### 4.2 Proximas Ondas (Pos-Gate Offline)

| Papel / Agente | Fases | Responsabilidade Principal | Restricao de Fronteira |
| --- | --- | --- | --- |
| **Operador Humano (ThyagoToledo)** | F1 runtime, F3-F6 | Autorizar deploy controlado na Steam, jogar testes reais (2 PCs, gamepad fisico, Steam Relay, FusionFix, Ep 1 playthrough, Raid Mode) | Unico que executa testes em conta/rede real e aprova instalacao externa |
| **`runtime-re-agent`** | F1 runtime | Dirigir `r2console.py` / `x32dbg` (read-only/probe), catalogar enderecos de bloqueio P2, `.lmt`, lanterna, `0x7FF910`, `+0x10` e IDs de item | Nao modificar `rerev2.exe` em disco; registrar provas em `03_context/` |
| **`p2guns-integrator`** | F3, F4 | Integrar `p2guns.inc` em `coop_game.inc`, hookar `.lmt` (`FUN_00D422C0`), pitch lanterna em `pitch.inc`, bancada P2 em `door.inc`/`objsync_logic.h`, Equal Loot exato e `ammo_mult`/`enemy_hp_mult` | Manter `p2_guns=0` identico a v0.3.7; nao mexer em `coop_net.c` |
| **`world-bugs-agent`** | F5A, F5B | Atacar Issue #4, Ep 2-4 (`201->203`, `610`, `453`/`454`, Little Miss), relogio da 1a cutscene pos-load em `scene.inc`, poses `pmot.inc`, matriz `REV2_REJOIN` | Um bug/evidencia por PR/patch; nao marcar item nao reproduzido como corrigido |
| **`split-net-coder`** | F5C | Fechar recorte 3D/legenda em `splitlay.inc`, validar `FusionFix` e ultrawide, apoiar validacao de Steam Relay | Preservar 32 checks de `test_layout.c` |
| **`code-review-orchestrator` (4 subagentes)** | F6 | Auditoria paralela independente: Clean Code/Proveniencia, Arquitetura/Persistencia, Seguranca Zero-Trust, Testes/Regressao | Apenas leitura + veredito baseado em diff e logs reais |
| **`release-packager`** | F6 | Atualizar `R2_VERSION`, rodar `tools/package.ps1`, validar `test_installer.ps1`, conferir ausencia de assets Capcom e registrar SHA-256 | Sem `-AnyDllVersion`, sem `REV2_*` ativos por padrao, respeitar `[[00_rules/regra-commit-perfil-sem-coautor]]` |

---

## 5. Resumo de Estrategia de Rollback Global

| Nivel | Acao | Tempo / Risco |
| --- | --- | --- |
| **Nivel 1 -- Flags em runtime** | `p2_guns=0`, `loot_mode=0`, `ammo_mult=100`, `enemy_hp_mult=100`, `split_layout=0`, `REV2_AIMPITCH=0`, `REV2_RAISE2=0`, `REV2_SCENE=0`, `REV2_PGATE=0`, `REV2_REJOIN=0` | Imediato / Zero risco em disco |
| **Nivel 2 -- Binario DLL** | Trocar `dinput8.dll` pela copia pos-gate offline (`3DEFDCF0...`), pos-F2 (`F81D2E7B...`) ou pela baseline v0.3.7 compilada de `C:\dev\refs\revelations2-coop` | < 1 min / Baixo risco |
| **Nivel 3 -- Pasta Steam** | Executar `Uninstall Co-op.bat` (ou remover `dinput8.dll` e restaurar `coop-backup\`) | < 1 min / Deixa jogo vanilla |
| **Nivel 4 -- Saves** | Restaurar `C:\dev\backups\rev2-save-2026-12-28\` e `rev2-steam-287290-<STEAM_USER_ID>-2026-12-28\` (com jogo e Steam Cloud fechados) | < 2 min / Recuperacao total |

