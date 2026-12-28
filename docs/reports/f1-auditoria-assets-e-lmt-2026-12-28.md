---
tags: [resident-evil, revelations-2, f1, auditoria, assets, lmt, moira, natalia, armas]
updated: 2026-12-28
author: ThyagoToledo
---

# F1 - Auditoria Read-Only de Assets, `.lmt` e Candidatos Nao Utilizados

Data: 2026-12-28.
Script reprodutivel (fora do OneDrive): `C:\dev\Rev-2-Unified\tools\audit_assets.py`.
Saida bruta JSON: `C:\dev\Rev-2-Unified\docs\asset_audit.json`.

Fonte inspecionada (estritamente read-only): `E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2\nativePCNext\`.

---

## 1. Modelos Base de Personagem (`arc\DX9NEXT\uPl*.arc`)

Total de `38` arquivos base (excluindo `Hand`, `Head`, `Voice`, `Gesture`):
- **Barry:** `uPl2100.arc`, `uPl2140.arc`, `uPl2150.arc`, `uPl2160.arc`
- **Claire:** `uPl2200.arc`, `uPl2210.arc`, `uPl2240.arc`, `uPl2250.arc`, `uPl2260.arc`, `uPl2270.arc`
- **Moira:** `uPl2300.arc`, `uPl2310.arc`, `uPl2340.arc`, `uPl2350.arc`
- **Natalia:** `uPl2400.arc`, `uPl2450.arc`, `uPl2490.arc`
- **Outros/Raid/DLC:** `uPl3110..3740`, `uPl5000..5520`, **`uPlRaidCommon.arc`**

## 2. Bancos de Movimento (`.lmt`) e Configuracoes em `soft\chara\pl\`

| Personagem | Pasta | Arquivos encontrados | Observacao tecnica |
| --- | --- | --- | --- |
| Barry | `pl2100` | `pl2100.aem`, `pl2100.cos`, `pl2100.jex`, `motsoft\pl2100AcA.lmt` (`237,932` B), `motsoft\pl2100KPK.lmt` (`77,772` B) | Conjunto completo com `AcA.lmt` e `KPK.lmt` |
| Claire | `pl2200` | `pl2200.aem`, `pl2200.jex`, `motsoft\pl2200AcA.lmt` (`171,904` B), `motsoft\pl2200KPK.lmt` (`55,652` B) | Conjunto completo com `AcA.lmt` e `KPK.lmt` |
| **Moira** | `pl2300` | `pl2300.aem`, `pl2300.cos`, **`motsoft\pl2300AcA.lmt` (`238,664` B)**, **`motsoft\pl2300KPK.lmt` (`67,032` B)** | Ja possui `AcA.lmt` e `KPK.lmt` maiores que os da Claire! (e ausencia apenas de `pl2300.jex` em `soft\`, possivelmente dentro do `.arc`) |
| **Natalia** | `pl2400` | `pl2400.aem`, `pl2400.cos`, `pl2400.jex`, **`motsoft\pl2400KPK.lmt` (`58,828` B)** | **Achado critico:** `pl2400AcA.lmt` **nao esta solto** em `soft\chara\pl\pl2400\motsoft\` — verificar dentro de `uPl2400.arc` / `uPl2450.arc` / `uPlRaidCommon.arc` com ARCtool na proxima etapa |
| Comum | `plcommon` | `Player.plm` (`26,704` B), `PlayerAI.aim` (`6,560` B), `PlayerSkillCampaignTable.lvt` (`3,289` B), `pl_common_mot.des` (`812` B), `pl_common.qcm` (`107,870` B), `hit\plcommon.{atk,hgm,hit}` | Centro das tabelas de player/skill/movimento comum |

## 3. Tabelas de Armas e Pecas Customizadas

- **`75` arquivos `uWp*.arc`** em `arc\DX9NEXT\` (incluindo `uWp0000..uWp0610` e demais).
- **`54` arquivos de tabela** em `soft\chara\wp\`:
  - **`TableData\MenuWeaponParamCampaign.mwp`** (`2,248` B) — parametros de arma da campanha!
  - **`WeaponPartsTable\WeaponPartsTable.lvt`** (`4,436` B) — tabela de pecas customizadas!
  - Arquivos `.pwp` por arma (`wp0010.pwp`..`wp0620.pwp` e seguintes, `438` B cada).
- Em `soft\raid\pl\`: `playerLevel.lvt`, `RaidEquipOpenLvTable.lvt`, `RaidPlayerMeleeAttackPowerTable.lvt`, `RaidPlayerSkillAttackPowerTable.lvt`, `RaidSkillLearningLvTable.lvt` e `skill\PlayerSkillFixParam_*.lvt`.

## 4. Candidatos a Conteudo de Teste / Residual / Descartado

| Arquivo / Pasta | Tamanho / Estrutura | Classificacao atual |
| --- | --- | --- |
| `soft\chara\em\em9999\em9999_local.tbl` | `1,152` B | Candidato de teste/dummy (verificar uso em runtime) |
| `soft\chara\sm\sm1846\laserSightTest.sdl` | `1,713` B | Teste de mira a laser (verificar utilidade para armas P2) |
| `sound\se\em\em_cmn\source\em_cmn_soldier_death.xsew` | `108,394` B | Audio residual (confirmar se e usado no Raid ou campanha) |
| `damage_check.gdm` | `32` B | Marcador/parametro de teste de dano |
| `soft\stage\s0001..s0007`, `s0060..s0062`, `s0071` | 1 arquivo `.stp` cada (exceto `s0061` com `.cap` + `.stp`) | **Nao sao fases completas cortadas** — sao stubs de spawn/startpoint; pendente checar se algum carrega sala de teste ou menu |

## 5. Proximo Passo de F1

Apos fechar o build verde da **F0** (`C:\dev\Rev-2-Unified\`), abrir copia local do jogo em modo controlado com `r2console.py` / `x32dbg` para mapear:
1. Onde `MenuWeaponParamCampaign.mwp` e `WeaponPartsTable.lvt` sao lidos em memoria.
2. Qual flag bloqueia **Moira** (`uPl2300/2310`) e **Natalia** (`uPl2400`) de equipar armas na campanha (`FUN_00710360`, `PutItem`).
3. Onde ficam os bancos `.lmt` de disparo/recarga de Natalia no Raid Mode.
4. O caminho de pose da **lanterna da Moira** (para o `pitch.inc`).

