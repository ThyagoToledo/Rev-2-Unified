# F1 Deep Dive: MT Framework ARC/LMT Banks, uSm1857 Workbench, and Pending Item IDs

Autor: ThyagoToledo
Escopo: inspecao estritamente read-only de arquivos `.arc` (MT Framework `ARC\0` v7, entradas zlib) em `E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\nativePCNext\arc\DX9NEXT\` e cruzamento com `inventory.ivt`, `MenuWeaponParamCampaign.mwp`, `key_item.key` e `native/objsync_logic.h` / `native/invmirror_logic.h`.
Script reprodutivel: `tools/inspect_arc_lmt.py`.
Zero arquivos modificados na pasta Steam ou em `native/`.

---

## 1. Resumo Executivo (Descobertas-Chave para F3 e F4)

1. **`pl2400AcA.lmt` NAO esta ausente do jogo**: ele esta empacotado dentro de `uPl2400.arc`, `uPl2450.arc` e `uPl2490.arc` sob o caminho `soft\chara\pl\pl2000\motsoft\pl2400AcA` (1.029.696 B, 248 slots, 118 populados, 26.671 frames, SHA-256 `30f9245c6e...`). Apenas o arquivo solto em `soft\chara\pl\pl2400\motsoft\` nao existe.
2. **Moira (`uPl2300.arc`, `uPl2310.arc`, `uPl2340.arc`, `uPl2350.arc`) ja carrega exatamente os mesmos 7 bancos compartilhados `pl2000*` de Barry (`uPl2100.arc`) e Claire (`uPl2200.arc`), byte a byte identicos (mesmo SHA-256)** - incluindo `pl2000WhA` (25 pop) e `pl2000WrA` (25 pop). As restricoes de arma de fogo de Moira NAO sao falta de `.lmt` no `.arc` de personagem.
3. **Natalia (`uPl2400.arc`, `uPl2450.arc`, `uPl2490.arc`) NAO possui `pl2000WhA` nem `pl2000WrA`**: seus arquivos contem 6 `.lmt` em vez de 8, substituindo `DmA`, `BhA` e `ChA` por versoes proprias `pl2400*` (proporcao/esqueleto distintos). Todos os 20 `.arc` de personagens Raid Mode (`uPl3110..uPl5520`) incluem `pl2000WhA` e `pl2000WrA`.
4. **Os bancos `.lmt` especificos de tiro e recarga por classe de arma vivem nos arquivos `uWp*.arc`**, NAO em `uPl*.arc` nem em `uPlRaidCommon.arc`. Exemplo: `uWp0100.arc` (`pl2000HgA`, 45 pop), `uWp0200.arc` (`pl2000SgA`, 50 pop), `uWp0300.arc` (`pl2000MpA`, 49 pop), `uWp0400.arc` (`pl2000ArA`, 50 pop), `uWp0500.arc` (`pl2000RfA`, 51 pop), `uWp0600.arc` (`pl2000MgA`, 46 pop), `uWp0710.arc` (`pl2000BgA`, 47 pop), `uWp1100.arc` (`pl2000RlA`, 51 pop).
5. **`uPlRaidCommon.arc` (1.925.569 B, 35 entradas, 10 `.lmt`)** contem `pl2200AcA` (identico ao de `uPl2200.arc`), `pl2000TwA`/`pl2000CTw` (identicos aos de `uWp0950`/`uWp1000`) e 7 mini-bancos de skills Raid (`pl2000Skl000..012`, 2 slots cada). Ele NAO contem bancos de armas de fogo.
6. **`uSm1857.arc` (bancada `uSmRemodelTable`)** tem 10 entradas e zero `.lmt`. A trava conhecida de crash em `cSmRemodelTableAction::Start` (`0x7FF910`, `native/objsync_logic.h:33`) e puramente logica/runtime.
7. **IDs pendentes**: `0x0140..0x0142` e `0x0160..0x0161` tem assinatura identica aos arremessaveis `0x0144..0x0149` no `.ivt` e `.mwp` (e `0x0160`/`0x0161` ja sao citados como throwables em `native/invmirror_logic.h:443`), enquanto `0x0208` e `0x0302` permanecem nao confirmados ate log `PutItem` na F1 runtime.

---

## 2. Formato `.arc` Confirmado

Todos os `.arc` auditados usam `ARC\0` versao `7`:
- Header: `magic[4]`, `uint16 version (7)`, `uint16 entry_count`.
- Cada entrada (80 bytes): `char path[64]` (ASCII null-terminated, sem extensao), `uint32 type_hash` (`0x76820D81` = `.lmt`), `uint32 zsize`, `uint32 raw_usize` (`usize = raw_usize & 0x1FFFFFFF`, `flags = raw_usize >> 29`), `uint32 offset`.
- Payloads `.lmt` descomprimem via `zlib.decompress` com igualdade exata `len(out) == usize`.

---

## 3. Conteudo `.lmt` dos Arquivos `uPl*` Auditados

### 3.1 `uPlRaidCommon.arc` (1.925.569 B, 35 entradas, 10 `.lmt`)
| `.lmt` interno | Tamanho (B) | Slots | Populados | Frames |
|---|---:|---:|---:|---:|
| `pl2200\motsoft\pl2200AcA` | 171904 | 240 | 18 | 11066 |
| `pl2000\motsoft\pl2000TwA` | 52084 | 170 | 18 | 1012 |
| `pl2000\motsoft\pl2000CTw` | 66436 | 170 | 18 | 2190 |
| `pl2000\motsoft\pl2000Skl000` | 16496 | 2 | 2 | 238 |
| `pl2000\motsoft\pl2000Skl002` | 30888 | 2 | 2 | 402 |
| `pl2000\motsoft\pl2000Skl004` | 17548 | 2 | 2 | 372 |
| `pl2000\motsoft\pl2000Skl006` | 44548 | 2 | 2 | 702 |
| `pl2000\motsoft\pl2000Skl008` | 15996 | 2 | 2 | 382 |
| `pl2000\motsoft\pl2000Skl010` | 13516 | 2 | 2 | 152 |
| `pl2000\motsoft\pl2000Skl012` | 21092 | 2 | 2 | 452 |

### 3.2 Barry, Claire e Moira (`uPl2100`, `uPl2200`, `uPl2300`, `uPl2310`)
Todos os 4 arquivos carregam exatamente **8 `.lmt`**, sendo 7 bancos `pl2000*` com **SHA-256 byte-a-byte identico**:

| `.lmt` interno | Tamanho (B) | SHA-256 (prefixo 10 hex) | Slots | Populados | Frames |
|---|---:|---|---:|---:|---:|
| `pl2000AcA` | 846224 | `1fa3cbae1d` | 210 | 142 | 22080 |
| `pl2000DmA` | 1631704 | `3a7a8269ec` | 238 | 174 | 31768 |
| `pl2000BoC` | 49044 | `7d8c09bd87` | 44 | 12 | 1952 |
| `pl2000BhA` | 473464 | `e56215e74e` | 254 | 105 | 13203 |
| `pl2000ChA` | 337568 | `6632efe57e` | 256 | 85 | 10125 |
| `pl2000WhA` | 119792 | `0b8febf0fa` | 202 | 25 | 2251 |
| `pl2000WrA` | 101932 | `126d0e25b1` | 202 | 25 | 2251 |

Banco especifico por personagem (8o `.lmt`):
- `uPl2100.arc` (Barry): `pl2100AcA` (237932 B, `b350158773`, 252 slots, **28 pop**, 15940 frames)
- `uPl2200.arc` (Claire): `pl2200AcA` (171904 B, `11bd0812dd`, 240 slots, **18 pop**, 11066 frames)
- `uPl2300.arc` e `uPl2310.arc` (Moira): `pl2300AcA` (238664 B, `e7861f4215`, 242 slots, **30 pop**, 9550 frames)

Tambem confirmado por varredura rapida: `uPl2140/2150/2160`, `uPl2210/2240/2250/2260/2270` e `uPl2340/2350` contem exatamente os mesmos 8 nomes de `.lmt`. Os arquivos `uPl*HandLeft.arc` / `uPl*HandRight.arc` contem **0 `.lmt`**.

### 3.3 Natalia (`uPl2400.arc`, `uPl2450.arc`, `uPl2490.arc`)
Todos os 3 arquivos de Natalia tem **6 `.lmt` com SHA-256 identicos entre si**:

| `.lmt` interno | Tamanho (B) | SHA-256 (prefixo 10 hex) | Slots | Populados | Frames | Igual a Moira/Claire/Barry? |
|---|---:|---|---:|---:|---:|---|
| `pl2000AcA` | 846224 | `1fa3cbae1d` | 210 | 142 | 22080 | Sim (identico) |
| `pl2400AcA` | 1029696 | `30f9245c6e` | 248 | 118 | 26671 | Nao (especifico Natalia) |
| `pl2400DmA` | 1572240 | `5e03386f1c` | 238 | 168 | 31758 | Nao (especifico Natalia) |
| `pl2000BoC` | 49044 | `7d8c09bd87` | 44 | 12 | 1952 | Sim (identico) |
| `pl2400BhA` | 778436 | `995b748c7e` | 256 | 121 | 17581 | Nao (especifico Natalia) |
| `pl2400ChA` | 375696 | `45adf1f382` | 256 | 76 | 10986 | Nao (especifico Natalia) |
| `pl2000WhA` | -- | -- | -- | -- | -- | **AUSENTE** |
| `pl2000WrA` | -- | -- | -- | -- | -- | **AUSENTE** |

Nota sobre Raid Mode: todos os 20 `.arc` de corpo `uPl3110..uPl5520` (incluindo `uPl3500.arc`, que tem apenas 7 `.lmt` sem `AcA` proprio) incluem **`pl2000WhA` e `pl2000WrA`**.

---

## 4. Onde Vivem os `.lmt` de Armas e Recarga (`uWp*.arc`)

Os bancos de animacao de arma em si (tanto do modelo da arma quanto do personagem `pl2000*` empunhando/mirando/atirando/agachado/recarregando) estao empacotados dentro de cada `uWp*.arc`:

| Arquivo | `.lmt` internos (`slots/populados`) |
|---|---|
| `uWp0100.arc` | `wp0100HgM (8/8)`, `pl2000HgA (202/45)`, `pl2000Hg1 (11/1)` |
| `uWp0200.arc` | `wp0200SgM (7/2)`, `pl2000SgA (202/50)`, `pl2000CSg (202/34)`, `pl2000Sg1 (11/1)` |
| `uWp0300.arc` | `wp0300MpM (7/2)`, `pl2000MpA (202/49)`, `pl2000CMp (170/20)`, `pl2000Mp1 (11/1)` |
| `uWp0400.arc` | `wp0400ArM (7/2)`, `pl2000ArA (202/50)`, `pl2000CAr (202/34)`, `pl2000Ar1 (11/1)` |
| `uWp0500.arc` | `wp0500RfM (7/3)`, `pl2000RfA (202/51)`, `pl2000CRf (202/35)`, `pl2000Rf1 (12/2)` |
| `uWp0600.arc` | `wp0600MgM (9/3)`, `pl2000MgA (202/46)`, `pl2000CMa (244/31)`, `pl2000Mg1 (13/2)` |
| `uWp0710.arc` | `wp0710BgM (12/5)`, `pl2000BgA (202/47)`, `pl2000CbG (202/31)`, `pl2000Bg1 (11/1)` |
| `uWp0800.arc` | `wp0800 (1/1)` |
| `uWp0950.arc` / `uWp1000.arc` | `pl2000TwA (170/18)`, `pl2000CTw (170/18)` |
| `uWp1100.arc` | `pl2000RlA (202/51)`, `pl2000CRl (202/35)` |
| `uWp1200.arc` | `pl2000CrA (128/8)`, `pl2000CcR (122/2)` |
| `uWp1400..1460.arc`, `uWp1510.arc`, `uWp1610..1710.arc`, `uWp3000.arc` | **0 `.lmt`** |
| `uWp1500.arc` | `wp1500GrA` |
| `uWp1600.arc` | `wp10900EMA`, `pl2000TrH` |
| `uWp1800.arc` | `pl2000NcT (44/28)`, `wp1800NuA (6/6)` |

Impacto pratico para F3:
- **Moira** tem risco baixo de animacao: possui todos os 7 bancos `pl2000*` (incluindo `WhA`/`WrA`), e os `uWp*.arc` ja carregam `pl2000HgA`/`SgA`/`MpA`/`ArA`/`RfA`/`MgA` etc.
- **Natalia** exige cautela tecnica: como ela nao carrega `pl2000WhA`/`pl2000WrA` e usa `pl2400DmA`/`BhA`/`ChA`/`AcA` proprios (com proporcao corporal menor), o modo `P2G_MODE_COMPACT` primeiro (pistola/SMG) continua sendo a decisao mais segura, exigindo teste visual e verificacao de retargeting/clipping em F1/F3 runtime antes de liberar `P2G_MODE_FULL`.

---

## 5. Analise de `uSm1857` (Bancada de Armas)

Arquivos encontrados em `nativePCNext`:
- `arc\DX9NEXT\uSm1857.arc` (1.086.445 B, 10 entradas, **0 `.lmt`**):
  - 3 texturas (`sm1771_00_BM`, `_MM`, `_NUKI`), `sm1857.mod`, `sm1857.mfx`, `sm1857.ean`, `sm1857.e2d`.
  - `soft\chara\sm\sm1857\hit\sm1857` (952 B, `XFS\0` - mesmo tamanho e strings do arquivo solto `soft\chara\sm\sm1857\hit\sm1857.ahs`): zona de interacao `access` com campos `CheckAngle`, `CheckRange`, `CheckToward`, `AngleFlag`, `TowardFlag`, `mpZone`.
  - `data\chara\sm\sm1857\sm1857_h00` (1158 B, `SBC\xff`) e `sm1857_e00` (5492 B, `SBC\xff`): malhas BVH de colisao.
- Cruzamento com codigo (`native/objsync_logic.h:33,63,90,111` e `native/door.inc:301`):
  - `uSm1857` pertence a classe `uSmRemodelTable` (`OS_REMODEL_OP`).
  - O crash reportado em v0.3.6 (`AV exe+2fcdb0`, leitura em `0x790C`) ocorre em `cSmRemodelTableAction::Start` (`0x7FF910`) quando um `ChangeAction` nu e aplicado sem usuario (`action+0xC`) com a sessao de rede nativa desligada (`Net_IsInSession` = false).
  - Nao ha dependencia de animacoes `.lmt` proprias da bancada; a solucao F4 deve manter `OS_REMODEL_OP` bloqueado para replay de `ChangeAction` nu e sincronizar apenas o lock transacional (`p2g_bench_tx_t`) + inventario/pecas.

---

## 6. Referencias dos IDs Pendentes (`0x0208`, `0x0302`, `0x0140..0x0142`, `0x0160..0x0161`)

| ID | `inventory.ivt` (`msg`, `b`, `stk`, `f5`, `f6`, `f8`, `flags`) | `.mwp` (`dmg_base`/`bonus`/`fr_seq`/`rate`) | `key_item.key` | Status / Recomendacao |
|---|---|---|---|---|
| `0x0140` | `900, 0, 5, 0, 1, 0, (0,1,0)` | `0 / 0 / 1000.0 / 1.000` | Sim | Mesma assinatura exata dos arremessaveis `0x0144..0x0149`. Candidato a `P2G_PICK_THROWABLE`, validar em F1 runtime (`PutItem`). |
| `0x0141` | `910, 65, 5, 0, 1, 0, (0,1,0)` | `0 / 0 / 1000.0 / 1.000` | Sim | Mesma assinatura exata dos arremessaveis. Validar em F1 runtime. |
| `0x0142` | `920, 66, 5, 0, 1, 0, (0,1,0)` | `0 / 0 / 1000.0 / 1.000` | Nao | Mesma assinatura exata dos arremessaveis, ausente no `.key`. Validar em F1 runtime. |
| `0x0160` | `1000, 80, 5, 0, 1, 0, (0,1,0)` | `0 / 0 / 1000.0 / 1.000` | Sim | **Ja citado como throwable** em `native/invmirror_logic.h:443` (`ids 0x144..0x149, 0x160, 0x161`). Candidato forte a `P2G_PICK_THROWABLE` (apos confirmar no `PutItem` se aparece na campanha). |
| `0x0161` | `1010, 81, 5, 0, 1, 0, (0,1,0)` | `0 / 0 / 1000.0 / 1.000` | Sim | **Ja citado como throwable** em `native/invmirror_logic.h:443`. Mesma situacao de `0x0160`. |
| `0x0208` | `107, 108, 1, 0, 1, 0, (0,0,0)` | N/A | Nao | `stk=1`, `f5=0`, ausente no `.key`. **NAO liberar** como `P2G_PICK_AMMO`; manter `P2G_PICK_KEY` ate log F1 runtime. |
| `0x0302` | `201, 202, 1, 0, 1, 0, (0,0,0)` | N/A | Sim | `stk=1`, `f8=0`, presente no `.key`. **NAO liberar** como `P2G_PICK_HERB`; manter `P2G_PICK_KEY` ate log F1 runtime. |

Nota: para `@p2guns-core`, `0x0208` e `0x0302` devem permanecer em `P2G_PICK_KEY` (decisao atual correta). `0x0160`/`0x0161` e `0x0140..0x0142` podem permanecer em `P2G_PICK_WEAPON` (compartilhado/seguro) ate a F1 confirmar via `PutItem` quais ocorrem de fato como pickup de campanha.

---

## 7. Hipoteses Restantes (Requerem Teste Runtime F1/F3)
- Como `pl2400` (Natalia) se comporta ao aplicar `pl2000HgA`/`SgA`/`MpA` (e falta de `pl2000WhA`/`pl2000WrA` em memoria).
- Qual funcao de `uPl` / `uWp` bloqueia Moira e Natalia de equipar armas de fogo em campanha (provavelmente check de tabela/personagem em codigo, nao ausencia de `.lmt` no caso de Moira).
- Nomes reais in-game e uso de `0x0208`, `0x0302`, `0x0140..0x0142`, `0x0160..0x0161`.
