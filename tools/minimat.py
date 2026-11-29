#!/usr/bin/env python3
import argparse
from pathlib import Path
from board import Board
p=argparse.ArgumentParser(description='MiniMat USB script transfer and commands')
p.add_argument('--port',default='/dev/ttyUSB0')
s=p.add_subparsers(dest='action',required=True)
u=s.add_parser('upload');u.add_argument('path',type=Path);u.add_argument('--name');u.add_argument('--run',action='store_true')
c=s.add_parser('command');c.add_argument('text')
args=p.parse_args();b=Board(args.port)
try:
 if args.action=='upload':
  print(b.put(args.name or args.path.name,args.path.read_text()),end='')
  if args.run:
   b.send('RUN')
   while True:
    out=b.drain(.5);print(out,end='',flush=True)
    if '[OK]' in out or '[ERROR]' in out:break
 else:
  b.send(args.text)
  if args.text=='TEST':print(b.until('TEST SUMMARY',60),end='')
  else:print(b.drain(1),end='')
finally:b.close()
