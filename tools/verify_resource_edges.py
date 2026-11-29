"""Stress script/token memory and recovery on a real board; optional GPIOs stay disabled."""
from board import Board
from pathlib import Path
import time,re,json
root=Path(__file__).resolve().parents[1]
b=Board();logs=[b.boot];created=[];original=None
prefix='edge_'+str(int(time.time()))
def cmd(text,marker=None,timeout=20):
 result=b.command(text,marker,timeout);logs.append('> '+text+'\n'+result)
 assert not any(term in result for term in ['Guru Meditation','Stack smashing','Brownout','abort() was called']),result
 print(text[:70],result[-220:].strip(),flush=True);return result
def put(label,source):
 name=prefix+'_'+label+'.m';result=b.put(name,source);logs.append(result);created.append(name);return name
try:
 status=cmd('STATUS','READY heap=');name=re.search(r'file=(\S+)',status)[1]
 source=cmd('BUFFER','END SCRIPT').replace('\\r\\n','\n').replace('\r','').split('BEGIN SCRIPT\n',1)[1].split('\nEND SCRIPT',1)[0]
 original={'filename':name,'source':source};(root/'tmp/pre-resource-editor.json').write_text(json.dumps(original))
 put('tokens','1;'*8000)
 assert 'Not enough memory' in cmd('RUN','[ERROR]',30)
 cmd('clear;assert(2+2==4);','REPL OK')
 put('workspace',';'.join('v'+str(i)+'=1' for i in range(100))+';')
 assert 'Workspace memory limit' in cmd('CLEAR_RUN','[ERROR]')
 cmd('clear;assert(2+2==4);','REPL OK')
 put('symbols','syms '+' '.join('s'+str(i) for i in range(100)))
 assert 'Workspace memory limit' in cmd('CLEAR_RUN','[ERROR]')
 cmd('clear;assert(2+2==4);','REPL OK')
 put('loop','while 1;end;')
 assert 'Execution limit' in cmd('CLEAR_RUN','[ERROR]',120)
 cmd("clear;text='abc';text(1)=Inf;",'ERROR')
 cmd("assert(text=='abc');",'REPL OK')
 cmd('clear;clf;assert(2+2==4);','REPL OK')
 logs.append(cmd('STATUS','READY heap='))
 logs.append('RESOURCE EDGE TESTS PASSED');print(logs[-1],flush=True)
finally:
 try:
  b.command('STOP','STOP requested');b.drain(.5)
  for name in created:cmd('REMOVE '+name,'REMOVED '+name)
  if original:
   cmd('LOAD '+original['filename'],'END SCRIPT');cmd('BEGIN','READY send script')
   for line in original['source'].splitlines():b.send(line)
   cmd('.END','UPLOAD OK');cmd('EDITOR')
 finally:
  b.close();(root/'docs/verification/resource-edges.log').write_text('\n'.join(logs))
