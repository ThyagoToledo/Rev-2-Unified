<div align="center">

<img src="docs/assets/rev2-unified-icon.jpg" alt="Rev 2 Unified" width="180" height="180" />

<h1>Rev 2 Unified</h1>

<p>Mod cooperativo online nao-invasivo para a campanha de <strong>Resident Evil: Revelations 2</strong> no PC (Steam build <code>3658995</code>, <code>rerev2.exe</code> x86 32-bit).</p>

<p>
  <img src="https://img.shields.io/badge/C-00599C?style=for-the-badge&logo=c&logoColor=white" alt="C" />
  <img src="https://img.shields.io/badge/x86_32--bit-1F2937?style=for-the-badge&logo=intel&logoColor=white" alt="x86 32-bit" />
  <img src="https://img.shields.io/badge/MT_Framework-9E0B1C?style=for-the-badge&logo=capcom&logoColor=white" alt="MT Framework" />
  <img src="https://img.shields.io/badge/Zig_0.16.0-F7A41D?style=for-the-badge&logo=zig&logoColor=111111" alt="Zig 0.16.0" />
  <img src="https://img.shields.io/badge/Rust_1.99.1-000000?style=for-the-badge&logo=rust&logoColor=white" alt="Rust 1.99.1" />
  <img src="https://img.shields.io/badge/Steam_P2P-171A21?style=for-the-badge&logo=steam&logoColor=white" alt="Steam P2P" />
  <img src="https://img.shields.io/badge/ENet_1.3.18-2563EB?style=for-the-badge" alt="ENet 1.3.18" />
  <img src="https://img.shields.io/badge/License-MIT-16A34A?style=for-the-badge" alt="MIT License" />
</p>

</div>

---

## Visao Geral

**Rev 2 Unified** evolui a base MIT `revelations2-coop` v0.3.7 para unificar completamente a experiencia cooperativa da campanha no PC sem modificar arquivos originais do jogo em disco:

- **Co-op online real da campanha:** dois jogadores em PCs distintos via Steam Relay (`ISteamNetworkingMessages002`) ou IP direto (ENet UDP porta `28410`), Episodios 1 a 4 e extras (*The Struggle* e *Little Miss*), saves co-op isolados e auto-desativacao no Raid Mode.
- **Armas de fogo para Moira e Natalia (`p2_guns`):** politica modular em desenvolvimento para liberar combate completo ao Jogador 2 reaproveitando animacoes oficiais `.lmt` do proprio jogo (Raid Mode / *The Struggle*), preservando lanterna, pe-de-cabra, visao e tijolo no slot 4.
- **Bancada compartilhada P2 e `Equal Loot`:** maquina transacional de exclusao mutua (`LOCK -> EQUIP/SWAP -> COMMIT/ABORT`), municao/ervas/pecas instanciadas por jogador (chaves e arquivos seguem compartilhados), `ammo_mult`, `enemy_hp_mult` e expansao segura de empilhamento.
- **Otimizacoes de rede e runtime (O2–O6):** handle de log persistente bufferizado, pool free-list `qin` com descarte `O(1)` e timer de `1 ms` no `net_thread`, arena unica de trampolines selada em `PAGE_EXECUTE_READ` (RX), screenshots F11 assincronas e delta encoding + prioridade por distancia para inimigos.
- **Qualidade de vida e compatibilidade:** convivio com `FusionFix` (`winmm.dll`), suporte a split-screen local com teclado + mouse para P1 + 1 controle para P2, layout side-by-side e textos em 12 idiomas.

> **Aviso de seguranca e integridade:** este repositorio nao contem executaveis, assets, saves nem bypass de DRM da Capcom. O mod opera exclusivamente via proxy `dinput8.dll` x86 em copias legais do jogo.

---

## Instalacao Facil (Para Jogadores)

> **Importante:** NAO use o botao `Code -> Download ZIP` do GitHub para jogar — o codigo-fonte nao inclui a pasta `files\` nem a `dinput8.dll` compilada (rodar `tools\installer.ps1` direto do codigo-fonte causara o erro `A pasta "files" esta faltando ao lado do instalador`).

1. Acesse a pagina de Releases: **[github.com/ThyagoToledo/Rev-2-Unified/releases/latest](https://github.com/ThyagoToledo/Rev-2-Unified/releases/latest)**.
2. Baixe o arquivo **`rev2-unified-0.3.7.zip`** (nao o `Source code`).
3. Extraia **todo** o conteudo do `.zip` em uma pasta.
4. Clique duas vezes em **`Install Co-op.bat`**, selecione a pasta do jogo (se nao for detectada automaticamente) e conclua a instalacao.
5. Inicie pelo atalho **`Resident Evil Revelations 2 Co-op`** ou pela Steam (ambos os jogadores precisam da mesma versao do mod).

Se voce ja compilou a DLL localmente (`sh native/build.sh`), basta executar **`Install Rev 2 Unified.bat`** na raiz do repositorio — ele empacota e abre o instalador automaticamente.

---

<details>
<summary><strong>Estrutura de Diretorios</strong></summary>

<pre>
Rev-2-Unified/
├── native/                     # Proxy dinput8.dll (C, x86 32-bit)
│   ├── proxy.c                 # Gate SHA-256, log persistente (O2), IAT, crashlog
│   ├── coop_net.c / .h         # Transporte ENet + Steam, pool qin O(1) + timer 1 ms (O3)
│   ├── coop_steam*.c / .h      # Steam lobbies + ISteamNetworkingMessages002
│   ├── coop_proto.c / .h       # Protocolo binario v3 (extensivel)
│   ├── coop_session.c / .h     # Maquina de sessao, barreiras, RTT, silencio
│   ├── coop_game.inc           # Glue com slots P1/P2, animacoes e controles
│   ├── world.inc / story.inc   # World sync, MHIT, INVMIRROR, Equal Loot, arena RX (O4)
│   ├── wrec_logic.h            # Janela rotativa de inimigos (ate 128)
│   ├── wrec_prio.h             # Delta encoding e prioridade por distancia (O6)
│   ├── p2guns_logic.h          # Regras puras F3/F4: armas P2, bancada, Equal Loot
│   ├── p2guns_weapons.h        # Catalogo estatico uWp*.arc e flags WhA/WrA
│   ├── p2guns_hooks.inc        # Planner F3 + ancora segura F4 0x7FF919 (default-off)
│   ├── p2guns.inc              # Modulo autocontido (console net p2guns + lock)
│   ├── d3d.c                   # Hooks Direct3D 9 + screenshots assincronas (O5)
│   ├── menu.c / overlay.c      # Lobby, menu de pausa, rev2_coop.ini
│   ├── splitlay.inc / kbsplit.inc / layout_logic.h
│   └── pitch.inc / pmot.inc / scene.inc / door.inc / raise2.inc / downed.inc
├── tests/                      # Suites C, modelos negativos, bot headless e benchmarks
│   ├── build.sh                # Executor principal das suites + modelos negativos
│   ├── run_net_tests.py        # Testes UDP reais com emulacao de perda/latencia
│   ├── test_p2guns.c           # 322 checks (armas P2, catalogo, F3/F4, Equal Loot, bancada)
│   ├── test_wrec_prio.c        # 13 checks (delta e prioridade de inimigos)
│   └── bench_coop_net.c        # Stress test 110.000 pacotes (pool qin / O(1))
├── tools/                      # CLI Rust offline, auditoria read-only, instalador e console
│   ├── rev2-cli/               # CLI Rust (std puro, 0 deps): verify, ini atomico, arc-scan
│   ├── audit_assets.py         # Inventario read-only de uWp*/uPl*/tabelas
│   ├── inspect_rev2_tables.py  # Parsers verificados de IVT/KEY/MWP/LVT/LMT
│   └── inspect_arc_lmt.py      # Parser MT Framework ARC v7 / LMT v67 (zlib em memoria)
└── docs/                       # Especificacao, roadmap F0-F6, relatorios e assets
    ├── spec/                   # Especificacao tecnica do Rev 2 Unified
    ├── plan/                   # Plano refinado e planos detalhados F0-F6
    ├── reports/                # Auditoria F1 e metricas reais F0/F2
    └── assets/                 # Icone e identidade visual do projeto
</pre>

</details>

<details>
<summary><strong>Como Executar Localmente</strong></summary>

### Pre-requisitos

- Windows 10/11
- **Zig `0.16.0`** (x86_64-windows)
- Fontes do **ENet `v1.3.18`** (`lsalzman/enet`)
- **Git Bash** e **Python 3.11+**
- Para analise runtime futura (F1): **JDK 25**, **Ghidra 12.2** e **x32dbg**

### Compilar a DLL x86 (`dinput8.dll`)

```bash
export ZIG="/c/dev/tools/zig/zig-x86_64-windows-0.16.0/zig.exe"
export ENET="/c/dev/tools/enet/enet-1.3.18"
sh native/build.sh
```

A DLL e gerada em `native/build/dinput8.dll` (32-bit, ~1,13 MB).

### Executar a bateria de testes offline

```bash
export ZIG="/c/dev/tools/zig/zig-x86_64-windows-0.16.0/zig.exe"
export ENET="/c/dev/tools/enet/enet-1.3.18"
sh tests/build.sh
python -I tests/run_net_tests.py
python -I tools/inspect_rev2_tables.py
```

Para os modulos novos (compilados com `-Wall -Wextra -Werror`):

```bash
"$ZIG" cc -target x86_64-windows-gnu -O1 -Wall -Wextra -Werror -o tests/build/test_p2guns.exe tests/test_p2guns.c && ./tests/build/test_p2guns.exe
"$ZIG" cc -target x86_64-windows-gnu -O1 -Wall -Wextra -Werror -o tests/build/test_wrec_prio.exe tests/test_wrec_prio.c && ./tests/build/test_wrec_prio.exe
```

### Utilitario CLI Rust offline (`tools/rev2-cli/`)

Sem dependencias externas (apenas `std`, `edition = 2021`). Verifica integridade SHA-256 da instalacao, gerencia `rev2_coop.ini` com backup `.bak` e escrita atomica, e escaneia arquivos `.arc` v7 em modo read-only:

```powershell
cargo test --manifest-path tools/rev2-cli/Cargo.toml
cargo build --release --manifest-path tools/rev2-cli/Cargo.toml
.\tools\rev2-cli\target\release\rev2-cli.exe verify "E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2"
.\tools\rev2-cli\target\release\rev2-cli.exe ini status "$env:LOCALAPPDATA\CAPCOM\RESIDENT EVIL REVELATIONS2\rev2_coop.ini"
.\tools\rev2-cli\target\release\rev2-cli.exe arc-scan "E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\nativePCNext\arc\DX9NEXT\uPl2300.arc"
```

</details>

<details>
<summary><strong>Endpoints, Configuracao e Comandos de Console</strong></summary>

### Chaves em `rev2_coop.ini` (`%LOCALAPPDATA%\CAPCOM\RESIDENT EVIL REVELATIONS2`)

| Chave | Valores | Padrao | Descricao |
| --- | --- | --- | --- |
| `p2_guns` | `0` / `1` / `2` | `0` | `0` vanilla/v0.3.7, `1` compacto para Natalia e completo para Moira, `2` completo para ambos |
| `loot_mode` | `0` / `1` | `0` | `0` compartilhado, `1` Equal Loot (municao/ervas/arremessaveis locais; chaves e arquivos compartilhados) |
| `ammo_mult` | `100..300` | `100` | Multiplicador percentual de municao (ex.: `150` = `1.5x`) |
| `enemy_hp_mult` | `100..250` | `100` | Multiplicador percentual de vida dos inimigos para equilibrar 2 atiradores |
| `split_keyboard` | `0` / `1` | `0` | Split-screen local: teclado + mouse para P1 e 1 gamepad para P2 |
| `split_layout` | `0` / `1` | `0` | Split-screen local: `0` layout original, `1` side-by-side |

### Comandos previstos / disponiveis via console UDP (`tools/r2console.py`)

- `net p2guns status` -- estado de configuracao e lock da bancada (integrado em `coop_game.inc` via `lt_post`, validado ao vivo na Steam)
- `net p2guns mode <0|1|2>` / `loot <0|1>` / `ammo <100..300>` / `hp <100..250>` / `scale <n>`
- `net p2guns f3` / `f4` / `arm <0|1>` / `bench <status|lock|commit|abort>` (camada F3/F4 default-off; ancora segura `0x7FF919`)
- `net host` / `net join` / `net status` / `net w status` — gerenciamento da sessao co-op e sincronizacao de mundo

Detalhes completos do protocolo de rede em [docs/protocol.md](docs/protocol.md) e [docs/world.md](docs/world.md).

</details>

<details>
<summary><strong>Status das Fases (F0 a F6) e Ultimos Testes</strong></summary>

| Fase | Estado | Resumo |
| --- | --- | --- |
| **F0** | Concluida | Toolchain instalada (JDK 25, Ghidra 12.2, Zig 0.16.0, ENet 1.3.18, x32dbg), baseline compilada e suites 100% verdes |
| **F1 (assets)** | Concluida | Parsers exatos de `inventory.ivt` (7353 B), `key_item.key` (5932 B), `.mwp` (2248 B), `WeaponPartsTable.lvt` (4436 B) e headers `.lmt` |
| **F1 (runtime)** | Em fechamento | Boot, `iat 31/31`, 25 comandos UDP `rc=0`, bytes de `0x7FF910`/`0x718610`, probe seguro `0x7FF919` (`PID 18916`) e smoke `net p2guns` validados ao vivo; pendente apenas sessao humana guiada no Ep 1 |
| **F2** | Concluida | O2 (log persistente), O3 (pool `qin` + drop O(1) + timer 1 ms), O4 (arena RX), O5 (screenshots async), O6 (delta/prioridade) |
| **F3/F4 (base + hooks)** | Default-OFF | `p2guns_logic.h`, `p2guns_weapons.h`, `p2guns_hooks.inc` (ancora `0x7FF919`, `bench_hook=0`, `dry_run=1`), `p2guns.inc` (`lt_post`, `322/0`), `tools/rev2-cli/` (`16/0`), chaves em `rev2_coop.ini`, fix `story.inc:81/110` e `Equal Loot` conservador em `EV_W_PICKUP` |
| **F5** | Planejada | Issue #4, Ep 2–4, cutscene pos-load, poses `pmot.inc`, rejoin, split-screen + FusionFix |
| **F6** | Planejada | Playtest completo, revisao multi-agente e empacotamento `.zip` final |

Ultima bateria validada (Onda 4):
- `native/build.sh`: exit `0` (`1,200,640` B, x86 32-bit, SHA-256 `18DEC1D61B477248CC7112C1F16CAF9B3CB27A0183D14594C29C75652841F70F`)
- `tests/build.sh`: exit `0` (todas as suites C e modelos negativos aprovados)
- `test_p2guns`: `322 checks, 0 failed`
- `test_wrec_prio`: `13 checks, 0 failed`
- `bench_coop_net`: `36 checks, 0 failed` (`110,000` pacotes, melhor marca `221 ns/pkt`)
- `tools/rev2-cli` (`cargo test` / `release`): `16 passed; 0 failed` (zero deps, `331,776` B, SHA-256 `ADFDCA132A50C147B78619B6468A64903A9BBA9766F81AF7711C37E132979D68`)
- `run_net_tests.py`: `RESULT: all passed` (`clean`, `lan`, `wan`, `loss15`, `harsh`, `build-gate`, `tag-ok`, `downed`, `bot-ctl`)

Consulte o planejamento completo em [docs/plan/plano-refinado-pos-f2-2026-12-28.md](docs/plan/plano-refinado-pos-f2-2026-12-28.md).

</details>

---

## Licenca e Creditos

- Coautoria e colaboracao do projeto **Rev 2 Unified**: [**FeronZerbana**](https://github.com/FeronZerbana) (junto ao autor e mantenedor [**ThyagoToledo**](https://github.com/ThyagoToledo)).
- Este projeto e distribuido sob a licenca **MIT** ([LICENSE](LICENSE)).
- Baseado no trabalho open-source MIT `revelations2-coop` (avisos de copyright preservados em `LICENSE`) e na biblioteca **ENet 1.3.18** (MIT, [docs/enet-license.txt](docs/enet-license.txt)).
- Padroes de compatibilidade e pesquisa apoiados em `FusionFix` (ThirteenAG, MIT) e `RERevFix` (Lyall, MIT).
- Resident Evil: Revelations 2 e marca registrada da Capcom; este projeto nao e afiliado a Capcom e nao distribui arquivos do jogo.

---

<div align="center">

<table align="center">
  <tr>
    <td align="center">
      <a href="https://github.com/ThyagoToledo">
        <img src="https://github.com/ThyagoToledo.png" alt="ThyagoToledo" width="110" height="110" style="border-radius: 12px; border: 3px solid #ff2e43; box-shadow: 0 0 18px rgba(255, 46, 67, 0.55);" />
      </a>
      <br />
      <sub><strong><a href="https://github.com/ThyagoToledo">ThyagoToledo</a></strong></sub>
    </td>
    <td align="center">
      <a href="https://github.com/FeronZerbana">
        <img src="https://github.com/FeronZerbana.png" alt="FeronZerbana" width="110" height="110" style="border-radius: 12px; border: 3px solid #ff2e43; box-shadow: 0 0 18px rgba(255, 46, 67, 0.55);" />
      </a>
      <br />
      <sub><strong><a href="https://github.com/FeronZerbana">FeronZerbana</a></strong></sub>
    </td>
  </tr>
</table>

<p><strong>Desenvolvido e mantido por <a href="https://github.com/ThyagoToledo">ThyagoToledo</a> em coautoria com <a href="https://github.com/FeronZerbana">FeronZerbana</a></strong></p>

</div>
