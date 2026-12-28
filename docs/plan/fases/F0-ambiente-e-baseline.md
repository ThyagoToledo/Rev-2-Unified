---
tags: [resident-evil, revelations-2, f0, ambiente, baseline, setup]
updated: 2026-12-28
author: ThyagoToledo
---

# F0 - Ambiente, Toolchain e Baseline Verde

Indice do roadmap: [[10_projects/Colaborador1/resident-evil-mods/01_plan/revelations2-preparacao-e-roadmap]].

## Objetivo

Preparar o ambiente completo fora do OneDrive (`C:\dev\`, `C:\tools\`), instalar e validar as versoes exatas da toolchain, copiar a base MIT `dolbaras/revelations2-coop` v0.3.7 para `C:\dev\Rev-2-Unified\`, compilar `dinput8.dll` x86 e provar que os testes offline passam antes de qualquer modificacao.

## Inventario de Ferramentas e Versoes

| Ferramenta | Versao | Local | Motivo |
| --- | --- | --- | --- |
| `RESIDENT EVIL REVELATIONS 2` | Steam `buildid 3658995` (`rerev2.exe` x86, SHA-256 `55AC7D2BD80704C6A8A1FA7BD2371726ADBAA01AE0FDA056198FB042404367F9`) | `E:\SteamLibrary\steamapps\common\RESIDENT EVIL REVELATIONS 2` | Alvo vanilla limpo |
| Ghidra | `12.2` (`ghidra_12.2_PUBLIC_20261016.zip`, SHA-256 `2C2CD776DB3C1F6A097BA418922378AC3649CADD5E844A6F5F088AE628A7BE67`) | `C:\tools\Ghidra\ghidra_12.2_PUBLIC` | Analise estatica / GhidraMCP |
| Eclipse Temurin JDK 25 | `25.0.5.102` (`winget`) | Program Files | Obrigatorio para Ghidra 12.2 (`application.java.min=25`) |
| Zig | `0.16.0` (SHA-256 `68659eb5f1e4eb1437a722f1dd889c5a322c9954607f5edcf337bc3684a75a7e`) | `C:\dev\tools\zig\zig-x86_64-windows-0.16.0` | Compilador exato do `native/build.sh` (`x86-windows-gnu`) |
| ENet | `v1.3.18` (`lsalzman/enet`) | `C:\dev\tools\enet\enet-1.3.18` | Transporte UDP fallback |
| x64dbg / x32dbg | `2026.05.27` (`winget`) | Program Files / winget links | Debug dinamico x86 (`SteamStub` no disco) |
| VS 2022 BuildTools | MSVC `14.44.35207` (`Hostx64\x86\cl.exe`) + SDK `10.0.26100.0` + CMake | Program Files (x86) | Opcional para SafetyHook / C++20 |
| Rust | `1.99.1` (`rustc` / `cargo`) | `%USERPROFILE%\.cargo\bin` | Ferramentas auxiliares CLI (scanner `.arc`, empacotador) |

## Tarefas Atomicas

- [x] Criar `C:\dev\refs\`, `C:\dev\Rev-2-Unified\`, `C:\dev\tools\`.
- [x] Clonar `revelations2-coop` v0.3.7 (MIT), `WidescreenFixesPack/FusionFix` (MIT) e `coop-anything`.
- [x] Baixar e extrair Ghidra 12.2 em `C:\tools\Ghidra\ghidra_12.2_PUBLIC`.
- [x] Copiar baseline `revelations2-coop` para `C:\dev\Rev-2-Unified\` (sem `.git` remoto).
- [x] Confirmar conclusao da instalacao de JDK 25 (`25.0.5.1`) e x64dbg (`2026.05.27`) via `winget`.
- [x] Confirmar download/SHA-256/extracao de Zig `0.16.0` e clone de ENet `v1.3.18`.
- [x] Fazer backup dos saves em `%LOCALAPPDATA%\CAPCOM\RESIDENT EVIL REVELATIONS2` (`config.ini`) e Steam Cloud (`DATA0.DAT`).
- [x] Compilar `dinput8.dll` x86 em `C:\dev\Rev-2-Unified\native\build\dinput8.dll` (`1,185,792` B, SHA-256 `0C582CE3E94291C010603FF7294F15A0E5749C0E1E5BA9BBCFBCA0C`).
- [x] Executar `tests/build.sh` (100% verde, todos os modelos negativos rejeitados) e `python -I tests/run_net_tests.py` (`RESULT: all passed`).
- [x] Registrar evidencias em [[10_projects/Colaborador1/resident-evil-mods/03_context/f0-f2-execucao-e-metricas-2026-12-28]].

## Criterio de Saida (Gate F0)

1. `zig version` retorna `0.16.0`.
2. `dinput8.dll` x86 compila com codigo 0 em `C:\dev\Rev-2-Unified\native\build\dinput8.dll`.
3. Todas as suites offline executam sem falha.
4. Instalacao original do jogo na Steam permanece 100% intacta.

