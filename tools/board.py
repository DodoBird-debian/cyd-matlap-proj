"""USB helper for the MiniMat line protocol; no port is held between commands."""
from pathlib import Path
import time
import serial

class Board:
 def __init__(self, port='/dev/ttyUSB0'):
  self.s=serial.Serial(port,115200,timeout=.05)
  self.s.dtr=False; self.s.rts=False
  self.boot=self.until('HELP for commands.',timeout=12)
 def drain(self, seconds=.3):
  end=time.monotonic()+seconds; result=bytearray()
  while time.monotonic()<end:
   b=self.s.read(4096)
   if b: result.extend(b)
  return result.decode(errors='replace')
 def until(self, marker, timeout=10):
  end=time.monotonic()+timeout; result=bytearray()
  while time.monotonic()<end:
   b=self.s.read(4096)
   if b:
    result.extend(b)
    if marker.encode() in result: return result.decode(errors='replace')+self.drain(.1)
  raise TimeoutError(f'{marker!r} missing:\n{result.decode(errors="replace")}')
 def send(self, command):
  self.s.write((command+'\n').encode());self.s.flush()
 def command(self, command, marker=None, timeout=10):
  self.send(command)
  return self.until(marker,timeout) if marker else self.drain(.35)
 def put(self,name,source):
  self.command('PUT '+name,'READY send script')
  # Keep the RX buffer comfortably below capacity while the firmware scans lines.
  for line in source.splitlines():
   payload=(line+'\n').encode()
   for offset in range(0,len(payload),96):
    self.s.write(payload[offset:offset+96]);self.s.flush();time.sleep(.002)
  return self.command('.END','UPLOAD OK')
 def close(self):self.s.close()
