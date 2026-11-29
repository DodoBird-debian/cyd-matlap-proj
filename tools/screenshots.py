from board import Board
from PIL import Image
from pathlib import Path
b=Board();folder=Path('docs/verification');folder.mkdir(exist_ok=True)
def capture(name):
 b.s.timeout=35;b.send('SCREEN')
 header=b.s.readline()
 assert header==b'P6\n',repr(header)
 assert b.s.readline()==b'320 240\n'
 assert b.s.readline()==b'255\n'
 data=b.s.read(320*240*3)
 assert len(data)==320*240*3,len(data)
 b.s.timeout=.05
 image=Image.frombytes('RGB',(320,240),data)
 assert len(image.getcolors(10000))>3
 image.save(folder/(name+'.png'));print('CAPTURED '+name,flush=True)
try:
 b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('EDITOR');capture('editor')
 b.command('RUN','[OK]');capture('plot')
 b.command('LOAD verification.m','END SCRIPT');b.command('RUN','[OK]');capture('subplots')
 b.command('disp([1 2;3 4]);','REPL OK');b.command('TAP 235 12');capture('console')
 b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('EDITOR')
finally:b.close()
