# Bug report collector (shipped in <game>\coop, or in the mod's folder by REModManager; "Collect logs.bat" beside it runs it). Puts the mod's logs, its version and the hashes of the
# mod's DLLs into one zip on the desktop (Downloads when there is no desktop). It only reads; nothing is changed, deleted or uploaded.
# Usage: collect-logs.ps1 [-Game <folder>] [-OutDir <folder>]
param([string] $Game = "", [string] $OutDir = "")
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem

# Latin-1 maps every byte to one character and back: the masked copy keeps the log's own encoding.
$latin1 = [Text.Encoding]::GetEncoding(28591)

# (the game keeps its log open while it runs: share everything, or the open would fail)
function Open-Shared($path) {
    New-Object IO.FileStream($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]"ReadWrite, Delete")
}

function Read-Shared($path) {
    $fs = Open-Shared $path
    try { (New-Object IO.StreamReader($fs, $latin1, $false)).ReadToEnd() } finally { $fs.Dispose() }
}

# The log prints player names in many lines: they are learned from the lines whose shape is fixed (coop_session.c, coop_game.inc, scene.inc, menu.c), then masked everywhere.
$names = New-Object System.Collections.Generic.HashSet[string]
$nameShapes = @("name '([^'\r\n]+)' character ", '(?:player|strip) \d+ (?:left )?\(([^)\r\n]+)\)', '(?i:waiting) for ([^\r\n]+?) (?:\(player \d+\) )?to finish loading',
    '\(partner ([^\r\n]+?), scene sync ')
function Find-Names([string] $text) {
    foreach ($shape in $nameShapes) { foreach ($m in [regex]::Matches($text, $shape)) { if ($m.Groups[1].Value.Trim().Length -ge 2) { [void]$names.Add($m.Groups[1].Value) } } }
}

function Hide-Private([string] $text) {
    foreach ($n in @($names | Sort-Object Length -Descending)) { $text = [regex]::Replace($text, '(?<![A-Za-z0-9_])' + [regex]::Escape($n) + '(?![A-Za-z0-9_])', '<name>') }
    if ($script:game) { $text = [regex]::Replace($text, [regex]::Escape($script:game), "<game>", "IgnoreCase") }
    $text = [regex]::Replace($text, '(?i)([A-Z]:[\\/]Users[\\/])[^\\/\r\n"]+', '${1}<user>')
    $text = [regex]::Replace($text, '(?<![\d.])(?:(?:25[0-5]|2[0-4]\d|1?\d?\d)\.){3}(?:25[0-5]|2[0-4]\d|1?\d?\d)(?![\d.]*\d)', '<ip>')
    $text = [regex]::Replace($text, '(?<!\d)7656\d{13}(?!\d)', '<steamid>')
    $text = [regex]::Replace($text, '(?i)(steamid )[0-9a-f]{16}', '${1}<steamid>')
    $text = [regex]::Replace($text, '\[U:1:\d+\]', '<steamid>')
    $text = [regex]::Replace($text, '(?i)(userdata[\\/]|rev2_coop_save_)\d+', '${1}<account>')
    # Steam and player names, in the shapes the mod's log lines use (native\coop_steam.c, coop_session.c).
    $text = [regex]::Replace($text, '(<steamid> )"[^"\r\n]*"', '${1}"<name>"')
    $text = [regex]::Replace($text, '"[^"\r\n]*"( \(<steamid>\))', '"<name>"${1}')
    [regex]::Replace($text, '(session: [^\r\n]*?player \d+ )\([^)\r\n]*\)', '${1}(<name>)')
}

function Get-Sha256($path) {
    $fs = Open-Shared $path
    try { [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($fs)).Replace("-", "") } finally { $fs.Dispose() }
}

# (beside it in <game>\coop, or in the folder REModManager makes: <game>\scripts\<number>-rev2-unified)
if (-not $Game) {
    $Game = $PSScriptRoot
    while ($Game -and -not (Test-Path -LiteralPath (Join-Path $Game "rerev2.exe") -PathType Leaf)) { $Game = Split-Path $Game -Parent }
    if (-not $Game) { Write-Host "ERROR: rerev2.exe was not found above $PSScriptRoot. Run this from the mod's folder inside the game folder."; exit 1 }
}
if (-not (Test-Path -LiteralPath (Join-Path $Game "rerev2.exe") -PathType Leaf)) {
    Write-Host "ERROR: rerev2.exe is not in $Game. Give the game folder in -Game."
    exit 1
}
$script:game = (Resolve-Path -LiteralPath $Game).Path.TrimEnd('\')

if (-not $OutDir) {
    $OutDir = [Environment]::GetFolderPath("Desktop")
    if (-not $OutDir -or -not (Test-Path -LiteralPath $OutDir)) { $OutDir = Join-Path $env:USERPROFILE "Downloads" }
}
if (-not (Test-Path -LiteralPath $OutDir)) { Write-Host "ERROR: the folder $OutDir does not exist."; exit 1 }

$texts = New-Object System.Collections.Generic.List[string]
foreach ($f in @(Get-ChildItem -LiteralPath $script:game -File | Where-Object { $_.Name -like "rev2_coop*.log" -or $_.Name -like "rev2_debug*" })) { $texts.Add($f.FullName) }
$folders = @(Get-ChildItem -LiteralPath $script:game -Directory | Where-Object { $_.Name -like "rev2_debug*" } | ForEach-Object FullName)
$folders += Join-Path $script:game "rev2_coop\relatorios"
foreach ($d in $folders) {
    if (Test-Path -LiteralPath $d) {
        foreach ($f in @(Get-ChildItem -LiteralPath $d -Recurse -File | Where-Object { ".log", ".txt" -contains $_.Extension })) { $texts.Add($f.FullName) }
    }
}
foreach ($rel in "coop\launcher-log.txt", "coop\version.txt") {
    $p = Join-Path $script:game $rel
    if (Test-Path -LiteralPath $p -PathType Leaf) { $texts.Add($p) }
}

foreach ($p in $texts) { try { Find-Names (Read-Shared $p) } catch { } }

$dlls = @("dinput8.dll", "winmm.dll" | ForEach-Object { Join-Path $script:game $_ } | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf })
$scripts = Join-Path $script:game "scripts"
if (Test-Path -LiteralPath $scripts) { $dlls += @(Get-ChildItem -LiteralPath $scripts -Recurse -File | Where-Object { $_.Extension -ieq ".asi" } | ForEach-Object FullName) }

$report = New-Object System.Collections.Generic.List[string]
$report.Add("Rev 2 Unified report, " + (Get-Date -Format "yyyy-MM-dd HH:mm:ss"))
$report.Add("Windows " + [Environment]::OSVersion.Version)
$report.Add("")
$report.Add("DLLs (size in bytes, SHA-256):")
foreach ($p in $dlls) {
    $name = $p.Substring($script:game.Length + 1)
    try { $report.Add("  $name  " + (Get-Item -LiteralPath $p).Length + "  " + (Get-Sha256 $p)) }
    catch { $report.Add("  $name  could not be read: " + (Hide-Private $_.Exception.Message)) }
}
if (-not $dlls) { $report.Add("  none found") }

$zip = Join-Path $OutDir ("rev2-unified-report-" + (Get-Date -Format "yyyyMMdd-HHmmss") + "-" + $PID + ".zip")
$utf8 = New-Object Text.UTF8Encoding($false)
$out = [IO.File]::Open($zip, [IO.FileMode]::CreateNew)
try {
    $za = New-Object IO.Compression.ZipArchive($out, [IO.Compression.ZipArchiveMode]::Create)
    try {
        function Add-Entry($name, [byte[]] $bytes) {
            $s = $za.CreateEntry($name).Open()
            try { $s.Write($bytes, 0, $bytes.Length) } finally { $s.Dispose() }
        }
        $report.Add("")
        $report.Add("Files:")
        foreach ($p in $texts) {
            $name = $p.Substring($script:game.Length + 1).Replace('\', '/')
            try { Add-Entry $name ($latin1.GetBytes((Hide-Private (Read-Shared $p)))); $report.Add("  $name") }
            catch { $report.Add("  $name  could not be read: " + (Hide-Private $_.Exception.Message)) }
        }
        Add-Entry "report.txt" ($utf8.GetBytes(($report -join "`r`n") + "`r`n"))
    } finally { $za.Dispose() }
} finally { $out.Dispose() }

Write-Host "Report written: $zip"
Write-Host "It holds the mod's logs, its version and the hashes of its DLLs. No saves. IP addresses, Steam IDs, account numbers,"
Write-Host "Windows user names and the player names the log marks as such are masked. Other text in the logs is copied as it is:"
Write-Host "open the zip and check it before you attach it to a public issue. Nothing was uploaded."
