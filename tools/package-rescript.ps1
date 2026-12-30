# Gera dist\rev2-unified-<versao>.rescript, o pacote que o REModManager importa (dinput8.dll + "Rev2 Unified.ini" + coletor de logs + licencas + rescript.yaml).
# A versao e o R2_VERSION de native\r2.h, o mesmo que vai dentro da DLL. Precisa da CLI "rescript" do REModManager no PATH
# (ou -Rescript <caminho>). Compila com tools\build-dll.ps1 (ZIG / ENET ou -Zig / -Enet), salvo com -Dll.
# Uso: package-rescript.ps1 [-Tag 0.4.1] [-OutDir dist] [-Dll <dinput8.dll>] [-Rescript <rescript.exe>]
param(
    [string] $Tag = "",
    [string] $OutDir = "",
    [string] $Dll = "",
    [string] $Rescript = "rescript",
    [string] $Zig = "",
    [string] $Enet = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent

$header = Get-Content -LiteralPath (Join-Path $root "native\r2.h") -Raw
if ($header -notmatch '#define\s+R2_VERSION\s+"(\d+\.\d+\.\d+(\.\d+)?)"') { throw "R2_VERSION nao encontrado em native\r2.h" }
$version = $Matches[1]
# (a release publicada com outro numero levaria um pacote que o gerenciador compara errado)
if ($Tag -and ($Tag -replace '^[vV]', '') -ne $version) { throw "a tag '$Tag' nao corresponde ao R2_VERSION $version de native\r2.h" }

if (-not (Get-Command $Rescript -ErrorAction SilentlyContinue)) { throw "CLI 'rescript' nao encontrada: instale o REModManager ou passe -Rescript <caminho>" }

$dist = [IO.Path]::GetFullPath($(if ($OutDir) { $OutDir } else { Join-Path $root "dist" }))
New-Item -ItemType Directory -Force $dist | Out-Null
$work = Join-Path ([IO.Path]::GetTempPath()) ("rev2-rescript-" + [Guid]::NewGuid().ToString("N"))
$stage = Join-Path $work "package"
New-Item -ItemType Directory -Force $stage | Out-Null
try {
    if ($Dll) {
        $dllFile = [IO.Path]::GetFullPath($Dll)
    } else {
        & (Join-Path $PSScriptRoot "build-dll.ps1") -OutDir $work -Zig $Zig -Enet $Enet -NoPause
        if ($LASTEXITCODE -ne 0) { throw "a compilacao falhou (codigo $LASTEXITCODE)" }
        $dllFile = Join-Path $work "dinput8.dll"
    }
    $dllText = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dllFile))
    if (-not $dllText.Contains("RE Revelations 2 co-op proxy")) { throw "$dllFile nao e a DLL do co-op" }
    if (-not $dllText.Contains("`0$version`0")) { throw "$dllFile nao e da versao $version" }

    # A DLL vai com o proprio nome; o REModManager a instala como "<Name>.asi". O Name e fixo: e por ele que o gerenciador reconhece uma atualizacao.
    Copy-Item -LiteralPath $dllFile (Join-Path $stage "dinput8.dll")
    Copy-Item -LiteralPath (Join-Path $root "LICENSE") (Join-Path $stage "LICENSE.txt")
    Copy-Item -LiteralPath (Join-Path $root "docs\enet-license.txt") (Join-Path $stage "ENET-LICENSE.txt")

    # O nome e o FT_FILE de native\features_logic.h; o gerenciador mostra os valores true / false como caixas de selecao.
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "rev2-unified.ini") (Join-Path $stage "Rev2 Unified.ini")

    # O gerenciador copia os outros arquivos para a pasta do mod em scripts\: o coletor de logs vai junto.
    foreach ($name in "collect-logs.ps1", "Collect logs.bat") { Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) (Join-Path $stage $name) }

    $package = Join-Path $dist "rev2-unified-$version.rescript"
    & $Rescript init $stage --name "Rev2 Unified" --version $version --description "Rev 2 Unified: co-op online da campanha e armas para os personagens secundarios" --config "Rev2 Unified.ini" --config-target plugin
    if ($LASTEXITCODE -ne 0) { throw "rescript init falhou" }
    & $Rescript validate $stage
    if ($LASTEXITCODE -ne 0) { throw "rescript validate falhou" }
    & $Rescript pack $stage --output $package --force
    if ($LASTEXITCODE -ne 0) { throw "rescript pack falhou" }
    "packaged $package"
} finally {
    Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
}
