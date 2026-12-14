# Build the PC version of Night Visitors (Windows). Needs g++ (MinGW-w64), nothing else.
#   powershell -ExecutionPolicy Bypass -File desktop\night\build.ps1         # build
#   powershell -ExecutionPolicy Bypass -File desktop\night\build.ps1 -Run    # and start it
param([switch]$Run)
$ErrorActionPreference = 'Stop'
$root = Resolve-Path "$PSScriptRoot\..\.."
$out = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force $out | Out-Null
& g++ -std=c++17 -O2 -mwindows -static -municode -DARDUINO=100 `
  -I "$PSScriptRoot\pc" -I "$PSScriptRoot\gfx" -I "$root\include" `
  "$PSScriptRoot\night_pc.cpp" "$PSScriptRoot\gfx\Adafruit_GFX.cpp" "$PSScriptRoot\win32_main.cpp" `
  -lwinmm -lgdi32 -lshell32 -o "$out\NightVisitors.exe"
if ($LASTEXITCODE -ne 0) { throw 'compile failed' }
Write-Host "Built $out\NightVisitors.exe"
if ($Run) { Start-Process "$out\NightVisitors.exe" -WorkingDirectory $out }
