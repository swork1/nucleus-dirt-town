# Builds the Steamworks shim (shim\steam_api64_shim.c + shim\steam_api64.def) into
# "handlers\Dirt Town\shim\steam_api64.dll" using a 64-bit MinGW-w64 gcc.
#
#   .\tools\build.ps1                 # uses gcc from PATH
#   .\tools\build.ps1 -Compiler C:\msys64\mingw64\bin\gcc.exe
param(
    [string]$Compiler = "gcc"
)
$ErrorActionPreference = "Stop"

$repo = Split-Path $PSScriptRoot
$src = Join-Path $repo "shim\steam_api64_shim.c"
$def = Join-Path $repo "shim\steam_api64.def"
$out = Join-Path $repo "handlers\Dirt Town\shim\steam_api64.dll"

if (-not (Get-Command $Compiler -ErrorAction SilentlyContinue)) {
    throw "Compiler '$Compiler' not found. Install MinGW-w64 (for example MSYS2's mingw-w64-x86_64-gcc) and add it to PATH, or pass -Compiler <path to gcc.exe>."
}
$target = (& $Compiler -dumpmachine).Trim()
if ($target -notmatch "^x86_64-.*mingw") {
    throw "Compiler '$Compiler' targets '$target'. A 64-bit MinGW-w64 gcc (x86_64-w64-mingw32) is required."
}

New-Item -ItemType Directory -Force (Split-Path $out) | Out-Null
& $Compiler -shared -O2 -s -Wall -Wextra -o $out $src $def
if ($LASTEXITCODE -ne 0) {
    throw "gcc failed with exit code $LASTEXITCODE"
}

Write-Host "Built $out"
Write-Host ("SHA-256 " + (Get-FileHash $out -Algorithm SHA256).Hash.ToLowerInvariant())
