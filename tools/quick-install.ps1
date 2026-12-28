# Helper de instalacao facil do Rev 2 Unified.
# Funciona tanto em um pacote de Release (com pasta files\ ao lado) quanto
# em um clone/ZIP do repositorio GitHub (usando dist\ ou native\build\dinput8.dll).
# Retorno != 0 em erro. Zero pause (compativel com automacao/CI).
param(
    [string] $Game = "",
    [switch] $Uninstall,
    [switch] $Quiet,
    [switch] $CheckOnly,
    [switch] $NonInteractive,
    [string] $Lang = ""
)
$ErrorActionPreference = "Stop"

$toolsDir = $PSScriptRoot
$repoRoot = Split-Path $toolsDir -Parent
$releasesUrl = "https://github.com/ThyagoToledo/Rev-2-Unified/releases/latest"

function Fail-Install([string] $msg, [int] $code = 1) {
    Write-Host "ERROR: $msg"
    if (-not $Quiet -and -not $NonInteractive) {
        try {
            Add-Type -AssemblyName System.Windows.Forms
            [System.Windows.Forms.MessageBox]::Show($msg, "Rev 2 Unified", "OK", "Error") | Out-Null
        } catch { }
    }
    exit $code
}

function Read-Version {
    $r2h = Join-Path $repoRoot "native\r2.h"
    if (Test-Path -LiteralPath $r2h) {
        $text = Get-Content -LiteralPath $r2h -Raw
        if ($text -match 'R2_VERSION\s+"(\d+\.\d+\.\d+)"') { return $Matches[1] }
    }
    return "0.3.7"
}

function Invoke-PackagedInstaller([string] $installerDir) {
    $installer = Join-Path $installerDir "coop-installer.ps1"
    if (-not (Test-Path -LiteralPath $installer)) {
        $installer = Join-Path $installerDir "installer.ps1"
    }
    if (-not (Test-Path -LiteralPath $installer)) {
        Fail-Install "Instalador nao encontrado em $installerDir"
    }
    $argsList = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $installer)
    if ($Game) { $argsList += @("-Game", $Game) }
    if ($Uninstall) { $argsList += "-Uninstall" }
    if ($Quiet) { $argsList += "-Quiet" }
    if ($Lang) { $argsList += @("-Lang", $Lang) }
    & powershell.exe @argsList
    exit $LASTEXITCODE
}

function Extract-And-Run([string] $zipPath) {
    if (-not (Test-Path -LiteralPath $zipPath)) {
        Fail-Install "Pacote nao encontrado: $zipPath"
    }
    $stage = Join-Path ([IO.Path]::GetTempPath()) ("rev2-unified-install-" + $PID)
    Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $stage | Out-Null
    try {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::ExtractToDirectory($zipPath, $stage)
        if ($CheckOnly) {
            $ok = (Test-Path -LiteralPath (Join-Path $stage "coop-installer.ps1")) -and
                  (Test-Path -LiteralPath (Join-Path $stage "files\dinput8.dll")) -and
                  (Test-Path -LiteralPath (Join-Path $stage "files\coop\payload.txt"))
            if (-not $ok) { Fail-Install "Pacote incompleto: $zipPath" }
            Write-Host "CHECK_OK: $zipPath"
            exit 0
        }
        Invoke-PackagedInstaller $stage
    } finally {
        if ($CheckOnly) {
            Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
        }
    }
}

# Caso 1: ja esta dentro de um pacote de Release extraido (files\dinput8.dll ao lado da raiz)
if ((Test-Path -LiteralPath (Join-Path $repoRoot "files\dinput8.dll")) -and
    (Test-Path -LiteralPath (Join-Path $repoRoot "coop-installer.ps1"))) {
    if ($CheckOnly) { Write-Host "CHECK_OK: packaged root $repoRoot"; exit 0 }
    Invoke-PackagedInstaller $repoRoot
}

# Caso 2: existe um pacote pronto em dist\rev2-unified-*.zip
$distDir = Join-Path $repoRoot "dist"
if (Test-Path -LiteralPath $distDir) {
    $zip = Get-ChildItem -LiteralPath $distDir -Filter "rev2-unified-*.zip" -File -ErrorAction SilentlyContinue |
           Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($zip) {
        Write-Host "Usando pacote local: $($zip.FullName)"
        Extract-And-Run $zip.FullName
    }
}

# Caso 3: clone de desenvolvimento com native\build\dinput8.dll compilada
$builtDll = Join-Path $repoRoot "native\build\dinput8.dll"
$pkgScript = Join-Path $toolsDir "package.ps1"
if ((Test-Path -LiteralPath $builtDll) -and (Test-Path -LiteralPath $pkgScript)) {
    $ver = Read-Version
    Write-Host "Empacotando Rev 2 Unified $ver a partir de native\build\dinput8.dll..."
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $pkgScript -Version $ver -Dist $distDir -Dll $builtDll
    if ($LASTEXITCODE -ne 0) { Fail-Install "Falha ao empacotar a DLL local (codigo $LASTEXITCODE)." }
    $zip = Join-Path $distDir "rev2-unified-$ver.zip"
    Extract-And-Run $zip
}

# Caso 4: codigo-fonte puro sem DLL compilada e sem pacote em dist\
$msg = @"
Este e o repositorio de codigo-fonte do Rev 2 Unified (sem a DLL compilada).

Para JOGADORES (instalacao em 1 clique):
1. Baixe o arquivo rev2-unified-*.zip na aba Releases:
   $releasesUrl
   (Nao use o botao "Code -> Download ZIP" do GitHub.)
2. Extraia tudo em uma pasta e clique duas vezes em "Install Co-op.bat".

Para DESENVOLVEDORES:
1. Compile a DLL com: sh native/build.sh (requer Zig 0.16.0 e ENet 1.3.18).
2. Execute novamente "Install Rev 2 Unified.bat".
"@
Fail-Install $msg 2
