---
tags: [resident-evil, revelations-2, spec, coop, multiplayer, armas, moira, natalia, safetyhook, rust, equal-loot]
updated: 2026-12-28
author: ThyagoToledo
---

# Especificacao: Rev-2-Unified (Resident Evil: Revelations 2 PC)

Projeto inaugural da frente de mods Resident Evil de **ThyagoToledo**.
Pesquisa base: [[10_projects/Colaborador1/resident-evil-mods/03_context/pesquisa-modding-re-ia-e-multiplayer-2026-12-27]].

---

## 1. Decisao Arquitetural e Linguagem (2026-12-28)

### 1.1 Base de Codigo
**Fork/Evolucao Modular sobre `dolbaras/revelations2-coop` v0.3.7 (Licenca MIT).**
Entrega pronto para o exato `buildid 3658995`: **`ISteamNetworkingMessages002`** (relay + NAT + criptografia), ENet fallback, lobby em 12 idiomas, save co-op isolado (`rev2_coop_save_<n>.dat`), `LayoutID` + `MHIT 0x130` + `INVMIRROR 0x131-0x133` + `THROW 0x134` + `BOOM 0x135`, cutscenes/skip RE6, `pmot.inc`, `pitch.inc`, `downed/revive`, `pgate.inc`, split-screen KB+M/side-by-side e ~45 suites de teste C.

### 1.2 Rust vs C / C++20 (Decisao Pragmatica)
- **Rust `1.99.1`** esta instalado na maquina (`x86_64-*`; precisaria de `i686-pc-windows-msvc` para DLL 32-bit).
- **Realidade de peso/performance:** C compilado (Zig/MSVC) e Rust geram codigo nativo com praticamente o **mesmo peso e desempenho** (zero GC, zero VM). Em DLL `dinput8.dll` 32-bit, Rust com `std` pode ficar ate maior que C puro sem `#![no_std]`.
- **Veredito:**
  - **Nucleo da DLL (`dinput8.dll`):** manter **C** da base `revelations2-coop` (preserva ~15 mil linhas e 45+ testes verdes, zero risco de reescrita) + **SafetyHook / C++20** apenas nos hooks novos se desejado.
  - **Rust:** usar onde brilha — **ferramentas externas auxiliares** (scanner/auditor de `.arc` e arquivos nao utilizados, empacotador/validador de release, ou eventual servidor de sinalizacao/relay proprio fora da Steam).

---

## 2. Invariantes e Restricoes Inegociaveis

- **Nao invasivo em disco:** `rerev2.exe`, `steam_api.dll` e `.arc` originais permanecem intactos; deploy via proxy `dinput8.dll` x86 e overrides externos (ex.: Fluffy Mod Manager).
- **Zero bypass de DRM ou anti-cheat:** nunca remover SteamStub em disco nem redistribuir executaveis; analise dinamica/read-only apenas na propria copia licenciada.
- **Preservar Raid Mode:** desligamento automatico do netcode da campanha ao entrar no Raid Mode.
- **Saves isolados e escrita atomica:** `rev2_coop_save_<n>.dat` separado de `DATA0.DAT`.
- **Compatibilidade verificada:** gate SHA-256 (`buildid 3658995`).
- **Preservar mecanicas obrigatorias de puzzle:** armas para Moira/Natalia nunca podem remover lanterna, pe-de-cabra, visao de pontos fracos/itens, tijolo ou passagem em frestas.
- **Preservar licenca MIT e creditos:** manter copyright original de `revelations2-coop` e ENet 1.3.18; autoria dos novos modulos creditada a **ThyagoToledo**.
- **Builds fora do OneDrive:** codigo, `refs/`, builds e projetos Ghidra em `C:\dev\` (`[[00_rules/regra-build-onedrive]]`).

---

## 3. Especificacao Funcional Completa

### 3.1 Armas de Fogo e Animacoes Oficiais para Player 2 (`p2_guns=0|1`)

**Confirmado na pasta `nativePCNext\arc\DX9NEXT\` local:**
- **Moira** (`uPl2300` / `uPl2310` / `uPl2340` / `uPl2350`) usa armas oficialmente no **Raid Mode** e na DLC ***The Struggle***.
- **Natalia** (`uPl2400` / `uPl2450` / `uPl2490`) e jogavel com armas no **Raid Mode** (alem da *Toy Bubble Gun*).
- `uPlRaidCommon.arc` e `75` arquivos `uWp*.arc` ja existem no disco local.

| Dupla | Arsenal inicial equilibrado | Preservar obrigatorio |
| --- | --- | --- |
| **Claire + Moira** | Pistola secundaria (copia de `MPM` / `P10`) no Ep 1; libera equivalentes no bau ao encontrar `M147S`, `AK-7`, `M1891/30` e `Model 329`. | Lanterna (pitch sincronizado), pe-de-cabra e abrir caixas militares. |
| **Barry + Natalia** | Armas leves/compactas primeiro (`MPM`, `P10`, `MP-AB50`) com ajuste de camera/hardpoint; escopeta/sniper/magnum como opcao "modo completo". | Visao de inimigos/pontos fracos, tijolo e passar em frestas. |

**Garantia de animacao limpa (mira, disparo, recarga):**
1. Reaproveitar bancos `.lmt` oficiais de Raid Mode / *The Struggle* em memoria via `FUN_00D422C0` (tecnica ja validada pelo `pmot.inc`), sem alterar `.arc` originais. Se algum movimento faltar, transplante pontual via `ARCtool` em override externo.
2. Validar hardpoints de mao/coldre, carregador na recarga, recuo e muzzle flash (comecando por armas compactas na Natalia).
3. Incluir IDs de acao de **mira, disparo e recarga** na mascara de `coop_game.inc` / `pmot.inc` e sincronizar o **pitch da lanterna da Moira** no `pitch.inc`.

### 3.2 Bancada de Armas (`uSmRemodelTable`) para Player 2

O inventario pessoal (`cPersonalInventory` em `sInventory [0x157D3F4]+0x418`) ja tem **34 slots fixos (`0x22`) para ambos os jogadores**: `0-19` mochila, **`20-23` ate 4 armas**, `24-33` faca/lanterna/chaves; cada entrada guarda `item_id` (`+4`), municao carregada (`+0xC`) e parametro/upgrade (`+0x18`, registros `0x601`/`0x602`).

Requisitos para a bancada funcionar em P2 sem crash (`objsync_logic.h:33`, `AV exe+2fcdb0`):
1. Destravar abertura do prompt da bancada para P2 (verificar checagem de slot/personagem em `cSmRemodelTableAction`).
2. Exclusao mutua no host ("bancada ocupada pelo parceiro") ou lock por item para impedir duplicacao/race condition.
3. Replicar **Custom Parts** instaladas (dano, cadencia, recarga, capacidade, stun, critical, burst) para que `MHIT` e pente batam nos dois PCs.
4. Nao pausar P1 quando P2 abre inventario ou bancada.

### 3.3 Economia e Balanceamento Co-op (`Equal Loot`, Mochila e Dificuldade)

- **`loot_mode=equal|shared`:** no modo **Equal Loot** (recomendado), caixas de **municao**, **ervas** e **pecas (`Parts Boxes`)** somem **apenas para quem pegou** (nao sao consumidas globalmente pelo `PICKUP 0x123`), permitindo que ambos fiquem iguais sem disputa. Itens-chave e arquivos seguem unicos e compartilhados.
- **`ammo_mult` (`1.0` / `1.5` / `2.0`):** fallback para quem preferir loot compartilhado com mais municao.
- **Mochila (`0-19`):** elevar limite de empilhamento (`+0x10`) ou enviar excedente ao bau para evitar mochila lotada.
- **`enemy_hp_mult` (`1.0` / `1.3` / `1.5`):** ajuste opcional de vida dos inimigos para preservar desafio com 2 atiradores.
- **Troca de armas pelo inventario:** definir regra explicita para passar/duplicar armas (hoje `story.inc:322` nunca remove armas via espelho).
- **Alternancia rapida Arma <-> Suporte:** usar `slot 4` especial (`FUN_006FB060`) para lanterna/pe-de-cabra/tijolo com atalho dedicado/D-Pad.
- **UI:** todos os switches expostos na pagina **"Co-op settings"** do menu de pausa (12 idiomas) e em `rev2_coop.ini`.

### 3.4 Otimizacoes Tecnicas Auditadas no Codigo Real (v0.3.7)

1. **`proxy.c` (`r2_safe_read`) + `world.inc` / `coop_game.inc`:** trocar syscalls `ReadProcessMemory` em hot paths por leitura direta com guarda/SEH (manter `ReadProcessMemory` so em debug/crashlog).
2. **`coop_net.c` (linhas 140-229):** substituir `malloc`/`calloc`/`free` por pacote e drop O(n) por **ring-buffer pre-alocado O(1)**; substituir `Sleep(1)` (ate ~15,6 ms de jitter no Windows) por wakeup de evento / waitable timer de 1 ms.
3. **`proxy.c` (`r2_log`):** trocar `fopen`/`vfprintf`/`fclose` por linha por handle persistente bufferizado (ou thread de log) com nivel de verbosidade configuravel.
4. **`world.inc` (`w_tramp`):** trocar `VirtualAlloc` individual RWX (4 KB por trampoline de 32 bytes) por arena unica alterada para `PAGE_EXECUTE_READ` (RX) — ou **SafetyHook** nos novos hooks.
5. **`world.md` / `coop_proto.c`:** **delta encoding** de inimigos + prioridade por distancia de P1/P2 (economizar os 24-28 KB/s de registros repetidos).
6. **`d3d.c` (`save_frame`):** mover escrita de screenshots F11 (BMP cru ~8,3 MB em 1080p) para thread de I/O separada.

### 3.5 Correcoes de Bugs Abertos e QoL Comunitario

- **Issue #4:** vidro de janela quebrando em 1 PC so, crashes em portas/gavetas/documentos, *sliding walk*.
- **Episodios 2-4 e extras:** transicao `201 -> 203` (Ep 2), portao do Ryan em *The Struggle* (`610`), stealth de *Little Miss*, chefes finais Ep 4 (`453`/`454`).
- **Cutscene pos-load:** pausar relogio da camera durante o hold (hoje desvia ate 6,6 s).
- **Poses faltantes no `pmot.inc`:** carregar caixa, escadas e escalada.
- **Rejoin em partida ativa:** avaliar promover `REV2_REJOIN=1` para padrao seguro.
- **Split-screen side-by-side:** centralizar legendas (`uBioGUISubtitles`) e ajustar recorte 3D do inventario; testar junto com `FusionFix` (`winmm.dll`) e ultrawide.
- **Extras de QoL:** ping/marcador no mundo (alem da seta no minimapa) e validacao de Steam Relay fora da LAN.

### 3.6 Conteudo Descartado / Nao Utilizado (Candidatos para Auditoria)

Levantamento inicial na instalacao local (`nativePCNext\`, status: **candidatos pendentes de verificacao funcional**):
- **75 arquivos `uWp*.arc`** + `nativePCNext\soft\chara\wp\WeaponPartsTable` e `TableData` (verificar armas/pecas/variantes nao expostas na campanha).
- **`nativePCNext\soft\chara\em\em9999`** (`em9999_local.tbl`) — entidade/inimigo de teste.
- **`nativePCNext\soft\chara\sm\sm1846\laserSightTest.sdl`** — teste de laser sight.
- **`nativePCNext\soft\stage\s0001..s0007`, `s0060..s0062`, `s0071`** — separar estagios de menu/Raid de eventuais salas de teste/corte.
- **`nativePCNext\sound\se\em\em_cmn\source\em_cmn_soldier_death.xsew`** — audio residual.
- **Hooks nativos de camera/primeira pessoa** documentados pela comunidade via Cheat Engine (possivel modo opcional futuro).
- **Regra:** so trazer para o mod o que tiver prova estavel, agregar gameplay real ao co-op e **nunca** redistribuir assets proprietarios da Capcom (apenas ativar/referenciar o que ja esta na instalacao do proprio usuario!).

---

## 4. Criterios de Aceite do MVP (`Rev-2-Unified v0.1`)

1. Baseline `revelations2-coop` v0.3.7 compilada limpa em `C:\dev\Rev-2-Unified\` com 100% da suite offline (`tests/`) verde.
2. Com `p2_guns=1` em Ep 1 (Claire + Moira), **Moira equipa, mira, atira, recarrega (animacao oficial limpa) e mata inimigo**, preservando lanterna e pe-de-cabra.
3. Prova minima com **Natalia** (Barry + Natalia) com armas compactas, mantendo visao e tijolo.
4. `loot_mode=equal` entrega municao/ervas/pecas sem disputa entre P1 e P2; `ammo_mult` e `enemy_hp_mult` funcionam.
5. Bancada de armas funciona para P2 com exclusao mutua e Custom Parts refletidas no dano/pente dos dois PCs.
6. `p2_guns=0` preserva comportamento v0.3.7 e **Raid Mode** segue intocado.

