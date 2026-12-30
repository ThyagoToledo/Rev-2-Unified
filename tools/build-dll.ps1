# Compila dinput8.dll (32-bit, x86-windows-gnu) usando zig.exe diretamente,
# sem depender do Git Bash, e grava o resultado na pasta indicada por -OutDir
# (por padrao, o diretorio atual de execucao).
# Escrita atomica via dinput8.dll.tmp preservando qualquer dinput8.dll anterior em falha.
param(
    [string] $OutDir = (Get-Location).Path,
    [string] $Zig = "",
    [string] $Enet = "",
    [switch] $NoPause
)

$ErrorActionPreference = "Stop"

$toolsDir = $PSScriptRoot
$repoRoot = Split-Path $toolsDir -Parent
$nativeDir = Join-Path $repoRoot "native"

$nativeSources = @(
    "proxy.c", "testmode.c", "d3d.c", "steam.c", "diag.c", "classes.c",
    "trace.c", "inject.c", "console.c", "mute.c", "net.c", "coop3.c",
    "menu.c", "lobby.c", "lobby_text.c", "overlay.c", "gametex.c", "coopsave.c",
    "coop_proto.c", "coop_net.c", "coop_steam.c", "coop_steam_real.c", "coop_session.c"
)

$defFile = "dinput8.def"

$enetSources = @(
    "callbacks.c", "compress.c", "host.c", "list.c",
    "packet.c", "peer.c", "protocol.c", "win32.c"
)

$linkLibs = @(
    "-luser32", "-lgdi32", "-lkernel32", "-lws2_32",
    "-liphlpapi", "-lole32", "-luuid", "-lwinmm"
)

function Invoke-OptionalPause {
    if ($NoPause) { return }
    if (-not [string]::IsNullOrWhiteSpace($env:CI)) { return }
    if (-not [Environment]::UserInteractive) { return }
    try {
        if ([Console]::IsInputRedirected) { return }
    } catch {
        return
    }
    Write-Host ""
    Write-Host "Pressione Enter para fechar..."
    try {
        [void](Read-Host)
    } catch {
        # Ignora caso stdin nao esteja disponivel.
    }
}

function Fail-Build([string] $message, [int] $code = 1) {
    Write-Host "ERROR: $message"
    Invoke-OptionalPause
    exit $code
}

function Resolve-FullPathSafe([string] $path) {
    $clean = $path.Trim().TrimEnd('"')
    if ($clean -match '^[A-Za-z]:$') {
        $clean = "$clean\"
    }
    return [System.IO.Path]::GetFullPath($clean)
}

function Resolve-RelativeFromNative([string] $relPath) {
    try {
        return [System.IO.Path]::GetFullPath((Join-Path $nativeDir $relPath))
    } catch {
        return $null
    }
}

function Resolve-ZigPath {
    if (-not [string]::IsNullOrWhiteSpace($Zig)) {
        if (Test-Path -LiteralPath $Zig -PathType Leaf) {
            return (Resolve-FullPathSafe $Zig)
        }
        Fail-Build "Zig informado em -Zig nao encontrado: $Zig. Informe o caminho valido para zig.exe."
    }

    if (-not [string]::IsNullOrWhiteSpace($env:ZIG)) {
        if (Test-Path -LiteralPath $env:ZIG -PathType Leaf) {
            return (Resolve-FullPathSafe $env:ZIG)
        }
        Fail-Build "Zig informado em `$env:ZIG nao encontrado: $($env:ZIG). Ajuste ZIG ou passe -Zig."
    }

    $candidates = @(
        "C:\dev\tools\zig\zig-x86_64-windows-0.16.0\zig.exe",
        (Resolve-RelativeFromNative "..\..\..\..\tools\zig\zig-x86_64-windows-0.16.0\zig.exe")
    )

    foreach ($candidate in $candidates) {
        if (-not [string]::IsNullOrWhiteSpace($candidate) -and (Test-Path -LiteralPath $candidate -PathType Leaf)) {
            return (Resolve-FullPathSafe $candidate)
        }
    }

    $cmd = Get-Command zig -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd -and -not [string]::IsNullOrWhiteSpace($cmd.Source)) {
        return $cmd.Source
    }

    $searched = ($candidates | Where-Object { $_ }) -join "; "
    Fail-Build "zig.exe nao encontrado. Locais verificados: $searched; e PATH. Instale Zig 0.16.0 ou informe -Zig / ZIG."
}

function Resolve-EnetPath {
    if (-not [string]::IsNullOrWhiteSpace($Enet)) {
        if (Test-Path -LiteralPath $Enet -PathType Container) {
            return (Resolve-FullPathSafe $Enet)
        }
        Fail-Build "Diretorio ENet informado em -Enet nao encontrado: $Enet. Informe o caminho valido para enet-1.3.18."
    }

    if (-not [string]::IsNullOrWhiteSpace($env:ENET)) {
        if (Test-Path -LiteralPath $env:ENET -PathType Container) {
            return (Resolve-FullPathSafe $env:ENET)
        }
        Fail-Build "Diretorio ENet informado em `$env:ENET nao encontrado: $($env:ENET). Ajuste ENET ou passe -Enet."
    }

    $candidates = @(
        "C:\dev\tools\enet\enet-1.3.18",
        (Resolve-RelativeFromNative "..\..\..\..\tools\enet\enet-1.3.18")
    )

    foreach ($candidate in $candidates) {
        if (-not [string]::IsNullOrWhiteSpace($candidate) -and (Test-Path -LiteralPath $candidate -PathType Container)) {
            return (Resolve-FullPathSafe $candidate)
        }
    }

    $searched = ($candidates | Where-Object { $_ }) -join "; "
    Fail-Build "Diretorio ENet nao encontrado. Locais verificados: $searched. Baixe enet-1.3.18 ou informe -Enet / ENET."
}

if ([string]::IsNullOrWhiteSpace($OutDir)) {
    Fail-Build "Diretorio de saida (-OutDir) vazio ou invalido."
}

try {
    $outDirFull = Resolve-FullPathSafe $OutDir
} catch {
    Fail-Build "Diretorio de saida invalido '$OutDir': $($_.Exception.Message)"
}

if (-not (Test-Path -LiteralPath $nativeDir -PathType Container)) {
    Fail-Build "Diretorio de codigo-fonte nativo nao encontrado: $nativeDir"
}

$zigExe = Resolve-ZigPath
$enetDir = Resolve-EnetPath
$enetInclude = Join-Path $enetDir "include"

if (-not (Test-Path -LiteralPath $enetInclude -PathType Container)) {
    Fail-Build "Pasta de headers do ENet nao encontrada: $enetInclude"
}

$missingFiles = New-Object System.Collections.Generic.List[string]

$defPath = Join-Path $nativeDir $defFile
if (-not (Test-Path -LiteralPath $defPath -PathType Leaf)) {
    $missingFiles.Add($defPath)
}

foreach ($src in $nativeSources) {
    $srcPath = Join-Path $nativeDir $src
    if (-not (Test-Path -LiteralPath $srcPath -PathType Leaf)) {
        $missingFiles.Add($srcPath)
    }
}

$enetSourcePaths = New-Object System.Collections.Generic.List[string]
foreach ($src in $enetSources) {
    $srcPath = Join-Path $enetDir $src
    if (-not (Test-Path -LiteralPath $srcPath -PathType Leaf)) {
        $missingFiles.Add($srcPath)
    } else {
        $enetSourcePaths.Add($srcPath)
    }
}

if ($missingFiles.Count -gt 0) {
    $list = $missingFiles -join ", "
    Fail-Build "Arquivos obrigatorios ausentes para compilacao: $list"
}

if (-not (Test-Path -LiteralPath $outDirFull -PathType Container)) {
    try {
        New-Item -ItemType Directory -Path $outDirFull -Force | Out-Null
    } catch {
        Fail-Build "Nao foi possivel criar o diretorio de saida '$outDirFull': $($_.Exception.Message)"
    }
}

$outDllPath = Join-Path $outDirFull "dinput8.dll"
$tmpDllPath = Join-Path $outDirFull "dinput8.dll.tmp"
$sidecarCandidates = @(
    (Join-Path $outDirFull "dinput8.dll.pdb"),
    (Join-Path $outDirFull "dinput8.dll.tmp.pdb"),
    (Join-Path $outDirFull "proxy.lib")
)
$preExistingSidecars = @{}
foreach ($sidecar in $sidecarCandidates) {
    $preExistingSidecars[$sidecar] = Test-Path -LiteralPath $sidecar
}

function Remove-NewSidecars {
    foreach ($sidecar in $sidecarCandidates) {
        if (-not $preExistingSidecars[$sidecar] -and (Test-Path -LiteralPath $sidecar)) {
            Remove-Item -LiteralPath $sidecar -Force -ErrorAction SilentlyContinue
        }
    }
}

if (Test-Path -LiteralPath $tmpDllPath) {
    try {
        Remove-Item -LiteralPath $tmpDllPath -Force
    } catch {
        Fail-Build "Nao foi possivel remover arquivo temporario anterior '$tmpDllPath': $($_.Exception.Message)"
    }
}

# Consulta versao apenas para registro; nao altera a compilacao se falhar.
$zigVersion = ""
try {
    $zigVersion = (& $zigExe version 2>$null | Out-String).Trim()
} catch {
    $zigVersion = "desconhecida"
}
if ([string]::IsNullOrWhiteSpace($zigVersion)) {
    $zigVersion = "desconhecida"
}

Write-Host "Compilando dinput8.dll (x86-windows-gnu)..."
Write-Host "  Zig:    $zigExe (versao $zigVersion)"
Write-Host "  ENet:   $enetDir"
Write-Host "  Origem: $nativeDir"
Write-Host "  Saida:  $outDllPath"

# Flags, fontes e bibliotecas mantidos identicos a native/build.sh.
$zigArgs = @(
    "cc",
    "-target", "x86-windows-gnu",
    "-O2",
    "-fno-omit-frame-pointer",
    "-shared",
    "-o", $tmpDllPath,
    "-DWIN32",
    "-I$enetInclude"
)
# O id do conteudo de native\ vai na DLL (R2_BUILD em r2.h): a sala recusa builds diferentes da mesma versao. Sem git, fica so a versao.
if (Get-Command git -ErrorAction SilentlyContinue) {
    $ErrorActionPreference = "Continue"
    $codeId = (& git -C $nativeDir rev-parse --short=7 "HEAD:./" 2>$null | Out-String).Trim()
    if ($LASTEXITCODE -eq 0 -and $codeId -match '^[0-9a-f]{7,8}$') {
        if ((& git -C $nativeDir status --porcelain -- . 2>$null | Out-String).Trim()) { $codeId += "x" }
        $zigArgs += "-DR2_ID=$codeId"
        Write-Host "  Codigo: $codeId"
    }
    $ErrorActionPreference = "Stop"
}
$zigArgs += $nativeSources
$zigArgs += $defFile
$zigArgs += $enetSourcePaths
$zigArgs += $linkLibs

$pushed = $false
$exitCode = 1
try {
    Push-Location -LiteralPath $nativeDir
    $pushed = $true
    & $zigExe @zigArgs
    $exitCode = $LASTEXITCODE
} catch {
    if (Test-Path -LiteralPath $tmpDllPath) {
        Remove-Item -LiteralPath $tmpDllPath -Force -ErrorAction SilentlyContinue
    }
    Remove-NewSidecars
    Fail-Build "Falha ao executar zig.exe: $($_.Exception.Message)"
} finally {
    if ($pushed) {
        Pop-Location
    }
}

if ($exitCode -ne 0) {
    if (Test-Path -LiteralPath $tmpDllPath) {
        Remove-Item -LiteralPath $tmpDllPath -Force -ErrorAction SilentlyContinue
    }
    Remove-NewSidecars
    Fail-Build "Compilacao falhou com codigo $exitCode. Qualquer dinput8.dll anterior foi preservada." $exitCode
}

if (-not (Test-Path -LiteralPath $tmpDllPath -PathType Leaf)) {
    Remove-NewSidecars
    Fail-Build "Compilacao retornou 0, mas o arquivo temporario nao foi gerado: $tmpDllPath"
}

$tmpItem = Get-Item -LiteralPath $tmpDllPath
if ($tmpItem.Length -le 0) {
    Remove-Item -LiteralPath $tmpDllPath -Force -ErrorAction SilentlyContinue
    Remove-NewSidecars
    Fail-Build "Arquivo temporario gerado esta vazio: $tmpDllPath"
}

# Substituicao atomica para evitar deixar dinput8.dll ausente ou truncada em falha.
# Em PowerShell 5.1, [NullString]::Value evita coercao de $null para "".
try {
    if (Test-Path -LiteralPath $outDllPath -PathType Leaf) {
        [System.IO.File]::Replace($tmpDllPath, $outDllPath, [NullString]::Value)
    } else {
        [System.IO.File]::Move($tmpDllPath, $outDllPath)
    }
} catch {
    Remove-Item -LiteralPath $tmpDllPath -Force -ErrorAction SilentlyContinue
    Remove-NewSidecars
    Fail-Build "Nao foi possivel substituir '$outDllPath' (feche o jogo se estiver aberto): $($_.Exception.Message)"
}

Remove-NewSidecars

$finalItem = Get-Item -LiteralPath $outDllPath
$sha256 = (Get-FileHash -LiteralPath $outDllPath -Algorithm SHA256).Hash

Write-Host ""
Write-Host "BUILD OK"
Write-Host "  Arquivo: $outDllPath"
Write-Host "  Tamanho: $($finalItem.Length) bytes"
Write-Host "  SHA-256: $sha256"

Invoke-OptionalPause
exit 0
