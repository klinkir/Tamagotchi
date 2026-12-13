#!/bin/sh
# Rebuild the headless runner and play a script: autotest.sh "<script>" [shot1,shot2,...]
# Shots land in desktop/robots/build/shots; with a shot list a contact sheet sheet.png is made.
set -e
R=/c/pio/Tamagotchi
cd "$R"
g++ -std=c++17 -O2 -static -I lib/robots/src lib/robots/src/*.cpp desktop/robots/autoplay.cpp -o desktop/robots/build/autoplay.exe
mkdir -p desktop/robots/build/shots
cd desktop/robots/build
./autoplay.exe ../../../sdcard/tamagotchi/robots/ch1.pak shots "$1"
if [ -n "$2" ]; then
  cd shots
  python -I -c "
from PIL import Image; import sys
names=sys.argv[1].split(',')
cols=4; rows=(len(names)+cols-1)//cols
sh=Image.new('RGB',(cols*322,rows*242),(255,0,255))
for i,n in enumerate(names): sh.paste(Image.open(n+'.bmp'),((i%cols)*322,(i//cols)*242))
sh.save('sheet.png')
" "$2"
fi
