from board import Board
from pathlib import Path
b=Board();log=[]
def run(name,source):
 log.append(b.put(name,source));b.send('RUN')
 result=b.until('[ERROR]',20);log.append(result)
 assert 'limit' in result.lower(),result
 good=b.command('clear; assert(2+2==4);','REPL OK');log.append(good)
 print('RECOVERED '+name,flush=True)
try:
 run('nestedcheck.m','if 1; '*7+'a='+'('*11+'1'+')'*11+';'+'end; '*7)
 log.append(b.put('recursive.m','function y=recursive(n)\nif n>0\ny=1+recursive(n-1);\nelse\ny=0;\nend\nend\n'))
 run('recursioncheck.m','a=recursive(20);')
 run('workspacecheck.m','a=ones(1,2048);b=a;c=a;d=a;e=a;')
 b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('EDITOR')
 log.append(b.command('STATUS','READY heap='))
 print('NESTED BLOCK / RECURSION / WORKSPACE RECOVERY PASSED',flush=True)
finally:
 b.close();Path('docs/verification/limits.log').write_text('\n'.join(log))
