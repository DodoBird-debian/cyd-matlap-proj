"""Read current LCD scenes and leave the RC editor ready; no optional pins change."""
from board import Board
from pathlib import Path
from PIL import Image
import re
b=Board();folder=Path('docs/verification');logs=[b.boot]
def capture(name):
 b.s.timeout=35;b.send('SCREEN')
 assert b.s.readline()==b'P6\n';assert b.s.readline()==b'320 240\n';assert b.s.readline()==b'255\n'
 pixels=b.s.read(230400);assert len(pixels)==230400;b.s.timeout=.05
 im=Image.frombytes('RGB',(320,240),pixels);im.save(folder/(name+'.png'))
 print('CAPTURED '+name,flush=True);return im
def tap(x,y):b.command(f'TAP {x} {y}','TAP OK')
try:
 original_keyboard=re.search(r'keyboard=(\d)',b.command('UISTATE','PLOTTOOLS'))[1]
 b.command('LOAD lab03_plotting.m','END SCRIPT')
 if original_keyboard=='0':tap(170,12)
 capture('editor').save(folder/'editor-upgraded.png')
 tap(170,12);capture('editor-reading');tap(170,12)
 b.command('RUN','[OK]');capture('plot')
 b.command('EDITOR');tap(295,12);tap(150,176);capture('device-settings')
 b.command('clear;clf;','REPL OK');b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('EDITOR')
 if original_keyboard=='0':tap(170,12)
 logs.append(b.command('STATUS','READY heap='));logs.append(b.command('DEVICE','DEVICE rotation='))
 print(logs[-1],flush=True)
finally:
 b.close();(folder/'ready.log').write_text('\n'.join(logs))
