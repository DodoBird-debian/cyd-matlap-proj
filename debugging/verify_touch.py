"""Check raw-axis swapping and persistence; synthetic DOTs never enter lifetime limits."""
from pathlib import Path
import math,re,sys,json
from PIL import Image
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
from board import Board
out=root/'debugging/verification';logs=[];b=Board();logs.append(b.boot)
assert 'CYD TOUCH TRACE READY' in b.boot,b.boot
config=dict((key,int(value)) for key,value in re.findall(r'(screen|ref|raw_x0|raw_x1|raw_y0|raw_y1|touch_rotation)=(-?\d+)',b.boot))
def cmd(value,marker=None):
 result=b.command(value,marker,15);logs.append('> '+value+'\n'+result)
 assert not any(t in result for t in ['Guru Meditation','Stack smashing','Brownout','abort() was called']),result
 print(value[:65],result[-220:].strip(),flush=True);return result
def parse(result):
 fields=dict((key,int(value)) for key,value in re.findall(r'(\w+)=(-?\d+)',result))
 if fields['have']:
  assert 0<=fields['min_x']<=fields['max_x']<=4095,fields
  assert 0<=fields['min_y']<=fields['max_y']<=4095,fields
 else:assert [fields[key] for key in ['min_x','max_x','min_y','max_y']]==[-1]*4,fields
 return fields
def state():return parse(cmd('STATUS','TOUCHSTAT swap='))
def expected(x,y,swap):
 x=(x-config['raw_x0'])/(config['raw_x1']-config['raw_x0'])
 y=(y-config['raw_y0'])/(config['raw_y1']-config['raw_y0'])
 if swap:x,y=y,x
 x=max(0,min(319,math.floor(x*319+.5)))
 y=max(0,min(239,math.floor(y*239+.5)))
 if config['screen']!=config['ref']:x,y=319-x,239-y
 return x,y
def retained(before,after):
 if before['have']:
  assert after['have'],after
  for key in ['min_x','min_y']:assert after[key]<=before[key],(before,after)
  for key in ['max_x','max_y']:assert after[key]>=before[key],(before,after)
try:
 initial=state();cmd('SWAP ON','SWAP OK')
 for swap in [1,0,1]:
  cmd('SWAP '+('ON' if swap else 'OFF'),'SWAP OK')
  for x,y in [(280,570),(3850,3770),(280,3770),(3850,570),(0,0),(4095,4095),(2000,2000)]:
   before=state();after=parse(cmd(f'DOT {x} {y}','DOT OK'))
   assert (after['px'],after['py'])==expected(x,y,swap),after
   retained(before,after)
   if before['points']==after['points']:
    assert [before[k] for k in ['have','min_x','max_x','min_y','max_y']]==[after[k] for k in ['have','min_x','max_x','min_y','max_y']],(before,after)
 for invalid in ['DOT -1 100','DOT 4096 100','DOT 10 20 junk','DOT 999999999999999999999 1','X'*110]:
  cmd(invalid,'ERROR');state()
 cmd('DOT 2000 2000','DOT OK')
 mapped=state();b.drain(.2);b.s.timeout=35;b.send('SCREEN')
 assert b.s.readline()==b'P6\n';assert b.s.readline()==b'320 240\n';assert b.s.readline()==b'255\n'
 data=b.s.read(230400);assert len(data)==230400;b.s.timeout=.05
 picture=Image.frombytes('RGB',(320,240),data);picture.save(out/'touch-swap-check.png')
 x,y=expected(2000,2000,1)
 if 66<=y<228:
  red,green,blue=picture.getpixel((x,y));assert red<80 and green>128 and blue>128,(red,green,blue)
 before=state();cmd('CLEAR','CLEAR OK');after=state();retained(before,after)
 saved=parse(cmd('SAVE','SAVE OK'))
 b.close();b=Board();logs.append(b.boot)
 assert 'CYD TOUCH TRACE READY' in b.boot
 final=state();assert final['swap']==1;retained(saved,final)
 (out/'touch-status.json').write_text(json.dumps(final,indent=2)+'\n')
 logs.append('TOUCH DEBUG VERIFIED: swapped/unswapped mapping, raw boundary clipping, synthetic DOT isolation, LCD pixel readback, clear retains limits, save/readback and reboot, no physical touches injected')
 print(logs[-1],flush=True)
finally:
 b.close();(out/'touch-hardware.log').write_text('\n'.join(logs))
