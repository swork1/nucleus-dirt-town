# Copies the handler from this repo into a Nucleus Co-op install (for development and testing).
#
#   .\tools\install.ps1 -NucleusDir "D:\Games\NucleusCoop"
#
# Run tools\build.ps1 first so "handlers\Dirt Town\shim\steam_api64.dll" exists.
# Close Nucleus Co-op split-screen sessions first; a running game keeps the DLL locked.
param(
    [Parameter(Mandatory = $true)]
    [string]$NucleusDir
)
$ErrorActionPreference = "Stop"

$repo = Split-Path $PSScriptRoot
$name = "Dirt Town"
$handlersDir = Join-Path $NucleusDir "handlers"

if (-not (Test-Path (Join-Path $NucleusDir "NucleusCoop.exe"))) {
    throw "NucleusCoop.exe not found in '$NucleusDir'."
}
$dll = Join-Path $repo "handlers\$name\shim\steam_api64.dll"
if (-not (Test-Path $dll)) {
    throw "Missing $dll. Run tools\build.ps1 first."
}

New-Item -ItemType Directory -Force (Join-Path $handlersDir "$name\shim") | Out-Null
Copy-Item (Join-Path $repo "handlers\$name.js") (Join-Path $handlersDir "$name.js") -Force
Copy-Item $dll (Join-Path $handlersDir "$name\shim\steam_api64.dll") -Force

Write-Host "Installed '$name' handler into $handlersDir. Restart Nucleus Co-op to load it."
