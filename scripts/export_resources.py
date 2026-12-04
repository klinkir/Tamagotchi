from pathlib import Path
import re,struct,zlib
root=Path(__file__).resolve().parents[1];out=root/'sdcard'/'tamagotchi';out.mkdir(parents=True,exist_ok=True)
def array(file,name,width):
 text=(root/'include'/file).read_text(encoding='utf-8-sig');m=re.search(r'\b'+name+r'\s*\[[^]]*\]\s*PROGMEM\s*=\s*\{([^}]+)\}',text,re.S)
 if not m:raise ValueError(name)
 values=[int(x,0) for x in re.findall(r'0x[0-9a-fA-F]+|\b\d+\b',m[1])]
 return struct.pack('<'+('H' if width==2 else 'B')*len(values),*values)
def write(name,data):
 (out/(name+'.tgr')).write_bytes(struct.pack('<III',0x31524754,len(data),zlib.crc32(data))+data)
write('pour_cover',array('games_menu_art.h','pour',2));write('cato_cover',array('games_menu_art.h','cato',2))
write('night_visitors_cover',array('games_menu_art.h','nightVisitors',2))
write('cato_backdrop',array('flappy_scene.h','backdrop',1));write('cato_title',array('flappy_scene.h','title',1))
write('cato_motion',b''.join(array('flappy_motion.h',k+str(i),1) for i in range(64) for k in ['bits','mask']))
print('Exported',len(list(out.glob('*.tgr'))),'validated resource files')
