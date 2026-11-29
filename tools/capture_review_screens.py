from board import Board
from pathlib import Path
from PIL import Image
b=Board();folder=Path('docs/verification');folder.mkdir(exist_ok=True)
def capture(name):
 b.s.timeout=35;b.send('SCREEN')
 assert b.s.readline()==b'P6\n'
 assert b.s.readline()==b'320 240\n';assert b.s.readline()==b'255\n'
 pixels=b.s.read(320*240*3);assert len(pixels)==320*240*3
 b.s.timeout=.05
 im=Image.frombytes('RGB',(320,240),pixels);im.save(folder/(name+'.png'))
 print('CAPTURED '+name,flush=True);return im
try:
 b.command('ROTATE 3','DEVICE SAVED');b.command('INVERT ON','DEVICE SAVED');b.command('THEME DARK','DEVICE SAVED')
 b.command('SPLASH 1','SPLASH PREVIEW');im=capture('splash-title')
 green=Image.eval(im.getchannel('G'),lambda v:255 if v>180 else 0)
 # The large green text must be on-screen, centered, and have double-height glyphs.
 points=[(x,y) for y in range(240) for x in range(320) if im.getpixel((x,y))[1]>180 and im.getpixel((x,y))[0]<80 and im.getpixel((x,y))[2]<80]
 assert points
 x0=min(x for x,y in points);x1=max(x for x,y in points);y0=min(y for x,y in points);y1=max(y for x,y in points)
 assert 24<=y1-y0+1<=36 and x1-x0>180 and abs((x0+x1)/2-160)<8,(x0,y0,x1,y1)
 b.command('SPLASH 2','SPLASH PREVIEW');capture('splash-names')
 b.command('EDITOR');b.command('TAP 295 12','TAP OK');b.command('TAP 150 176','TAP OK');capture('device-settings')
 b.command('THEME LIGHT','DEVICE SAVED');b.command('EDITOR');capture('editor-light')
 b.command('THEME DARK','DEVICE SAVED');b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('EDITOR');capture('editor')
 b.command('RUN','[OK]');capture('plot')
 b.command(Path('tests/plotting.m').read_text().replace('\n',' '),'REPL OK');capture('subplots')
 b.command('figure;step(tf(1,[1 1]),0:0.05:4);','REPL OK');capture('step')
 b.command('disp([1 2;3 4]);','REPL OK');b.command('TAP 235 12','TAP OK');capture('console')
 b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('clear;clf;','REPL OK');b.command('EDITOR')
 print('REVIEW LCD CAPTURES PASSED',flush=True)
finally:b.close()
