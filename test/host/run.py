"""Linux/macOS host check: install project libraries with PlatformIO first."""
from pathlib import Path
import os, subprocess
root=Path(__file__).resolve().parents[2]
host=root/'test/host'
gfx=root/'.pio/libdeps/esp32-s3-devkitc-1/Adafruit GFX Library'
(root/'tmp').mkdir(exist_ok=True)
exe=root/'tmp/host_check'
subprocess.run(['g++','-std=c++17','-DARDUINO=100','-fsanitize=address,undefined','-fno-omit-frame-pointer','-g','-I',str(host),'-I',str(gfx),'-I',str(root/'include'),str(host/'check.cpp'),str(gfx/'Adafruit_GFX.cpp'),'-o',str(exe)],check=True)
env=os.environ.copy()
# LeakSanitizer is unsupported under the execution sandbox's ptrace.
env['ASAN_OPTIONS']='detect_leaks=0'
subprocess.run([str(exe)],cwd=root,env=env,check=True)
