from board import Board
from pathlib import Path
import time
b=Board();log=[]
def cmd(c,mark=None):
 out=b.command(c,mark);log.append('> '+c+'\n'+out);print(c,out[-120:].strip(),flush=True);return out
try:
 cmd('LOAD touchcheck.m','END SCRIPT');cmd('EDITOR')
 cmd('TAP 295 12');cmd('TAP 150 68') # Menu -> Save as
 for _ in range(40):cmd('TAP 247 204')
 # A fresh serial session resets the board to its ABC keyboard. Type ui.m.
 for x,y in [(208,132),(240,132),(272,180),(208,180)]:cmd(f'TAP {x} {y}')
 cmd('TAP 300 204') # Enter -> Save
 assert 'file=ui.m' in cmd('STATUS','READY heap=')
 assert '1+2' in cmd('BUFFER','END SCRIPT')
 cmd('TAP 295 12');cmd('TAP 150 40') # Menu -> Save
 assert 'file=ui.m' in cmd('STATUS','READY heap=')
 listing=cmd('LIST','END LIST').replace('\r','').splitlines()
 names=sorted(n for n in listing if n.endswith('.m'))
 index=names.index('lab01_matrices.m')
 cmd('TAP 295 12');cmd('TAP 150 94') # Menu -> Load
 for _ in range(index//7):cmd('TAP 280 226')
 cmd(f'TAP 150 {40+(index%7)*25}')
 assert 'file=lab01_matrices.m' in cmd('STATUS','READY heap=')
 cmd('RUN','[OK]')
 cmd('LOAD lab03_plotting.m','END SCRIPT');cmd('EDITOR')
 print('UI SAVE-AS / SAVE / FILE LOAD PASSED',flush=True)
finally:
 b.close();Path('docs/verification/ui-storage.log').write_text('\n'.join(log))
