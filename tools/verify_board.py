from board import Board
from pathlib import Path
import re,time,json
Path('docs/verification').mkdir(parents=True,exist_ok=True)
b=Board();log=[b.boot]
def command(cmd, marker=None, timeout=10):
 out=b.command(cmd,marker,timeout);log.append('> '+cmd+'\n'+out)
 print(cmd, out[-180:].strip(),flush=True)
 assert not any(s in out for s in ['Guru Meditation','Stack smashing','Brownout','assert failed','FAIL lab']),out
 return out
try:
 command('STATUS','READY heap=')
 log.append(b.put('removecheck.m','x=1;'))
 command('REMOVE removecheck.m','REMOVED removecheck.m')
 command('A=[1 2;3 4]; assert(A(:)==[1;3;2;4]);','REPL OK')
 command('assert(0^0==1); assert(3^2==9); assert(abs(sqrt(-1)-j)<0.0001); assert(abs(angle(-1)-pi)<0.0001);','REPL OK')
 for path in sorted(Path('data').glob('*.m')):
  out=b.put(path.name,path.read_text());log.append('> PUT '+path.name+'\n'+out)
  loaded=command('LOAD '+path.name,'END SCRIPT')
  assert path.read_text().strip() in loaded.replace('\r',''),loaded
 for path in sorted(Path('data').glob('lab*.m')):
  command('LOAD '+path.name,'END SCRIPT')
  result=command('RUN','[OK]',30)
  assert '[ERROR]' not in result
 for path in [Path('tests/symbolic.m'),Path('tests/plotting.m')]:
  log.append(b.put('verification.m',path.read_text()))
  command('RUN','[OK]',30)
 for i in range(3):
  result=command('TEST','TEST SUMMARY',40)
  assert 'TEST SUMMARY 10/10' in result,result
 # On-device keyboard and menu use the same tap dispatch as physical XPT2046 events.
 command('EDITOR'); command('TAP 295 12'); command('TAP 150 148') # Menu -> Clear
 assert 'bytes=0' in command('STATUS','READY heap=')
 command('TAP 16 204') # symbols
 for x,y in [(16,132),(176,156),(16,132),(304,204)]:command(f'TAP {x} {y}') # 1=1 + newline
 out=command('BUFFER','END SCRIPT');assert '1=1' in out,out
 command('TAP 247 204') # delete newline
 command('TAP 247 204') # delete last 1
 command('TAP 247 204') # delete =
 command('TAP 247 204') # delete first 1
 for x,y in [(16,132),(16,156),(48,132)]:command(f'TAP {x} {y}') # 1+2
 out=command('BUFFER','END SCRIPT');assert '1+2' in out,out
 command('SAVE touchcheck.m','Saved touchcheck.m')
 command('RUN','[OK]');out=command('BUFFER','END SCRIPT');assert '1+2' in out
 command('LOAD touchcheck.m','END SCRIPT')
 for source,expected in [('A=zeros(100,100);','Array limit'),('while 1; end;','Execution limit'),('a='+'('*24+'1'+')'*24+';','limit')]:
  log.append(b.put('errorcheck.m',source))
  out=command('RUN','[ERROR]',30);assert expected in out,out
  command('assert(2+2==4);','REPL OK')
 # Cancellation must remain available while a script waits for user input.
 log.append(b.put('inputcheck.m',"v=input('Voltage: '); assert(v==12); disp('INPUT PASS');"))
 command('RUN','INPUT Voltage:')
 out=command('12','[OK]');assert 'INPUT PASS' in out,out
 command('RUN','INPUT Voltage:')
 command('STOP','[ERROR]')
 command('LOAD lab03_plotting.m','END SCRIPT'); command('RUN','[OK]');command('EDITOR')
 command('TOUCH','TOUCH raw=');command('LCDID','LCD D3=')
 command('STATUS','READY heap=')
 print('BOARD VERIFICATION PASSED',flush=True)
finally:
 b.close();Path('docs/verification/board.log').write_text('\n'.join(log))
