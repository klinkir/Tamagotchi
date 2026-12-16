# Builds the console emulator (Windows): the firmware from src/ and include/ as the ESP32-P4
# rev3 board, with the hardware replaced by a window. Needs g++ (MinGW-w64) and nothing else.
#   powershell -ExecutionPolicy Bypass -File desktop\console\build.ps1          # build
#   powershell -ExecutionPolicy Bypass -File desktop\console\build.ps1 -Run     # build and start
#   ... -Clean    rebuild everything      ... -Debug    no optimisation, with symbols
# Only what changed is compiled again: the firmware when anything in src/, include/ or
# desktop/console/pc/ is newer than its object file, the window code and GFX when they changed.
param([switch]$Run, [switch]$Clean, [switch]$Debug, [string[]]$EmuArgs = @())
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$root = (Resolve-Path "$here\..\..").Path
$out = Join-Path $here 'build'
$obj = Join-Path $out 'obj'
if ($Clean -and (Test-Path $obj)) { Remove-Item -Recurse -Force $obj }
New-Item -ItemType Directory -Force $obj | Out-Null

# Adafruit GFX: the copy PlatformIO fetched for the board, so drawing matches the firmware.
$gfx = $null
foreach ($e in 'esp32-p4-wifi6-r3', 'esp32-p4-wokwi', 'esp32-p4-wifi6') {
  $p = Join-Path $root ".pio\libdeps\$e\Adafruit GFX Library\src"
  if (Test-Path "$p\Adafruit_GFX.cpp") { $gfx = $p; break }
}
if (-not $gfx) { $gfx = Join-Path $root 'desktop\night\gfx' }   # Bundled copy of the same library.

[string[]]$opt = if ($Debug) { @('-O0', '-g') } else { @('-O2') }
$common = @('-std=gnu++17', '-pipe') + $opt
$firmwareFlags = @('-DCONFIG_IDF_TARGET_ESP32P4=1', '-DARDUINO_ARCH_ESP32=1', '-DARDUINO=100', '-w',
                   '-I', "$here\pc", '-I', $gfx, '-I', "$root\include")

function Newest([string[]]$paths) {
  $t = [datetime]::MinValue
  foreach ($p in $paths) {
    foreach ($f in Get-ChildItem -Recurse -File $p -Include *.h, *.cpp, *.c -ErrorAction SilentlyContinue) {
      if ($f.LastWriteTimeUtc -gt $t) { $t = $f.LastWriteTimeUtc }
    }
  }
  $t
}
function Stale([string]$target, [datetime]$since) {
  -not (Test-Path $target) -or (Get-Item $target).LastWriteTimeUtc -lt $since
}
function Compile([string]$name, [string[]]$gccArgs) {
  $sw = [Diagnostics.Stopwatch]::StartNew()
  Write-Host "  $name ..." -NoNewline
  & g++ @gccArgs
  if ($LASTEXITCODE -ne 0) { Write-Host ''; throw "compile failed: $name" }
  Write-Host (" {0:N1} s" -f $sw.Elapsed.TotalSeconds)
}

$mode = if ($Debug) { 'debug' } else { 'release' }
$stamp = Join-Path $obj "mode_$mode"
if (-not (Test-Path $stamp)) { Get-ChildItem $obj -Filter *.o -ErrorAction SilentlyContinue | Remove-Item; Get-ChildItem $obj -Filter 'mode_*' | Remove-Item; New-Item $stamp | Out-Null }

Write-Host 'Building the console emulator'
$gfxObj = Join-Path $obj 'gfx.o'
if (Stale $gfxObj (Newest @($gfx, "$here\pc"))) {
  Compile 'Adafruit GFX' ($common + @('-w', '-DARDUINO=100', '-I', "$here\pc", '-I', $gfx, '-c', "$gfx\Adafruit_GFX.cpp", '-o', $gfxObj))
}
$fwObj = Join-Path $obj 'firmware.o'
if (Stale $fwObj (Newest @("$root\src", "$root\include", "$here\pc", "$here\console_pc.cpp"))) {
  Compile 'firmware (src/main.cpp)' ($common + $firmwareFlags + @('-c', "$here\console_pc.cpp", '-o', $fwObj))
}
$winObj = Join-Path $obj 'win32.o'
if (Stale $winObj (Newest @("$here\win32_main.cpp", "$here\pc\emu.h"))) {
  Compile 'window' ($common + @('-municode', '-c', "$here\win32_main.cpp", '-o', $winObj))
}
$exe = Join-Path $out 'TamagotchiEmulator.exe'
$sw = [Diagnostics.Stopwatch]::StartNew()
& g++ @opt -mwindows -municode -static $fwObj $gfxObj $winObj -lwinmm -lgdi32 -lshell32 -o $exe
if ($LASTEXITCODE -ne 0) {
  if (Get-Process -Name TamagotchiEmulator -ErrorAction SilentlyContinue) { throw 'link failed: close the running emulator first' }
  throw 'link failed'
}
Write-Host ("  link {0:N1} s" -f $sw.Elapsed.TotalSeconds)
Write-Host "Built $exe"

# The archive to hand out: the program, the microSD card's resource files next to it (built-in
# copies are used without them) and the player's guide.
$pack = Join-Path $out 'Tamagotchi-Emulator'
if (Test-Path $pack) { Remove-Item -Recurse -Force $pack }
New-Item -ItemType Directory -Force "$pack\sdcard\tamagotchi" | Out-Null
Copy-Item $exe $pack
Copy-Item "$root\sdcard\tamagotchi\*.tgr" "$pack\sdcard\tamagotchi\"
Copy-Item "$here\README_RU.txt" "$pack\README.txt"
$zip = Join-Path $out 'Tamagotchi-Emulator.zip'
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $pack -DestinationPath $zip
Write-Host "Packed $zip"
if ($Run) {
  if ($EmuArgs.Count) { Start-Process $exe -WorkingDirectory $out -ArgumentList $EmuArgs }
  else { Start-Process $exe -WorkingDirectory $out }
}
