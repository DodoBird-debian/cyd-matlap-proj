from board import Board
from pathlib import Path
b=Board();log=[b.boot]
try:
 for i in range(3):
  result=b.command('TEST','TEST SUMMARY',45);log.append(result)
  assert 'TEST SUMMARY 10/10' in result,result
  print(result[result.index('TEST SUMMARY'):].strip(),flush=True)
 b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('clear;clf;','REPL OK');b.command('EDITOR')
 log.append(b.command('STATUS','READY heap='));log.append(b.command('DEVICE','DEVICE rotation='))
finally:
 b.close();Path('docs/verification/repeated-suites.log').write_text('\n'.join(log))
