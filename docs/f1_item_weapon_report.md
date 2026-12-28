# F1 Item, Weapon, Animation & Residual Asset Audit Report

Autor: ThyagoToledo
Escopo: auditoria estritamente read-only dos assets de Resident Evil: Revelations 2 em `E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\nativePCNext\` e cruzamento com `native/story.inc` e `native/invmirror_logic.h` em `C:\dev\Rev2CoopPlus\`.
Script reprodutivel: `tools/inspect_rev2_tables.py`.
Nenhum arquivo da pasta Steam nem de `native/` foi modificado.

---

## 1. Resumo Executivo

Os quatro binarios principais e os quatro candidatos residuais foram lidos integralmente byte a byte, com fechamento exato de tamanho em todos os parsers estruturados:

| Arquivo (relativo a `nativePCNext/`) | Tamanho | Magic / Versao | Estrutura Confirmada |
|---|---:|---|---|
| `inventory.ivt` | 7353 B | `IVT\0` / `0x00060000` | `28 + 167*43 + 4 + 7*20 = 7353 B`: 167 registros de itens + 7 receitas de crafting |
| `key_item.key` | 5932 B | `KEY\0` / `0x00010000` | `12 + 148*40 = 5932 B`: 148 IDs de itens inspecionaveis com 9 floats (transformacao 3D) |
| `soft/chara/wp/TableData/MenuWeaponParamCampaign.mwp` | 2248 B | `XFS\0` / `0x0101000f` | 5 vetores de 100 elementos (`mWeaponId`, `mDamageBase`, `mDamageBonus`, `mFireRateSequence`, `mFireRate`); 71 IDs `0x01xx` nao nulos; fecha em `2248/2248 B` |
| `soft/chara/wp/WeaponPartsTable/WeaponPartsTable.lvt` | 4436 B | `lvt1` / `ver=2` | `36 + 110*40 = 4436 B`: 8 colunas tipadas, 110 linhas (32 campanha com `f3` em `1..4`, 78 com `f3=99`) |
| `soft/chara/em/em9999/em9999_local.tbl` | 1152 B | `TBL\0` / `ver=1` | `12 + 3*380 = 1152 B`: 3 tabelas de 15 entradas (42 floats `0.4..2.0` detectados) |
| `soft/chara/sm/sm1846/laserSightTest.sdl` | 1713 B | `SDL\0` / `ver=22` | 28 entradas de teste `LaserSight_test` referenciando `$effect_N\dds\core\tx0000_BM` |
| `damage_check.gdm` | 32 B | `GDM\0` / `0x00010000` | 6 `uint32`: `(1000, 700, 350, 0, 1, 1)` |
| `sound/se/em/em_cmn/source/em_cmn_soldier_death.xsew` | 108394 B | `RIFF`/`WAVE` | MS-ADPCM (fmt=2), mono, 47992 Hz, 4-bit, chunk `data` 108220 B (~4.12 s) |

Achado critico para `p2g_classify_item` e `story.inc`:
1. **`0x02xx` (municao) e `0x03xx` (ervas/medicos) estao estruturalmente confirmados** em `inventory.ivt` por limites de stack/capacidade (`f5 ~ 1.5 * stk`), cura (`f8 = 500` / `200`) e receitas de combinacao.
2. **Desalinhamento encontrado em `0x08xx`**: o comentario em `native/story.inc:81` descreve `c == 8` como "files" (`item_unique`), mas em `inventory.ivt` todos os 6 itens `0x0800..0x0805` participam das receitas de crafting de garrafas e curativos (`0x0800, 0x0803, 0x0804, 0x0805` com `stk=5`; `0x0801, 0x0802` com `stk=1`). Eles NAO sao arquivos de texto unicos.
3. **Custom Parts (`WeaponPartsTable.lvt`) nao expoe IDs `0x05xx`/`0x06xx` diretamente**; `0x05xx` (34 itens) e `0x06xx` (2 itens) ainda exigem confirmacao em runtime (log `PutItem`/`AddItem` na F1) antes de serem liberados como instanciados em Equal Loot.
4. **Assimetria de animacoes `.lmt`**: `pl2400` (Natalia) nao possui `pl2400AcA.lmt` em `motsoft/`, apenas `pl2400KPK.lmt` (13 slots populados, identicos aos de Barry, Claire e Moira). Em `AcA.lmt`, Claire (`pl2200`) tem 18 slots populados, Barry (`pl2100`) tem 28 e Moira (`pl2300`) tem 30 (mapeamento confirmado por `native/coop3.c:464` e `native/warp.inc:272`).

---

## 2. Fatos Confirmados vs Hipoteses

### Fatos confirmados (evidencia binaria direta)
- `inventory.ivt` lista exatamente 167 itens em 10 classes (`0x00`, `0x01`, `0x02`, `0x03`, `0x04`, `0x05`, `0x06`, `0x08`, `0x09`, `0x10`, `0x11`) e 7 receitas de crafting de 20 bytes ao final do arquivo.
- `key_item.key` contem 148 IDs distintos sem duplicatas. Todo ID `0x01xx` de `key_item.key` existe em `inventory.ivt` (diferenca `KEY - IVT` para `0x01xx` = vazio). O unico ID presente em `key_item.key` e ausente em `inventory.ivt` e `0x0454`.
- `MenuWeaponParamCampaign.mwp` contem 71 IDs `0x01xx` nao nulos. Diferencas com `inventory.ivt`: `0x015b` esta apenas no `.mwp`; `0x0100`, `0x0143`, `0x0169`, `0x01fc` estao apenas no `.ivt`.
- Todos os IDs de `native/invmirror_logic.h` batem com o `.ivt`:
  - `im_infinite`: `0x0102`, `0x0136`, `0x013b`, `0x0158` (`stk=1`, `f6=1` no `.ivt`).
  - `im_is_throwable`: `0x0144..0x0149` (todos com `stk=5`, `b=(0,1,0)` no `.ivt`). Alem deles, `0x0140`, `0x0141`, `0x0142`, `0x0160`, `0x0161` tambem tem `stk=5` e `b=(0,1,0)` (nota: `0x0160` e `0x0161` sao citados no comentario de `invmirror_logic.h:264`).
  - Lanterna `0x0155`: presente no `.ivt` com `stk=1`, `f6=99` (bateria maxima) e `dmg_base=0` no `.mwp`.
- Receitas exatas de `inventory.ivt` (`0x1c2d..0x1cb9`):
  - `0x0301 + 0x0303 -> 0x0301 x3`
  - `0x0802 + 0x0301 -> 0x0304 x3`
  - `0x0802 + 0x0803 -> 0x0305 x3`
  - `0x0801 + 0x0804 -> 0x0147 x1`
  - `0x0801 + 0x0803 -> 0x0146 x1`
  - `0x0801 + 0x0805 -> 0x0149 x1`
  - `0x0801 + 0x0800 -> 0x0145 x1`
- `WeaponPartsTable.lvt` tem 110 registros de 40 bytes com 2 campos `uint8`/header e 7 campos tipados (`tag 2 = int32`, `tag 3 = float32`). Ha 32 linhas com `f3` em `1..4` (agrupadas em 18 valores distintos de `f4`: `126, 131..141, 143..148`) e 78 linhas com `f3=99` (agrupadas em `f4`: `75..78, 80, 81, 83..87, 125`).

### Hipoteses (NAO comprovadas sem `.gmd` de nomes ou runtime F1)
- Nomes exatos em ingles/portugues de cada item (ex.: se `0x0201` e pistola vs SMG, embora os stacks `45/70`, `16/24`, `64/96`, `10/15`, `6/9`, `80/120` coincidam fortemente com Pistola, Escopeta, MP, Rifle, Magnum, Fuzil de Assalto).
- Papeis exatos de `0x04xx` (5 itens no `.ivt`), `0x05xx` (34 itens no `.ivt`: 26 com `b=(0,0,1)` e 8 com `b=(0,0,0)`), `0x06xx` (`0x0601`, `0x0602`), `0x09xx` (10), `0x10xx` (14) e `0x11xx` (6). O comentario de `invmirror_logic.h:6` cita `0x601 / 0x602 records` no campo `+0x18`, sugerindo caixas de pecas ou registros parametrizados, mas isso nao prova que nao haja risco de chave de historia sem log em runtime.
- Em `WeaponPartsTable.lvt`, a hipotese mais provavel e `f3 = 1..4` = niveis de campanha, `f3 = 99` = Raid Mode, e `f0` = bitmask de classes de arma (`126 = 0b01111110`, 6 classes de arma de fogo; `30 = 0b00011110`; `104 = 0b01101000`; `8 = 0b00001000`; `4 = 0b00000100`).
- Nao foi extraido o conteudo interno dos `.arc` (`uPl2100..uPl2490` e `uPlRaidCommon.arc`, 1.925.569 B). Portanto, a existencia de animacoes de arma de fogo para Moira/Natalia dentro de `uPlRaidCommon.arc` ou dos `.arc` de corpo permanece hipotese ate a F1 em runtime.

---

## 3. Tabela de Classes e IDs (`inventory.ivt` + `key_item.key` + `mwp`)

Recomendacao para `p2g_classify_item` em `native/p2guns_logic.h`: **nao liberar classes nao comprovadas** como instanciadas em Equal Loot enquanto a F1 runtime nao confirmar nomes/comportamento.

| Classe (`id >> 8`) | Qtd IVT | Qtd KEY | Intervalo de IDs (IVT) | Campos-chave observados no `.ivt` | Categoria Real / Status | Recomendacao `p2g_classify_item` |
|---|---:|---:|---|---|---|---|
| `0x00` | 1 | 0 | `0x0000` | `stk=1`, `msg=0` | Sentinela vazio | Manter `P2G_PICK_KEY` (padrao seguro) |
| `0x01` (arremessaveis) | 11 | 10 | `0x0140..0x0142`, `0x0144..0x0149`, `0x0160..0x0161` | `stk=5`, `b=(0,1,0)`; `0x0145..0x0147, 0x0149` saidas de receita | Arremessaveis confirmados (`0x0144..0x0149` ja no codigo; `0x0140..0x0142, 0x0160..0x0161` candidatos a verificar) | Manter `0x0144..0x0149` como `P2G_PICK_THROWABLE`; validar `0x0140..0x0142, 0x0160..0x0161` na F1 |
| `0x01` (demais) | 63 | 56 | `0x0100..0x013b`, `0x0143`, `0x014a..0x015a`, `0x0169..0x0178`, `0x01fc` | `stk=1`; `f6` = carregador/bateria (`0x0155` `f6=99`); `0x0102/0x0136/0x013b/0x0158` infinitos | Armas, facas e ferramentas de suporte (confirmado via `.mwp`) | Manter `P2G_PICK_WEAPON` |
| `0x02` | 10 | 6 | `0x0201..0x020a` | `0x0201` (45/70), `0x0202` (16/24), `0x0203` (64/96), `0x0204` (10/15), `0x0205` (6/9), `0x0206` (90/0), `0x0207` (90/0), `0x0208` (1/0), `0x0209` (30/0), `0x020a` (80/120) | **Municao confirmada** (`f5` = capacidade ampliada ~1.5x) | Seguro classificar `0x02` como `P2G_PICK_AMMO` (validar `0x0208` caso seja item especial) |
| `0x03` | 5 | 5 | `0x0301..0x0305` | `0x0301` (`stk=3, f8=500`), `0x0302` (`stk=1`), `0x0303` (`stk=1`), `0x0304` (`stk=6, f8=200, b=(1,0,0)`), `0x0305` (`stk=6`) | **Ervas e curativos confirmados** (cura em `f8` + 3 receitas) | Seguro classificar `0x03` como `P2G_PICK_HERB` |
| `0x04` | 5 | 6 | `0x0401..0x0405` (+ `0x0454` no `.key`) | `stk=1`, `msg=500..504`, `b=(0,0,0)` | `story.inc` trata como Key Items; precisa validacao F1 | Manter `P2G_PICK_KEY` |
| `0x05` | 34 | 33 | `0x0501..0x0526`, `0x0550..0x0557` | `stk=1`; `0x0501..0x0526` tem `b=(0,0,1)` (26 itens); `0x0550..0x0557` tem `b=(0,0,0)` (8 itens) | **Nao comprovado**: pode conter Custom Parts e/ou chaves/reliquias | Manter `P2G_PICK_KEY` ate confirmar em F1 runtime |
| `0x06` | 2 | 2 | `0x0601..0x0602` | `stk=1`, `msg=300..301`; `invmirror_logic.h:6` cita `+0x18 (0x601 / 0x602 records)` | **Hipotese**: caixas de Custom Parts / ferramenta | Manter `P2G_PICK_KEY` ate confirmar em F1 runtime |
| `0x08` | 6 | 6 | `0x0800..0x0805` | `0x0800/0x0803/0x0804/0x0805` (`stk=5`); `0x0801/0x0802` (`stk=1`); todos usados nas receitas | **Materiais de crafting confirmados** (contradiz comentario "files" em `story.inc:81`) | Revisar `story.inc` `item_unique()` (NAO assumir `0x08` como file unico); manter `P2G_PICK_KEY` ou criar categoria propria apos F1 |
| `0x09` | 10 | 10 | `0x0900..0x0905`, `0x0920..0x0923` | `stk=1`, `msg=800..823` | Nao comprovado (chaves/arquivos/colecionaveis) | Manter `P2G_PICK_KEY` |
| `0x10` | 14 | 14 | `0x1000..0x1009`, `0x1010..0x1013` | `stk=1`, `msg=900..913` | Nao comprovado (chaves/arquivos/colecionaveis) | Manter `P2G_PICK_KEY` |
| `0x11` | 6 | 0 | `0x1100..0x1105` | `stk=1`, `msg=1000..1005`; `0x1100` tem `b=(0,0,1)` | Nao comprovado (ausente em `key_item.key`) | Manter `P2G_PICK_KEY` |

### Detalhe de Municao (`0x02xx`) e Ervas/Curativos (`0x03xx`) no `inventory.ivt`

| ID | `msg` | `stk` (padrao) | `f5` (ampliado) | `f8` (cura) | `b` | Notas binarias / receitas |
|---|---:|---:|---:|---:|---|---|
| `0x0201` | 100 | 45 | 70 | 0 | `(0,0,0)` | Padrao de stack/bolsa de municao |
| `0x0202` | 101 | 16 | 24 | 0 | `(0,0,0)` | `16 * 1.5 = 24` |
| `0x0203` | 102 | 64 | 96 | 0 | `(0,0,0)` | `64 * 1.5 = 96` |
| `0x0204` | 103 | 10 | 15 | 0 | `(0,0,0)` | `10 * 1.5 = 15` |
| `0x0205` | 104 | 6 | 9 | 0 | `(0,0,0)` | `6 * 1.5 = 9` |
| `0x0206` | 105 | 90 | 0 | 0 | `(0,0,0)` | Sem multiplicador `f5` |
| `0x0207` | 106 | 90 | 0 | 0 | `(0,0,0)` | Sem multiplicador `f5` |
| `0x0208` | 107 | 1 | 0 | 0 | `(0,0,0)` | Verificar antes de escalar stack |
| `0x0209` | 108 | 30 | 0 | 0 | `(0,0,0)` | Sem multiplicador `f5` |
| `0x020a` | 115 | 80 | 120 | 0 | `(0,0,0)` | `80 * 1.5 = 120` |
| `0x0301` | 200 | 3 | 0 | 500 | `(0,0,0)` | Cura 500; receita `0x0301 + 0x0303 -> 0x0301 x3` |
| `0x0302` | 201 | 1 | 0 | 0 | `(0,0,0)` | Verificar uso na F1 |
| `0x0303` | 202 | 1 | 0 | 0 | `(0,0,0)` | Ingrediente de `0x0301 + 0x0303 -> 0x0301 x3` |
| `0x0304` | 203 | 6 | 0 | 200 | `(1,0,0)` | Cura 200; receita `0x0802 + 0x0301 -> 0x0304 x3` |
| `0x0305` | 204 | 6 | 0 | 0 | `(0,0,0)` | Receita `0x0802 + 0x0803 -> 0x0305 x3` |

### Sub-faixas de Armas de Campanha (`MenuWeaponParamCampaign.mwp`)

| Faixa de ID | Qtd | `dmg_base` | `f6` (`.ivt`) | Classe provavel |
|---|---:|---|---|---|
| `0x0101`, `0x0102`, `0x0105..0x0109` | 7 | `0..60` | `1, 9, 14` | Pistolas (inclui `0x0102` infinita) |
| `0x010c..0x010d`, `0x010f..0x0110` | 4 | `45..50` | `2, 3, 5` | Escopetas |
| `0x0115..0x0118` | 4 | `20..70` | `40, 100` | Submetralhadoras / MPs |
| `0x011c..0x011e` | 3 | `25..30` | `30, 60` | Rifles de assalto |
| `0x0125..0x0128` | 4 | `350..500` | `5, 10` | Rifles de precisao |
| `0x012c..0x0130` | 5 | `100..2000` | `6` | Magnums |
| `0x0135..0x0136`, `0x013a..0x013b` | 4 | `0, 300, 30000` | `1, 10` | Especiais (`0x0136`, `0x013b` infinitas) |
| `0x0140..0x0142`, `0x0144..0x0149`, `0x0160..0x0161` | 11 | `0` | `1` (`stk=5`) | Arremessaveis / bombas |
| `0x014a..0x0150`, `0x015a..0x015b` | 9 | `0..10` | `1` | Facas / corpo-a-corpo |
| `0x0155..0x0159` | 5 | `0, 80` | `1, 30, 99` | Ferramentas (`0x0155` lanterna, `0x0158` infinita) |
| `0x016a..0x0178` | 15 | `5..20` | `9` | Variantes extras / bonus (`msg=5000..6040`) |

### Resumo de `WeaponPartsTable.lvt`
- 32 linhas de campanha (`f3` em `1..4`) distribuidas em 18 grupos `f4`: `0x7e` (2 niveis), `0x83` (4), `0x84` (3), `0x85` (3), `0x86` (2), `0x87` (1), `0x88` (2), `0x89` (2), `0x8a` (2), `0x8b` (1), `0x8c` (1), `0x8d` (2), `0x8f` (2), `0x90..0x94` (1 cada).
- 78 linhas com `f3 = 99` (12 grupos `f4`: `0x4b..0x4e, 0x50, 0x51, 0x53..0x57, 0x7d`).
- Nenhuma coluna carrega IDs `0x05xx`/`0x06xx` diretamente; o vinculo entre item de pickup e linha da tabela precisa ser confirmado via runtime na F1 (provavelmente usando o campo `+0x18` da entrada de inventario).

---

## 4. Comparativo de Animacoes `.lmt` (`motsoft/`)

Todos os arquivos encontrados sao `LMT\0` versao `67`. Mapeamento de familias confirmado em codigo (`native/coop3.c:464`: `uPl2210 = Claire`, `uPl2310 = Moira`; `native/warp.inc:272`: `uPl2240 = familia Claire`; `pl2100 = Barry` e `pl2400 = Natalia`).

| Personagem | Pasta | `AcA.lmt` (tamanho / slots / populados) | `KPK.lmt` (tamanho / slots / populados) |
|---|---|---|---|
| Barry | `pl2100` | 237932 B / 252 / **28** | 77772 B / 21 / **13** |
| Claire | `pl2200` | 171904 B / 240 / **18** | 55652 B / 21 / **13** |
| Moira | `pl2300` | 238664 B / 242 / **30** | 67032 B / 21 / **13** |
| Natalia | `pl2400` | **AUSENTE** | 58828 B / 23 / **13** |

Comparacao dos indices populados:
- **`KPK.lmt`**: identicos nos 4 personagens: `[0, 1, 2, 3, 6, 7, 8, 15, 16, 17, 18, 19, 20]` (13 slots comuns). Natalia tem 2 slots vazios extras (`23` contra `21`).
- **`AcA.lmt`**: apenas **8 slots** comuns entre Barry, Claire e Moira: `[200, 201, 204, 205, 230, 231, 232, 233]`.
  - Presentes em Barry (`pl2100`) e vazios/ausentes em Claire (`pl2200`): **12 slots**: `[34, 35, 36, 37, 38, 39, 246, 247, 248, 249, 250, 251]`.
  - Presentes em Claire (`pl2200`) e vazios/ausentes em Barry (`pl2100`): **2 slots**: `[206, 207]`.
  - Presentes em Moira (`pl2300`) e vazios/ausentes em Claire (`pl2200`): **20 slots**: `[146, 147, 174..181, 186..191, 212, 213, 240, 241]`.
- Impacto pratico para F3:
  - Como `pl2400AcA.lmt` **nao existe** em `soft/chara/pl/pl2400/motsoft/`, o mod NAO deve presumir que Natalia tenha animacoes de acao de arma de fogo nessa pasta solta.
  - Moira (`pl2300AcA.lmt`) possui **MAIS** slots populados que Claire (`30` contra `18`, diferenca de 20 slots exclusivos em Moira e 8 comuns). Ou seja, em `motsoft/` o gargalo de cobertura `AcA.lmt` nao e Moira ter menos slots que Claire, mas sim quais bancos de arma/recarga efetivamente existem nos `.arc` de personagem e de Raid Mode.
  - `arc/DX9NEXT/uPlRaidCommon.arc` (1.925.569 B) e os pacotes `uPl2100..uPl2490` existem na instalacao Steam; a F1 precisa verificar se os bancos `.lmt` de tiro/recarga de Moira e Natalia sao carregados desses `.arc` (Raid Mode) em runtime ou se exigem redirecionamento de motion bank.

---

## 5. Avaliacao dos Candidatos Residuais

| Candidato | O que e (evidencia) | Veredito | Justificativa objetiva |
|---|---|---|---|
| `soft/chara/em/em9999/em9999_local.tbl` (1152 B) | Tabela `TBL\0` com 3 blocos x 15 registros contendo 42 multiplicadores float entre `0.4` e `2.0`. | **NAO trazer** | Tabela generica/teste de inimigo `em9999` (multiplicadores de dano por regiao/dificuldade). O mod ja escala HP de inimigo em C (`p2g_scale_enemy_hp`); nao agrega valor e arrisca conflito com tabelas reais. |
| `soft/chara/sm/sm1846/laserSightTest.sdl` (1713 B) | `SDL\0` de teste (`LaserSight_test`, campos `mLaserPos`, `mLaserTar`, `mRadius`, `mbDrawLaser`, textura `$effect_N\dds\core\tx0000_BM`). | **Opcional apenas como referencia visual (F3)** | Util apenas como referencia de parametros/textura caso a mira laser de P2 precise ser desenhada manualmente na F3. Nao empacotar o `.sdl` de teste diretamente no mod final. |
| `damage_check.gdm` (32 B) | `GDM\0` com 6 inteiros: `(1000, 700, 350, 0, 1, 1)`. | **NAO trazer** | Arquivo minusculo de debug/limiares de dano residual sem strings ou metadados; nao deve ser redistribuido nem alterado sem entender exatamente qual consumidor le esse arquivo. |
| `sound/se/em/em_cmn/source/em_cmn_soldier_death.xsew` (108394 B) | Audio RIFF/WAVE MS-ADPCM mono 47992 Hz, ~4.12 s. | **NAO trazer** | Efeito sonoro comum de morte de soldado (`em_cmn`). Nao tem relacao com armas de P2, bancada, Equal Loot ou sync de co-op. |

---

## 6. Proximos Passos Recomendados para F1 Runtime / F3 / F4

1. **Para `@p2guns-core` (F4)**: seguro promover apenas `0x02xx` -> `P2G_PICK_AMMO` (observando `0x0208` com `stk=1`) e `0x03xx` -> `P2G_PICK_HERB` se desejar refinar agora. **Manter `0x04xx`, `0x05xx`, `0x06xx`, `0x08xx`, `0x09xx`, `0x10xx`, `0x11xx` como `P2G_PICK_KEY` (compartilhado/seguro)** ate a F1 confirmar em runtime o log `PutItem`/`AddItem` de cada classe (especialmente `0x05xx` e `0x0601`/`0x0602`).
2. **Atencao futura em `story.inc` (fora deste escopo)**: revisar a regra `item_unique()` que trata `c == 8` como item unico; `0x0800..0x0805` sao materiais de crafting empilhaveis (`stk=5` em 4 deles), nao arquivos de texto.
3. **Na F1 runtime**:
   - Confirmar nomes reais (ou IDs no log `PutItem`) para `0x0208`, `0x0302`, `0x0401..0x0405`, `0x0501..0x0557`, `0x0601..0x0602`, `0x09xx`, `0x10xx`, `0x11xx`.
   - Verificar `0x0140..0x0142` e `0x0160..0x0161` como arremessaveis adicionais (`stk=5` no `.ivt`).
   - Verificar em memoria quais `.lmt` Moira (`pl2300`) e Natalia (`pl2400`) recebem quando `uPlRaidCommon.arc` ou armas estao ativos.
