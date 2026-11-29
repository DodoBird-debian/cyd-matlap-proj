"""Execute interpreter edge cases on ESP32, preserving the editor and user files."""
from board import Board
from pathlib import Path
from PIL import Image
import re,time,json
root=Path(__file__).resolve().parents[1];b=Board();logs=[b.boot];created=[];original=None
prefix='interp_'+str(int(time.time()))
def cmd(text,marker=None,timeout=30):
 result=b.command(text,marker,timeout);logs.append('> '+text+'\n'+result)
 assert not any(term in result for term in ['Guru Meditation','Stack smashing','Brownout','abort() was called']),result
 print(text[:80],result[-180:].strip(),flush=True);return result
def buffer():
 value=b.command('BUFFER','END SCRIPT').replace('\\r\\n','\n').replace('\r','')
 return value.split('BEGIN SCRIPT\n',1)[1].split('\nEND SCRIPT',1)[0]
def put(name,source):logs.append(b.put(name,source));created.append(name)
try:
 status=cmd('STATUS','READY heap=');original={'filename':re.search(r'file=(\S+)',status)[1],'source':buffer()}
 (root/'tmp/pre-interpreter-review-editor.json').write_text(json.dumps(original))
 # Keep all cases, in original order, within the board's token-memory budget.
 # Each chunk runs in the same interpreter workspace as the native corpus.
 chunks=[s for file in ['interpreter_edges.m','interpreter_round2.m'] for s in (root/'tests'/file).read_text().split('\n\n') if s.strip()]
 for index,source in enumerate(chunks):
  put(prefix+'_'+str(index)+'.m',source)
  result=cmd('RUN','[OK]');assert '[ERROR]' not in result,result
  print('EDGE GROUP',index+1,'PASSED',flush=True)
 for source in ['x=.;','x=end;','std([1 2 3],2);',"sort([1 2],'bogus');",'f=@(x,x)x;',
                'A=[1 2];A([true false true]);','A=[true false];A(1)=NaN;',
                'A=[1 2];A(sin([true true]));','f=@()7;+f;',"f=@()7;f';",'x=disp(1);', 'x=true || +;', 'x=false && /2;', 'x=true || missing(,);',
                'x=false && (1+);', 'x=true || [1+];', "A=[1 2];A(':')=7;",
                '[a,b]=size([1 2])+1;', "[a,b]=size([1 2])';", '[a,b]=[size([1 2])];',
                '[a,b]=+size([1 2]);', 'A=[1 2];[a,b]=A(size(1));',
                '[a+b]=size([1 2]);', '[a(1),b]=size([1 2]);', '[a,,b]=size([1 2]);',
                '[]=size([1 2]);', 'if 1; else; elseif 1; end;', 'if 0; else; else; end;',
                'for k=[]; else; end;', 'while 0; elseif 1; end;', 'if 1; end x=2;']:
  cmd(source,'ERROR');cmd('assert(2+2==4);','REPL OK')
 cmd('x=true || '+'('*80+'1'+')'*80+';','ERROR');cmd('assert(2+2==4);','REPL OK')
 factory=prefix+'_factory.m';name=factory[:-2]
 put(factory,'function f='+name+'(scale)\nf=@(x)scale*x;\n')
 cmd('clear;f='+name+'(3);g='+name+'(7);assert(f(4)==12);assert(g(4)==28);assert(f(4)==12);','REPL OK')
 definition=prefix+'_def.m'
 put(definition,'offset=2;\nf=@(x)missing(x)+offset;\n');cmd('RUN','[OK]')
 result=cmd('f(3);','ERROR');assert definition+':2:' in result,result
 cmd('clear;A=ones(1,2048);f=@()A;g=@()A;h=@()A;i=@()A;','ERROR')
 assert 'Workspace memory limit' in logs[-1]
 cmd('clear;f=@(x)x;for k=1:110;previous=f;f=@(x)previous(x);end;','ERROR')
 assert 'Function capture nesting limit' in logs[-1]
 cmd('clear;A=ones(1,2048);f=@()A;g=f;h=f;i=f;clear A;assert(sum(i())==2048);','REPL OK')
 cmd('clear;mask=[true false];','REPL OK');cmd('UI WORKSPACE','UI READY')
 b.s.timeout=35;b.send('SCREEN')
 assert b.s.readline()==b'P6\n';assert b.s.readline()==b'320 240\n';assert b.s.readline()==b'255\n'
 data=b.s.read(230400);assert len(data)==230400;b.s.timeout=.05
 Image.frombytes('RGB',(320,240),data).save(root/'docs/verification/logical-workspace.png')
 cmd('clear;clf;assert(2+2==4);','REPL OK')
 logs.append(cmd('STATUS','READY heap='))
 logs.append('INTERPRETER HARDWARE REVIEW PASSED: all edge groups, invalid-input recovery, lexical closures, logical indexing, capture budgets and source diagnostics')
 print(logs[-1],flush=True)
finally:
 try:
  b.command('STOP','STOP requested');b.drain(.3)
  for name in created:cmd('REMOVE '+name,'REMOVED '+name)
  if original:
   cmd('LOAD '+original['filename'],'END SCRIPT');cmd('BEGIN','READY send script')
   for line in original['source'].splitlines():b.send(line)
   cmd('.END','UPLOAD OK');cmd('EDITOR')
 finally:
  b.close();(root/'docs/verification/interpreter-review.log').write_text('\n'.join(logs))
