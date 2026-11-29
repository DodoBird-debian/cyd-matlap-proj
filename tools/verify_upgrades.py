"""Exercise new UI through the production tap dispatcher on the connected CYD.

Backs up and restores the editor; uses uniquely named temporary scripts only.
Requires default RC guide resistance (1000) and enabled auto indentation.
No optional GPIOs are activated. Captures are actual LCD memory readbacks.
"""
from board import Board
from pathlib import Path
from PIL import Image
import re,time,json,sys
root=Path(__file__).resolve().parents[1];out=root/'docs/verification';logs=[]
b=Board();logs.append(b.boot);created=[];original=None
prefix='qa_'+str(int(time.time()))
def cmd(text,marker=None,timeout=20):
 response=b.command(text,marker,timeout);logs.append('> '+text+'\n'+response)
 assert not any(x in response for x in ['Guru Meditation','Stack smashing','Brownout']),response
 print(text[:70],response[-160:].strip(),flush=True);return response
def state():
 response=cmd('UISTATE','PLOTTOOLS')
 main,plot=response.split('PLOTTOOLS',1)
 result=dict(re.findall(r'(\w+)=([^\s]+)',main))
 result.update({('plot_cursor' if key=='cursor' else key):value for key,value in re.findall(r'(\w+)=([^\s]+)',plot)})
 result['command']=re.search(r'command=([^\r\n]*)',main)[1]
 return result
def buffer():
 response=cmd('BUFFER','END SCRIPT').replace('\\r\\n','\n').replace('\r','')
 return response.split('BEGIN SCRIPT\n',1)[1].split('\nEND SCRIPT',1)[0]
def put(suffix,source):
 name=prefix+'_'+suffix+'.m';logs.append(b.put(name,source));created.append(name);return name
def tap(x,y,marker='TAP OK'):return cmd(f'TAP {x} {y}',marker)
def tools(item):
 cmd('UI TOOLS','UI READY');tap(80+(item%2)*160,40+(item//2)*29)
def capture(name,force=False):
 if '--no-capture' in sys.argv and not force:return
 b.s.timeout=35;b.send('SCREEN')
 assert b.s.readline()==b'P6\n';assert b.s.readline()==b'320 240\n';assert b.s.readline()==b'255\n'
 data=b.s.read(320*240*3);assert len(data)==320*240*3;b.s.timeout=.05
 Image.frombytes('RGB',(320,240),data).save(out/(name+'.png'));print('CAPTURED',name,flush=True)
try:
 status=cmd('STATUS','READY heap=');name=re.search(r'file=(\S+)',status)[1]
 original={'filename':name,'source':buffer(),'keyboard':state()['keyboard']};
 if original['keyboard']=='0':tap(170,12)
 (root/'tmp/pre-upgrade-ui-editor.json').write_text(json.dumps(original))
 device=cmd('DEVICE','DEVICE rotation=');mask=int(re.search(r'gpio_outputs=([0-9a-f]+)',device)[1],16)
 assert mask & ((1<<4)|(1<<16)|(1<<17))==0,device
 bench=cmd('BENCH','BENCH DONE');assert 'PRECISION float' in bench and 'PRECISION double' in bench
 (out/'precision-benchmark.log').write_text(bench)
 put('edit','abc')
 # END then ordinary keyboard insertion, undo and redo.
 tap(292,228);tap(16,132);assert buffer().strip()=='abcq'
 tools(0);assert buffer().strip()=='abc';tools(1);assert buffer().strip()=='abcq'
 # Select from HOME to two characters; copy, END, paste, cut, undo.
 tap(238,228);tools(2);tap(80,228);tap(80,228);tools(3)
 tap(292,228);tools(5);assert buffer().strip()=='abcqab'
 tap(238,228);tools(2);tap(80,228);tap(80,228);tools(4);assert buffer().strip()=='cqab'
 tools(0);assert buffer().strip()=='abcqab'
 # Keyboard hide/show, function shortcuts and template insertion.
 tap(170,12);assert state()['keyboard']=='0';capture('editor-reading')
 tap(170,12);assert state()['keyboard']=='1';tap(20,105);assert '()' in buffer()
 tap(260,105);tap(80,68);assert 'for k=1:10' in buffer();capture('editor-upgraded')
 # A fresh script: newline inside a block inherits indentation.
 put('indent','for k=1:3')
 tap(292,228);tap(292,204)
 assert '\n  \n' in buffer() or buffer().endswith('\n  '),repr(buffer())
 # Runtime error location and jump from visible result footer.
 bad=put('error','A=zeros(2,3); B=zeros(2,2);\nx=A*B;')
 result=cmd('RUN','[ERROR]');assert bad+':2:4:' in result and '2x3 by 2x2' in result,result
 tap(180,228);assert state()['keyboard']=='0';assert int(state()['cursor'])==len('A=zeros(2,3); B=zeros(2,2);\nx=A')
 capture('error-location')
 # Errors in another function open a preview without losing the parent buffer.
 function=put('fn','function y=broken(x)\ny=missing(x);')
 parent=put('parent',function[:-2]+'(1);')
 result=cmd('RUN','[ERROR]');assert function+':2:' in result,result
 tap(180,228);assert state()['readonly']=='1'
 assert 'file='+function in cmd('STATUS','READY heap=')
 tap(295,12);assert 'file='+parent in cmd('STATUS','READY heap=')
 assert buffer().strip()==function[:-2]+'(1);'
 # Input must force a usable keyboard even when editor keyboard is hidden.
 put('input',"x=input('Number: ');assert(x==12);")
 cmd('RUN','INPUT Number:')
 capture('input-hidden-keyboard',force=True)
 tap(16,204);tap(16,132);tap(48,132);tap(16,204);tap(292,228,'[OK]')
 # Workspace preserves state under RUN, while CLEAR_RUN removes prior names.
 put('state','counter=counter+1;')
 cmd('counter=4; A=[1 2 3;4 5 6;7 8 9];','REPL OK');cmd('RUN','[OK]');cmd('assert(counter==5);','REPL OK')
 cmd('CLEAR_RUN','[ERROR]');assert 'Undefined variable: counter' in logs[-1]
 cmd('counter=4; A=[1 2 3;4 5 6;7 8 9];','REPL OK');cmd('UI WORKSPACE','UI READY');capture('workspace')
 tap(130,40);assert state()['view']=='12';capture('matrix-inspector');tap(295,228)
 # On-device console: type 1+2; enter, history up/down, draft restoration.
 cmd('UI CONSOLE','UI READY');tap(16,204);tap(16,132);tap(16,156);tap(48,132);tap(292,204,'REPL OK')
 assert state()['history']=='1';assert '3' in cmd('disp(ans);','REPL OK')
 cmd('UI CONSOLE','UI READY');tap(130,228);assert state()['command']=='1+2';capture('command-console')
 tap(180,228);assert state()['command']==''
 # Measurement cursors snap to stored samples and retain independent A/B.
 cmd('figure;plot([0 1 2 3],[0 1 4 9]);grid on;','REPL OK')
 tap(165,12);assert state()['enabled']=='1';tap(130,114);assert state()['a']=='1'
 tap(60,204);tap(240,70);assert state()['b']=='1';capture('plot-cursors')
 before=state()['bounds'];tap(100,204);assert state()['bounds']!=before
 before=state()['bounds'];tap(120,228);assert state()['bounds']!=before
 tap(205,204);assert state()['a']=='0';assert state()['bounds']=='0,3,-0.54,9.54'
 cmd('figure;subplot(2,1,1);plot(1:5);subplot(2,1,2);stem([4 2 3]);','REPL OK')
 
 if state()['enabled']=='0':tap(165,12)
 panel=state()['panel'];tap(285,204);assert state()['panel']!=panel;capture('plot-panel-enlarged')
 # All guided experiments run through their actual touch button.
 for index in range(10):
  cmd('UI GUIDES','UI READY')
  if index>=7:tap(285,228)
  tap(130,40+(index%7)*25)
  if index==2:capture('guided-lab')
  tap(80,164,'[OK]');assert 'Guided checks passed' in logs[-1],logs[-1]
  # Guides edit a recovery buffer; no personal named file is saved automatically.
 # Change RC resistance through the actual parameter keyboard, run, restore it.
 cmd('UI GUIDES','UI READY');tap(130,90);tap(140,130)
 for _ in range(4):tap(240,204)
 # Console test left symbols enabled; 2 is column 1, 0 is column 9.
 tap(48,132)
 for _ in range(3):tap(304,132)
 tap(265,104);tap(80,164,'[OK]');cmd('assert(R==2000);','REPL OK')
 # Persist hidden keyboard and disabled indentation, then reset the actual board.
 cmd('EDITOR')
 if state()['keyboard']=='0':tap(170,12)
 tap(170,12)
 cmd('UI TOOLS','UI READY');tap(160,230)
 b.close();b=Board();logs.append(b.boot)
 assert state()['keyboard']=='0'
 cmd('UI GUIDES','UI READY');tap(130,90);tap(80,164,'[OK]');cmd('assert(R==2000);','REPL OK')
 put('noindent','for k=1:3');tap(170,12);tap(292,228);tap(292,204)
 assert '\n  ' not in buffer()
 cmd('UI TOOLS','UI READY');tap(160,230)
 cmd('UI GUIDES','UI READY');tap(130,90);tap(140,130)
 tap(16,204) # Alphabet keyboard resets on reboot; switch back to symbols.

 for _ in range(4):tap(240,204)
 tap(16,132)
 for _ in range(3):tap(304,132)
 tap(265,104)
 # The immutable original must reject typing and Save; MAKE COPY detaches it.
 cmd('UI GUIDES','UI READY');tap(130,40);tap(140,198)
 assert state()['readonly']=='1';source=buffer()
 if state()['keyboard']=='0':tap(170,12)
 tap(16,132);assert buffer()==source
 cmd('SAVE','read only');tools(8);assert state()['readonly']=='0'
 # Numeric edge cases execute on the actual processor.
 for expression in ['x=sin(2*pi*(0:2047)/64);assert(max(abs(ifft(fft(x))-x))<0.0001);',
                    'A=1e-20*[3 1;1 2];b=1e-20*[9;8];x=A\\b;assert(max(abs(x-[2;3]))<0.0001);']:
  cmd('clear;'+expression,'REPL OK',40)
 for expression in ['[1 1;1 1.0000001]\\[1;2];','tf(1,[1 NaN]);','step(tf(1,[1 1]),[0 1j]);']:
  cmd(expression,'ERROR')
 cmd('clear;assert(2+2==4);clf;','REPL OK')
 logs.append('UPGRADE HARDWARE TESTS PASSED');print(logs[-1],flush=True)
finally:
 # Only the uniquely named files created by this verifier are removed.
 for name in dict.fromkeys(created):
  if name.startswith(prefix+'_'):
   cmd('REMOVE '+name,'REMOVED '+name)
 if original:
  cmd('LOAD '+original['filename'],'END SCRIPT')
  cmd('BEGIN','READY send script')
  for line in original['source'].splitlines():b.send(line)
  cmd('.END','UPLOAD OK');cmd('EDITOR')
  if state()['keyboard']!=original['keyboard']:tap(170,12)
 b.close();(out/'upgrades.log').write_text('\n'.join(logs))
