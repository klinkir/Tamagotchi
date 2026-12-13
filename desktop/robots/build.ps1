# Build the PC test version of the robot game.
# Needs g++ (MinGW-w64) and Python with Pillow + numpy. No other libraries.
#   powershell -ExecutionPolicy Bypass -File desktop\robots\build.ps1          # pack + exe
#   powershell -ExecutionPolicy Bypass -File desktop\robots\build.ps1 -Run     # and start it
param([switch]$Run, [switch]$SkipPack)
$ErrorActionPreference = 'Stop'
$root = Resolve-Path "$PSScriptRoot\..\.."
$out = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force $out | Out-Null

if (-not $SkipPack) {
  python "$root\scripts\robots\build_pack.py"
  if ($LASTEXITCODE -ne 0) { throw 'pack build failed' }
}

$src = @(Get-ChildItem "$root\lib\robots\src\*.cpp" | ForEach-Object { $_.FullName })
$src += "$PSScriptRoot\main_win32.cpp"
& g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -mwindows -static `
  -I "$root\lib\robots\src" @src -lgdi32 -lwinmm -o "$out\robots.exe"
if ($LASTEXITCODE -ne 0) { throw 'compile failed' }
Copy-Item "$root\sdcard\tamagotchi\robots\ch1.pak" "$out\ch1.pak" -Force
Write-Host "Built $out\robots.exe"
if ($Run) { Start-Process "$out\robots.exe" -WorkingDirectory $out }
