# Builds the shim and packages the handler into dist\:
#
#   DirtTown-Nucleus-v<version>.nc   handler.js + "Dirt Town\" folder. Install with Nucleus Co-op's
#                                    "Extract Handler" button; this is also the SplitScreen.Me Hub upload format.
#   DirtTown-Nucleus-v<version>.zip  "Dirt Town.js" + "Dirt Town\" folder, for copying into Nucleus' handlers folder by hand.
#
#   .\tools\package.ps1              # build + package
#   .\tools\package.ps1 -SkipBuild   # package the DLL that is already built
param(
    [switch]$SkipBuild
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$repo = Split-Path $PSScriptRoot
$name = "Dirt Town"
$version = (Get-Content (Join-Path $repo "VERSION") -Raw).Trim()

if (-not $SkipBuild) {
    & (Join-Path $PSScriptRoot "build.ps1")
}

$js = Join-Path $repo "handlers\$name.js"
$dll = Join-Path $repo "handlers\$name\shim\steam_api64.dll"
foreach ($f in @($js, $dll)) {
    if (-not (Test-Path $f)) { throw "Missing $f (run tools\build.ps1 first)." }
}

$commit = "unknown"
try {
    $commit = (git -C $repo rev-parse HEAD 2>$null).Trim()
    if (git -C $repo status --porcelain 2>$null) {
        $commit += "-dirty"
        Write-Warning "Working tree has uncommitted changes; BUILD-INFO.txt will say -dirty. Commit before publishing a release."
    }
} catch { }

$buildInfo = @(
    "Dirt Town Nucleus Co-op handler v$version",
    "Source:  https://github.com/swork1/nucleus-dirt-town",
    "Commit:  $commit",
    "Built:   $((Get-Date).ToUniversalTime().ToString('yyyy-MM-dd HH:mm:ss')) UTC",
    "",
    "shim\steam_api64.dll  SHA-256 $((Get-FileHash $dll -Algorithm SHA256).Hash.ToLowerInvariant())",
    "Built from shim\steam_api64_shim.c and shim\steam_api64.def by tools\build.ps1."
) -join "`r`n"
$license = Get-Content (Join-Path $repo "LICENSE") -Raw

function Add-TextEntry($zip, [string]$entryName, [string]$text) {
    $entry = $zip.CreateEntry($entryName, [System.IO.Compression.CompressionLevel]::Optimal)
    $writer = New-Object System.IO.StreamWriter($entry.Open(), (New-Object System.Text.UTF8Encoding($false)))
    try { $writer.Write($text) } finally { $writer.Dispose() }
}

function New-HandlerArchive([string]$path, [string]$jsEntryName) {
    if (Test-Path $path) { Remove-Item $path }
    $stream = [System.IO.File]::Open($path, [System.IO.FileMode]::CreateNew)
    $zip = New-Object System.IO.Compression.ZipArchive($stream, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        $level = [System.IO.Compression.CompressionLevel]::Optimal
        [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $js, $jsEntryName, $level)
        # Nucleus' installer only picks up handler folders that have explicit directory entries.
        [void]$zip.CreateEntry("$name/")
        [void]$zip.CreateEntry("$name/shim/")
        [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $dll, "$name/shim/steam_api64.dll", $level)
        Add-TextEntry $zip "$name/LICENSE.txt" $license
        Add-TextEntry $zip "$name/BUILD-INFO.txt" $buildInfo
    } finally {
        $zip.Dispose()
        $stream.Dispose()
    }
    Write-Host ("Packaged $path  SHA-256 " + (Get-FileHash $path -Algorithm SHA256).Hash.ToLowerInvariant())
}

$dist = Join-Path $repo "dist"
New-Item -ItemType Directory -Force $dist | Out-Null
New-HandlerArchive (Join-Path $dist "DirtTown-Nucleus-v$version.nc") "handler.js"
New-HandlerArchive (Join-Path $dist "DirtTown-Nucleus-v$version.zip") "$name.js"
exit 0
