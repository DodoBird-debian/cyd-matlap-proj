"""Reboot during INPUT immediately after editing, plus private-frame recovery.

Uses uniquely named scripts, preserves the original editor/keyboard preference,
and removes only its own fixtures. Named script files are never autosaved by RUN.
"""
from board import Board
from pathlib import Path
import json,re,time
root=Path(__file__).resolve().parents[1];logs=[];b=Board();logs.append(b.boot)
created=[];original=None;prefix='recover_'+str(int(time.time()))
def cmd(text,marker=None,timeout=20):
 response=b.command(text,marker,timeout);logs.append('> '+text+'\n'+response)
 assert not any(term in response for term in ['Guru Meditation','Stack smashing','Brownout','abort() was called']),response
 print(text[:90],response[-180:].strip(),flush=True);return response
def script(response):
 response=response.replace('\\r\\n','\n').replace('\r','')
 return response.split('BEGIN SCRIPT\n',1)[1].split('\nEND SCRIPT',1)[0]
def buffer():return script(b.command('BUFFER','END SCRIPT'))
def keyboard():return re.search(r'keyboard=(\d)',b.command('UISTATE','PLOTTOOLS'))[1]
def reboot():
 global b
 b.close();b=Board();logs.append(b.boot)
def put(name,source):
 logs.append(b.put(name,source));created.append(name)
try:
 status=cmd('STATUS','READY heap=')
 original={'filename':re.search(r'file=(\S+)',status)[1],'source':buffer(),'keyboard':keyboard()}
 (root/'tmp/pre-run-recovery-editor.json').write_text(json.dumps(original))
 if original['keyboard']=='0':cmd('TAP 170 12','TAP OK')
 for mode in ['RUN','CLEAR_RUN','CONSOLE','TEST']:
  name=prefix+'_'+mode.lower()+'.m'
  source="value=input('Recovery "+mode+": ');\n"
  put(name,source)
  # Send all three actions together so the normal idle debounce cannot save
  # between the last editor keystroke and starting execution.
  execution="probe=input('Recovery CONSOLE: ');" if mode=='CONSOLE' else mode
  b.send('TAP 292 228\nTAP 100 105\n'+execution)
  marker='TEST lab01_matrices.m' if mode=='TEST' else 'INPUT Recovery '+mode+':'
  response=b.until(marker,20);logs.append(response)
  assert 'ERROR' not in response,response
  reboot()
  actual=buffer();expected=source.replace(';\n',';;\n')
  assert actual==expected,(mode,actual,expected)
  logs.append(mode+' REBOOT RECOVERED '+repr(actual));print(logs[-1],flush=True)
  assert 'file='+name in cmd('STATUS','READY heap=')
  # Autosave must protect the editor without silently replacing the named .m.
  cmd('LOAD '+name,'END SCRIPT');assert buffer()==source
 # Verify idle autosave still saves both source and filename after Save As.
 idle=prefix+'_idle.m';created.append(idle)
 cmd('SAVE '+idle,'Saved '+idle)
 b.send('TAP 292 228\nTAP 100 105')
 response=b.until('TAP OK');logs.append(response)
 time.sleep(3)
 assert 'dirty=0' in cmd('STATUS','READY heap=')
 reboot();assert buffer()==expected
 assert 'file='+idle in cmd('STATUS','READY heap=')
 logs.append('IDLE AUTOSAVE SOURCE AND FILENAME SURVIVED REBOOT')
 # Crossing the parameter workspace limit must preserve caller state and depth.
 name=prefix+'_frame.m';function=name[:-2]
 params=','.join('p'+str(i) for i in range(100));args=','.join('1' for _ in range(100))
 put(name,'function y='+function+'('+params+')\ny=1;\n')
 response=cmd('clear;kept=42;'+function+'('+args+');','ERROR')
 assert 'Workspace memory limit' in response and name+':1:' in response,response
 cmd('assert(kept==42);','REPL OK')
 # Repeated ordinary function calls after the rejected frame must still work.
 for _ in range(6):cmd('[a,b]=two_resistors(100,200);assert(a==300);assert(abs(b-66.6667)<0.001);','REPL OK')
 cmd('clear;clf;','REPL OK')
 logs.append('RUN RECOVERY TESTS PASSED: RUN, CLEAR_RUN, console, TEST and idle recovery survived five real reboots; failed parameter binding preserved caller state')
 print(logs[-1],flush=True)
finally:
 try:
  b.command('STOP','STOP requested');b.drain(.3)
  for name in created:cmd('REMOVE '+name,'REMOVED '+name)
  if original:
   cmd('LOAD '+original['filename'],'END SCRIPT');cmd('BEGIN','READY send script')
   for line in original['source'].splitlines():b.send(line)
   cmd('.END','UPLOAD OK');cmd('EDITOR')
   if keyboard()!=original['keyboard']:cmd('TAP 170 12','TAP OK')
 finally:
  b.close();(root/'docs/verification/run-recovery.log').write_text('\n'.join(logs))
