"""Remove only unchanged .m files created by hardware verification.

Each candidate is read back and compared with its exact test source before
REMOVE is sent. All other files are preserved. Leaves the RC editor ready.
"""
from board import Board
from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
known={
 'verification.m':(root/'tests/plotting.m').read_text(),
 'touchcheck.m':'1+2','ui.m':'1+2',
 'errorcheck.m':'a='+'('*24+'1'+')'*24+';',
 'inputcheck.m':"v=input('Voltage: '); assert(v==12); disp('INPUT PASS');",
 'nestedcheck.m':'if 1; '*7+'a='+'('*11+'1'+')'*11+';'+'end; '*7,
 'recursive.m':'function y=recursive(n)\nif n>0\ny=1+recursive(n-1);\nelse\ny=0;\nend\nend\n',
 'recursioncheck.m':'a=recursive(20);',
 'workspacecheck.m':'a=ones(1,2048);b=a;c=a;d=a;e=a;',
}
b=Board();removed=[];preserved=[]
try:
 listing=b.command('LIST','END LIST').replace('\r','').splitlines()
 names={line.strip() for line in listing if line.strip().endswith('.m')}
 for name,source in known.items():
  if name not in names:continue
  loaded=b.command('LOAD '+name,'END SCRIPT').replace('\r','')
  actual=loaded.split('BEGIN SCRIPT\n',1)[1].rsplit('END SCRIPT',1)[0]
  if actual.strip()!=source.strip():preserved.append(name);continue
  response=b.command('REMOVE '+name,'REMOVED '+name)
  assert 'ERROR' not in response,response
  removed.append(name);print('REMOVED '+name,flush=True)
 b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('EDITOR')
finally:b.close()
record={'removed':removed,'modified_test_files_preserved':preserved}
(root/'docs/verification/filesystem-cleanup.json').write_text(json.dumps(record,indent=2)+'\n')
