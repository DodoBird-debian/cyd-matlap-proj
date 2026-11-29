"""Exercise real NVS persistence; --prepare runs before the firmware upgrade.

Original user settings are saved locally and restored by the post-upgrade test.
No unknown GPIO or ADC input is enabled.
"""
from board import Board
from pathlib import Path
import sys,re,json
root=Path(__file__).resolve().parents[1];snapshot=root/'tmp/settings-before-persistence.json'
logs=[];b=Board();logs.append(b.boot)
def cmd(c,marker=None):
 out=b.command(c,marker);logs.append('> '+c+'\n'+out);print(c,out[-140:].strip(),flush=True);return out
def state():return dict(re.findall(r'(\w+)=([^\s]+)',cmd('DEVICE','DEVICE rotation=')))
def reboot():
 global b
 b.close();b=Board();logs.append(b.boot)
def expect_test_state(auto,mode,duty='96'):
 d=state()
 for key,value in {'rotation':'1','inversion':'0','theme':'light','cal':'240,3740,220,3760','reference':'1','swap':'0','duty':duty,'auto':auto,'auto_active':'0','ldr':'-1','ldr_mode':mode}.items():assert d[key]==value,(key,d)
 return d
try:
 if '--prepare' in sys.argv:
  original=state();assert original['ldr']=='-1',original
  snapshot.write_text(json.dumps(original,indent=2)+'\n')
  for c in ['ROTATE 1','INVERT OFF','THEME LIGHT','BRIGHTNESS 96','CAL 240 3740 220 3760 0 1']:cmd(c,'DEVICE SAVED')
  d=state();assert d['rotation']=='1' and d['cal']=='240,3740,220,3760' and d['duty']=='96'
  print('PRE-UPGRADE SETTINGS PREPARED',flush=True)
 else:
  expect_test_state('0','inverse') # Includes migration from previous firmware.
  cmd('AUTOBRIGHT ON','DEVICE SAVED');cmd('LDRMODE NORMAL','DEVICE SAVED')
  reboot();expect_test_state('1','normal')
  cmd('EDITOR');cmd('TAP 295 12','TAP OK');cmd('TAP 150 176','TAP OK')
  cmd('TAP 230 180','TAP OK') # Inverse direction through the real settings UI.
  cmd('TAP 100 180','TAP OK');cmd('TAP 100 180','TAP OK') # Off then pending-on.
  reboot();expect_test_state('1','inverse')
  cmd('BRIGHTNESS 123','DEVICE SAVED')
  reboot();d=expect_test_state('0','inverse','123');assert d['pwm']=='123'
  cmd('LDR -1','DEVICE SAVED');cmd('AUTOBRIGHT ON','DEVICE SAVED')
  reboot();expect_test_state('1','inverse','123')
  # Restore preferences that existed before testing; retain the requested inverse
  # full-range defaults for the still-unassigned sensor input.
  original=json.loads(snapshot.read_text())
  cmd('ROTATE '+original['rotation'],'DEVICE SAVED')
  cmd('INVERT '+('ON' if original['inversion']=='1' else 'OFF'),'DEVICE SAVED')
  cmd('THEME '+original['theme'].upper(),'DEVICE SAVED')
  cmd('CAL '+' '.join(original['cal'].split(','))+' '+original['swap']+' '+original['reference'],'DEVICE SAVED')
  cmd('BRIGHTNESS '+original['duty'],'DEVICE SAVED')
  cmd('LDR -1 4095 0','DEVICE SAVED')
  cmd('AUTOBRIGHT '+('ON' if original['auto']=='1' else 'OFF'),'DEVICE SAVED')
  reboot();restored=state()
  for key in ['rotation','inversion','theme','cal','reference','swap','duty','auto','rgb','active_low']:assert restored[key]==original[key],(key,restored,original)
  assert restored['ldr_mode']=='inverse' and restored['auto_active']=='0' and restored['ldr']=='-1'
  cmd('EDITOR')
  result='PERSISTENCE PASSED: upgrade migration and four real reboots; original display settings restored'
  logs.append(result);print(result,flush=True)
finally:
 b.close()
 name='persistence-prepare.log' if '--prepare' in sys.argv else 'persistence.log'
 (root/'docs/verification'/name).write_text('\n'.join(logs))
