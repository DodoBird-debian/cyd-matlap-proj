import serial,time,sys
from pathlib import Path
s=serial.Serial('/dev/ttyUSB0',115200,timeout=35);s.dtr=False;s.rts=False
time.sleep(1.5);s.reset_input_buffer()
for command in sys.argv[2:]:
 s.write((command+'\n').encode());s.flush();time.sleep(.5);s.read(s.in_waiting)
s.write(b'SCREEN\n');s.flush()
head=bytearray()
while not head.endswith(b'P6\n320 240\n255\n'):
 b=s.read(1)
 if not b:raise RuntimeError('SCREEN header missing: '+repr(head))
 head.extend(b)
body=s.read(320*240*3)
assert len(body)==320*240*3,len(body)
p=Path(sys.argv[1]);p.write_bytes(b'P6\n320 240\n255\n'+body)
print(p,len(body),len(set(body)))
s.close()
