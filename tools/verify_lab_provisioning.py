"""Verify boot provisioning, removing only bundled files matching local sources."""
from board import Board
from pathlib import Path
paths=sorted(Path('data').glob('*.m'));log=[]
b=Board()
try:
 for p in paths:
  source=b.command('LOAD '+p.name,'END SCRIPT').replace('\r','')
  assert p.read_text().strip() in source,p
  log.append(source)
  log.append(b.command('REMOVE '+p.name,'REMOVED '+p.name))
 empty=b.command('LIST','END LIST');log.append(empty)
 assert not any(line.strip().endswith('.m') for line in empty.splitlines()),empty
finally:b.close()
# Opening the port restarts the ESP32. Setup must reinstall missing bundled files.
b=Board()
try:
 log.append(b.boot)
 listing=b.command('LIST','END LIST');log.append(listing)
 assert {line.strip() for line in listing.splitlines() if line.strip().endswith('.m')}=={p.name for p in paths}
 for p in paths:
  source=b.command('LOAD '+p.name,'END SCRIPT').replace('\r','')
  assert p.read_text().strip() in source,p
  log.append(source)
 b.command('LOAD lab03_plotting.m','END SCRIPT');b.command('EDITOR')
 print('BOOT PROVISIONING PASSED: ten missing labs and helper restored with exact sources')
finally:
 b.close();Path('docs/verification/provisioning.log').write_text('\n'.join(log))
