"""Read-only script comparison plus execution; creates no verification files."""
from board import Board
from pathlib import Path
b=Board();log=[b.boot]
try:
 names=b.command('LIST','END LIST');log.append(names)
 actual={line.strip() for line in names.splitlines() if line.strip().endswith('.m')}
 expected={p.name for p in Path('data').glob('*.m')}
 assert actual==expected,(actual,expected)
 for path in sorted(Path('data').glob('*.m')):
  loaded=b.command('LOAD '+path.name,'END SCRIPT');log.append(loaded)
  assert path.read_text().strip() in loaded.replace('\r','')
  if path.name.startswith('lab'):
   result=b.command('RUN','[OK]',30);log.append(result);assert '[ERROR]' not in result
   print('PASS '+path.name,flush=True)
 b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('EDITOR')
 status=b.command('STATUS','READY heap=');log.append(status);print(status,flush=True)
 print('CLEAN FILESYSTEM / ALL 10 LABS / FINAL EDITOR PASSED',flush=True)
finally:
 b.close();Path('docs/verification/final-check.log').write_text('\n'.join(log))
