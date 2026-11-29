"""Hardware acceptance for settings, rotation, input, uploads, and recovery.

RGB outputs and LDR sampling remain disabled: actual pins have not been supplied.
"""
from board import Board
from pathlib import Path
import re,time,json
root=Path(__file__).resolve().parents[1]
logs=[];b=Board();logs.append(b.boot)
def cmd(c,marker=None,timeout=15):
 out=b.command(c,marker,timeout);logs.append('> '+c+'\n'+out)
 print(c[:100],out[-180:].strip(),flush=True)
 assert not any(s in out for s in ['Guru Meditation','Stack smashing','Brownout']),out
 return out
def device():
 out=cmd('DEVICE','DEVICE rotation=')
 return dict(re.findall(r'(\w+)=([^\s]+)',out))
def send_long(line):
 payload=line.encode()
 for start in range(0,len(payload),96):
  b.s.write(payload[start:start+96]);b.s.flush();time.sleep(.015)
try:
 title=re.search(r'SPLASH title at=(\d+) duration=(\d+)',b.boot)
 names=re.search(r'SPLASH names at=(\d+) duration=(\d+)',b.boot)
 assert title and names,b.boot
 assert title[2]==names[2]=='2000' and 2000<=int(names[1])-int(title[1])<2200,b.boot
 d=device();assert d['rotation']=='3' and d['led_enabled']=='0' and d['ldr']=='-1',d
 cmd('INVERT ON','DEVICE SAVED');cmd('THEME DARK','DEVICE SAVED')
 cmd('INVERT OFF','DEVICE SAVED');assert device()['inversion']=='0'
 cmd('INVERT ON','DEVICE SAVED');cmd('THEME LIGHT','DEVICE SAVED');assert device()['theme']=='light'
 cmd('THEME DARK','DEVICE SAVED')
 cmd('AUTOBRIGHT OFF','DEVICE SAVED');cmd('CAL RESET','DEVICE SAVED');cmd('ROTATE 3','DEVICE SAVED')
 assert 'e8' in cmd('LCDID','LCD D3=')
 assert 'MAPPED 319 239' in cmd('MAPTOUCH 200 200','MAPPED')
 cmd('ROTATE 1','DEVICE SAVED');assert '28' in cmd('LCDID','LCD D3=')
 assert 'MAPPED 0 0' in cmd('MAPTOUCH 200 200','MAPPED')
 cmd('ROTATE 180','DEVICE SAVED');assert device()['rotation']=='3'
 for c in ['CAL 200 200 200 3800 0 1','CAL 200 3800 200 3800 7 1','ROTATE 2','RGB 12 16 17 0','RGB 4 4 17 0','RGB 4 -1 17 0','LDR 27 300 3500','BRIGHTNESS 0']:
  assert 'ERROR' in cmd(c,'ERROR'),c
 d=device();assert d['rotation']=='3' and d['led_enabled']=='0' and d['auto']=='0'
 cmd('AUTOBRIGHT ON','DEVICE SAVED');assert device()['auto_active']=='0'
 cmd('AUTOBRIGHT OFF','DEVICE SAVED')
 cmd('BRIGHTNESS 64','DEVICE SAVED');d=device();assert d['duty']=='64' and d['pwm']=='64',d
 cmd('BRIGHTNESS 255','DEVICE SAVED');assert device()['pwm']=='256' # ESP32 LEDC represents 100% duty as 2**8.
 cmd('BRIGHTNESS 180','DEVICE SAVED')
 cmd('CAL 200 3800 200 3800 1 1','DEVICE SAVED')
 assert 'MAPPED 0 239' in cmd('MAPTOUCH 200 3800','MAPPED')
 cmd('CAL RESET','DEVICE SAVED')
 # Exercise the actual four-cross calibration handler using sensor coordinates.
 cmd('EDITOR');cmd('TAP 295 12','TAP OK');cmd('TAP 150 176','TAP OK');cmd('TAP 150 76','TAP OK')
 points=[(20,40),(300,40),(300,220),(20,220)]
 raw=[(round(200+(319-x)*3600/319),round(200+(239-y)*3600/239)) for x,y in points]
 for x,y in raw:cmd(f'RAWTOUCH {x} {y} 600','RAWTOUCH OK')
 d=device();assert d['reference']=='3',d
 for expected,(x,y) in zip(points,raw):
  p=re.search(r'MAPPED (\d+) (\d+)',cmd(f'MAPTOUCH {x} {y}','MAPPED'))
  assert abs(int(p[1])-expected[0])<=1 and abs(int(p[2])-expected[1])<=1
 b.close();b=Board();logs.append(b.boot);assert device()['reference']=='3'
 cmd('CAL RESET','DEVICE SAVED')
 # Empty files must remain valid scripts through SAVE/LOAD.
 logs.append(b.put('review_empty.m',''));cmd('LOAD review_empty.m','END SCRIPT');cmd('RUN','[OK]')
 # Input-title taps must not cancel; the actual CANCEL hitbox must cancel.
 logs.append(b.put('review_input.m',"v=input('Voltage: '); assert(v==12);"))
 cmd('RUN','INPUT Voltage:');assert device()['phase']=='input'
 cmd('TAP 20 12','TAP OK');assert device()['phase']=='input'
 cmd('12','[OK]')
 cmd('RUN','INPUT Voltage:');cmd('TAP 295 12','[ERROR]');assert device()['phase']=='stopped'
 # Guard nested input expressions with the same ESP32 stack protection.
 cmd('RUN','INPUT Voltage:');cmd('('*35+'1'+')'*35,'[ERROR]')
 # An overlong line must never execute its surviving tail.
 send_long('x'*16385+"disp('TAIL_MUST_NOT_RUN')\n")
 response=b.drain(.5);logs.append(response)
 assert 'serial line too long' in response and 'TAIL_MUST_NOT_RUN' not in response,response
 cmd('assert(2+2==4);','REPL OK')
 cmd('BEGIN','READY send script')
 for _ in range(180):send_long('%'+'x'*98+'\n')
 send_long("disp('UPLOAD_TAIL_MUST_NOT_RUN')\n.END\n")
 response=b.drain(.5);logs.append(response)
 assert 'UPLOAD REJECTED' in response and 'UPLOAD_TAIL_MUST_NOT_RUN' not in response,response
 cmd('assert(2+2==4);','REPL OK')
 # Save within the autosave debounce window, then reset the ESP32.
 logs.append(b.put('review_quick.m','1'))
 cmd('SAVE review_quick.m','Saved review_quick.m');cmd('TAP 292 228','TAP OK')
 cmd('TAP 16 204','TAP OK');cmd('TAP 16 156','TAP OK');cmd('TAP 48 132','TAP OK')
 assert '1+2' in cmd('BUFFER','END SCRIPT')
 cmd('SAVE review_quick.m','Saved review_quick.m')
 b.close();b=Board();logs.append(b.boot)
 assert '1+2' in cmd('BUFFER','END SCRIPT')
 # Console scrolling must stop at its first page rather than accumulating debt.
 cmd('clf;for k=1:50;disp(k);end;','REPL OK')
 for _ in range(6):cmd('TAP 245 228','TAP OK')
 before=int(re.search(r'scroll=(\d+)',cmd('STATUS','READY heap='))[1])
 assert before==33,before
 cmd('TAP 295 228','TAP OK')
 after=int(re.search(r'scroll=(\d+)',cmd('STATUS','READY heap='))[1]);assert after==23,after
 # Run former UB numeric conversions and then reuse the interpreter.
 for c in ["char(NaN);","char(1e30);","fprintf('%d',Inf);","fprintf('%d',1e30);"]:
  cmd(c,'ERROR');assert device()['phase']=='error';cmd('assert(2+2==4);','REPL OK')
 cmd('figure;step(tf(1,[1 1]),0:0.1:2);','REPL OK')
 for name in ['review_empty.m','review_input.m','review_quick.m']:
  cmd('REMOVE '+name,'REMOVED '+name)
 cmd('ROTATE 3','DEVICE SAVED');cmd('INVERT ON','DEVICE SAVED');cmd('THEME DARK','DEVICE SAVED');cmd('BRIGHTNESS 180','DEVICE SAVED');cmd('CAL RESET','DEVICE SAVED')
 cmd('LOAD lab03_plotting.m','END SCRIPT');cmd('EDITOR');cmd('DEVICE','DEVICE rotation=')
 print('HARDWARE DEVICE REVIEW PASSED',flush=True)
finally:
 b.close();(root/'docs/verification/device-review.log').write_text('\n'.join(logs))
