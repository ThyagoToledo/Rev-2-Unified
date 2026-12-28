---
tags: [resident-evil, revelations-2, roadmap, plano, setup, ghidra, safetyhook, rust, equal-loot]
updated: 2026-12-28
author: ThyagoToledo
---

# Plano Mestre e Roadmap Faseado: Rev-2-Unified

Especificacao completa: [[10_projects/Colaborador1/resident-evil-mods/00_spec/revelations2-coop-plus-spec]].
Pesquisa e auditoria tecnica: [[10_projects/Colaborador1/resident-evil-mods/03_context/pesquisa-modding-re-ia-e-multiplayer-2026-12-27]].

## Planos Detalhados por Fase

- [[10_projects/Colaborador1/resident-evil-mods/01_plan/fases/F0-ambiente-e-baseline]]
- [[10_projects/Colaborador1/resident-evil-mods/01_plan/fases/F1-auditoria-assets-lmt-e-runtime]]
- [[10_projects/Colaborador1/resident-evil-mods/01_plan/fases/F2-otimizacoes-e-modernizacao]]
- [[10_projects/Colaborador1/resident-evil-mods/01_plan/fases/F3-armas-e-animacoes-p2]]
- [[10_projects/Colaborador1/resident-evil-mods/01_plan/fases/F4-bancada-equal-loot-e-balanceamento]]
- [[10_projects/Colaborador1/resident-evil-mods/01_plan/fases/F5-bugs-v037-e-polimento-pc]]
- [[10_projects/Colaborador1/resident-evil-mods/01_plan/fases/F6-qa-revisao-e-release]]

---

## F0 - Fechamento do Ambiente e Baseline Verde

Ja concluido:
- [x] Pastas fora do OneDrive: `C:\dev\refs\`, `C:\dev\Rev-2-Unified\`.
- [x] Repos clonados: `revelations2-coop` v0.3.7 (MIT), `WidescreenFixesPack/FusionFix` (MIT), `coop-anything`.
- [x] **Ghidra 12.2** extraido em `C:\tools\Ghidra\ghidra_12.2_PUBLIC` (SHA-256 `2C2CD776DB3C1F6A097BA418922378AC3649CADD5E844A6F5F088AE628A7BE67`).
- [x] Verificados localmente: `rerev2.exe` (`buildid 3658995`, x86 32-bit, vanilla), MSVC `14.44` x86, Windows SDK `10.0.26100.0`, CMake, Java 21, **Rust `1.99.1`** (`x86_64-*`), Python 3.11, Node/npx, `uv`, Git.

Aguardando autorizacao para instalar (zero instalacao silenciosa):
- [ ] `EclipseAdoptium.Temurin.25.JDK` (`25.0.5.102`) — exigido pelo **Ghidra 12.2**.
- [ ] **Zig** (`0.16.0` exato do `build.sh` ou `zig.zig` `0.17.1` via winget) + fontes **ENet 1.3.18** em `C:\dev\tools\`.
- [ ] `x64dbg.x64dbg` (`2026.05.27`) — inclui **`x32dbg`** para debug dinamico x86 (`SteamStub`).
- [ ] Opcional: `bethington/ghidra-mcp` `v7.3.0`, **Cheat Engine** e **ARCtool** (para inspecionar `WeaponPartsTable`, `uWp*`, `uPl2300/2400` `.lmt` em pasta isolada).
- [ ] Backup manual dos saves em `%LOCALAPPDATA%\CAPCOM\RESIDENT EVIL REVELATIONS2`.

Porta de saida F0:
- [ ] Copiar `revelations2-coop` v0.3.7 para `C:\dev\Rev-2-Unified\`, compilar `dinput8.dll` x86 e rodar `tests/build.sh` + `run_net_tests.py` com **100% verde**.

---

## F1 - Auditoria de Assets Nao Utilizados, `.lmt` e Mapeamento Runtime

- [ ] Usar script Python (ou CLI Rust auxiliar em `C:\dev\Rev-2-Unified\tools\`) para inventariar:
  - os **75 `uWp*.arc`**, `WeaponPartsTable` e `TableData` (catalogando armas/pecas nao usadas na campanha ou exclusivas de Raid Mode);
  - `s0001..s0007`, `s0060..s0062`, `s0071`, `em9999`, `sm1846\laserSightTest.sdl`, `em_cmn_soldier_death.xsew`;
  - bancos `.lmt` de **Moira** (`uPl2300`/`uPl2310`/`uPl2340`/`uPl2350`), **Natalia** (`uPl2400`/`uPl2450`/`uPl2490`) e `uPlRaidCommon.arc`.
- [ ] Mapear em runtime (`x32dbg` / `probe.inc` / `r2console.py`):
  - bloqueios que impedem P2 de equipar armas (`FUN_00710360`, `PutItem`, `uGUIInventoryCampaign`);
  - abertura e lock da bancada (`cSmRemodelTableAction`, `0x7FF910`);
  - caminho de pose da **lanterna da Moira**;
  - modo de escrita/leitura de `max_stack` (`+0x10`) e parametros de Custom Parts (`+0x18`, `0x601`/`0x602`).

---

## F2 - Otimizacoes de Infraestrutura (Baixo Risco, Alto Ganho)

Executar com testes de regressao antes/depois (sem quebrar nada da v0.3.7):
- [ ] **O1 (`proxy.c`):** `r2_safe_read` rapido em hot paths do proprio processo (SEH/guarda de faixa), mantendo `ReadProcessMemory` so em debug/crashlog.
- [ ] **O2 (`proxy.c`):** `r2_log` com handle persistente bufferizado e nivel de log configuravel (`WARN` por padrao em release).
- [ ] **O3 (`coop_net.c`):** ring-buffer pre-alocado O(1) (zero malloc/free por pacote) + wakeup por evento / timer 1 ms no lugar de `Sleep(1)`.
- [ ] **O4 (`world.inc`):** arena unica RX (`PAGE_EXECUTE_READ` apos emit) no lugar de `VirtualAlloc` RWX individual (ou **SafetyHook** nos modulos novos).
- [ ] **O5 (`d3d.c`):** gravacao assincrona de screenshots F11 em thread auxiliar.
- [ ] **O6 (`coop_proto.c` / `world.inc`):** delta encoding de inimigos + prioridade por distancia de P1/P2.

---

## F3 - Prototipo Vertical: Armas e Animacoes Oficiais para Moira e Natalia

- [ ] Criar `p2guns_logic.h` + `test_p2guns.c` (modulo pequeno, SRP, < 400 linhas) + `p2guns.inc`.
- [ ] Flag `p2_guns=0|1` em `rev2_coop.ini`, console `net p2guns` e pagina "Co-op settings" (12 idiomas).
- [ ] **F3A (Moira):** liberar slots `1..3` + carregar `.lmt` oficial de Raid Mode/*The Struggle* em memoria (`FUN_00D422C0`); preservar lanterna e pe-de-cabra via `slot 4`/atalho dedicado.
- [ ] **F3B (Natalia):** liberar armas compactas primeiro (`MPM`, `P10`, `MP-AB50`) com ajuste de hardpoint/camera; preservar visao, tijolo e frestas.
- [ ] **F3C (Recarga e VFX):** validar visualmente recarga, pente, muzzle flash e recoil nos dois PCs (zero T-pose ou clipping).
- [ ] **F3D (Lanterna):** adicionar sync de aim pitch da lanterna da Moira ao `pitch.inc`.

---

## F4 - Bancada P2, Equal Loot, Mochila e Balanceamento

- [ ] Destravar bancada de armas (`uSmRemodelTable`) para P2 com exclusao mutua no host e sync de Custom Parts (dano/cadencia/recarga/capacidade/stun/crit/burst).
- [ ] Implementar `loot_mode=equal|shared` (municao, ervas e `Parts Boxes` somem so para quem pegou em `equal`; itens-chave continuam unicos).
- [ ] Implementar `ammo_mult` (`1.0`/`1.5`/`2.0`), aumento de stack (`+0x10`) / envio ao bau, e `enemy_hp_mult` (`1.0`/`1.3`/`1.5`).
- [ ] Definir regra de troca/passagem de armas no inventario entre P1 e P2.
- [ ] Avaliar integrar recursos descartados/nao utilizados aprovados na F1 (ex.: variantes de arma/pecas/camera 1a pessoa opcional) **sem redistribuir assets da Capcom**.

---

## F5 - Correcao de Bugs Abertos do v0.3.7 e Polimento PC

- [ ] Atacar **Issue #4** (vidro de janela, crashes em portas/gavetas/documentos, *sliding walk*).
- [ ] Fechar lacunas dos **Ep 2-4**, **The Struggle** (portao do Ryan `610`), **Little Miss** (stealth) e chefes finais Ep 4 (`453`/`454`).
- [ ] Pausar relogio do diretor durante hold da primeira cutscene pos-load.
- [ ] Completar poses do `pmot.inc` (carregar caixa, escadas, escalada).
- [ ] Avaliar **rejoin** em partida ativa (`REV2_REJOIN=1`).
- [ ] Corrigir legenda (`uBioGUISubtitles`) e recorte 3D do inventario no split-screen side-by-side + testar com `FusionFix` (`winmm.dll`) e ultrawide.
- [ ] Ping/marcador no mundo + teste real de **Steam Relay** entre duas redes distintas.

---

## F6 - QA Completo, Revisao Multi-Agente e Release

- [ ] Playthrough completo (humano) do Ep 1 (Claire/Moira e Barry/Natalia) em rede real com `p2_guns=1`, `loot_mode=equal` e bancada P2.
- [ ] Validar transicao Campanha -> Raid Mode (auto-desativacao e integridade de `DATA0.DAT`).
- [ ] Revisao com `clean-code-ai-engine` e `code-review-orchestrator` nos modulos novos.
- [ ] Empacotar release `.zip` limpa (sem assets da Capcom, com `LICENSE` MIT e `ENET-LICENSE.txt`).

---

## Backlog Futuro (Pos-F4 / F6 -- Nao Bloqueia F1 Runtime)

### Launcher Grafico em Rust (sobre `tools/rev2-cli/`)

Evolucao opcional e desacoplada da DLL `dinput8.dll`, reutilizando a base zero-deps de `tools/rev2-cli/` (`sha256`, `ini`, `arc`) para oferecer uma experiencia unificada fora do jogo:

- [ ] **Perfil local e nickname:** configuracao de nickname/personagem padrao e integridade da instalacao (`verify` SHA-256) antes de lancar o jogo.
- [ ] **Leitor read-only de progresso (`coopsave`):** exibicao segura (somente leitura) de episodio, metade e checkpoint salvos em `rev2_coop_save_<n>.dat` sem tocar em `DATA0.DAT`.
- [ ] **Toggles de mods e presets:** perfis prontos (ex.: Vanilla v0.3.7 `0/0/100/100`, Co-op Equilibrado `1/1/100/130`, Arsenal Completo `2/1/150/150`) gravados de forma atomica em `rev2_coop.ini` (com backup `.bak`).
- [ ] **Manifesto declarativo multi-mod (ecossistema Resident Evil):** formato simples (ex.: TOML/JSON local) para futuros mods da franquia reutilizarem verificador de versao, backups e toggles.
- [ ] **Transporte de rede mantido:** continuar utilizando **`ISteamNetworkingMessages002`** como camada principal cross-NAT/relay (e ENet UDP apenas como fallback LAN/IP direto); nao criar servidor relay proprietario sem necessidade comprovada.

---

## Modo de Execucao em Loop

- Ao receber confirmacao para instalar as ferramentas da **F0**, podemos executar as fases sequencialmente usando `/goal` para um loop longo e disciplinado (fechando cada fase com testes verdes e registro no vault antes de avancar para a proxima).

