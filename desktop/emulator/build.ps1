# Builds the Windows emulator of the console and packs it into a ZIP.
#   powershell -ExecutionPolicy Bypass -File desktop\emulator\build.ps1          # build + zip
#   powershell -ExecutionPolicy Bypass -File desktop\emulator\build.ps1 -Run     # build + zip + start
# Needs g++ from MinGW-w64 (for example: winget install BrechtSanders.WinLibs.POSIX.UCRT).
param([switch]$Run)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path "$here\..\.."
$build = Join-Path $here 'build'
$obj = Join-Path $build 'obj'
$pack = Join-Path $build 'Tamagotchi-Emulator'
New-Item -ItemType Directory -Force $obj | Out-Null

$gpp = (Get-Command g++ -ErrorAction SilentlyContinue).Source
if (-not $gpp) {
  $gpp = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Recurse -Filter g++.exe -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match '\\mingw64\\bin\\' } | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $gpp) { throw 'g++ not found. Install MinGW-w64: winget install BrechtSanders.WinLibs.POSIX.UCRT' }
$env:Path = (Split-Path $gpp) + ';' + $env:Path
Write-Host "Compiler: $gpp"

$gfx = Join-Path $here 'third_party\Adafruit_GFX'
# The firmware is compiled as the ESP32-P4 build, so it takes exactly the console's code paths.
$fw = @('-std=gnu++17', '-O2', '-w', '-DCONFIG_IDF_TARGET_ESP32P4', '-DARDUINO_ARCH_ESP32', '-DARDUINO=100',
        "-I$here\p4", "-I$here\stubs", "-I$root\include", "-I$gfx")

function Compile($src, $out, $flags) {
  Write-Host "  $([IO.Path]::GetFileName($src))"
  & $gpp @flags -c $src -o $out
  if ($LASTEXITCODE) { throw "Compilation failed: $src" }
}
Write-Host 'Compiling...'
Compile "$here\firmware.cpp" "$obj\firmware.o" $fw
Compile "$gfx\Adafruit_GFX.cpp" "$obj\gfx.o" $fw
Compile "$here\emu_win32.cpp" "$obj\emu_win32.o" @('-std=gnu++17', '-O2')

Write-Host 'Linking...'
if (Test-Path $pack) { Remove-Item -Recurse -Force $pack }
New-Item -ItemType Directory -Force $pack | Out-Null
& $gpp -o "$pack\Tamagotchi.exe" "$obj\firmware.o" "$obj\gfx.o" "$obj\emu_win32.o" -static -s -mwindows -lgdi32 -lwinmm
if ($LASTEXITCODE) { throw 'Linking failed' }

# The microSD card: the resource files the console reads at start (built-in copies are used without them).
New-Item -ItemType Directory -Force "$pack\sdcard\tamagotchi" | Out-Null
Copy-Item "$root\sdcard\tamagotchi\*.tgr" "$pack\sdcard\tamagotchi\"
Copy-Item "$here\README_RU.txt" "$pack\README.txt"

$zip = Join-Path $build 'Tamagotchi-Emulator.zip'
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $pack -DestinationPath $zip
Write-Host "Done: $zip"
if ($Run) { Start-Process "$pack\Tamagotchi.exe" }
