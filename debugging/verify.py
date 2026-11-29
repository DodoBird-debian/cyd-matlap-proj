"""Verify the standalone debugger on the actual ESP32; leave it running all-off."""
from pathlib import Path
import json
import re
import sys
import time
from PIL import Image
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools'))
from board import Board
out = root / 'debugging' / 'verification'
out.mkdir(exist_ok=True)
logs = []
b = Board()
logs.append(b.boot)
assert 'CYD HARDWARE DEBUG READY' in b.boot, b.boot
original = None

def cmd(value, marker=None, timeout=15):
    result = b.command(value, marker, timeout)
    logs.append('> ' + value + '\n' + result)
    assert not any(s in result for s in ['Guru Meditation', 'Stack smashing', 'Brownout', 'abort() was called']), result
    print(value[:70], result[-190:].strip(), flush=True)
    return result

def parse(result):
    fields = dict(re.findall(r'(\w+)=([^\s]+)', result))
    for name in fields:
        if name != 'levels': fields[name] = int(fields[name])
    assert 0 <= fields['min'] <= fields['raw'] <= fields['max'] <= 4095, fields
    assert 0 <= fields['mv'] <= 3500, fields
    assert fields['span'] == fields['max'] - fields['min'], fields
    assert fields['floor'] == int(fields['raw'] == 0), fields
    assert fields['ceiling'] == int(fields['raw'] == 4095), fields
    return fields

def state():
    return parse(cmd('STATUS', 'DEBUG raw='))

def mask(expected):
    fields = state()
    assert fields['mask'] == expected, fields
    assert fields['levels'] == ','.join(str(0 if expected & (1 << i) else 1) for i in range(3)), fields
    return fields

try:
    initial = mask(0)
    assert initial['atten'] == 0 and initial['swap'] == 1, initial
    for attenuation in [2, 6, 11, 0]:
        cmd(f'ATTEN {attenuation}', 'ATTEN OK')
        assert state()['atten'] == attenuation
    cmd('TAP 264 12', 'TAP OK')
    assert state()['atten'] == 2
    cmd('ATTEN 0', 'ATTEN OK')
    original = (initial['saved_low'], initial['saved_high'])
    for pattern in range(8):
        for index, pin in enumerate([17, 4, 16]):
            cmd(f'LED {pin} {1 if pattern & (1 << index) else 0}', 'LED OK')
        mask(pattern)
    cmd('OFF', 'OFF OK')
    for index, x in enumerate([56, 160, 264]):
        cmd(f'TAP {x} 160', 'TAP OK')
        mask((1 << (index + 1)) - 1)
    cmd('TAP 264 211', 'TAP OK')
    mask(0)
    cmd('TAP 104 160', 'TAP OK')  # Gap between buttons must not toggle anything.
    mask(0)
    cmd('TAP 56 211', 'TAP OK')
    prior = state()
    for _ in range(10):
        time.sleep(.08)
        current = state()
        assert current['min'] <= prior['min'] and current['max'] >= prior['max'], current
        assert current['samples'] > prior['samples'], current
        prior = current
    saved = parse(cmd('TAP 160 211', 'TAP OK'))
    if saved['span'] >= 32:
        assert (saved['saved_low'], saved['saved_high']) == (saved['min'], saved['max']), saved
    for invalid in ['LED 12 1', 'LED 17 2', 'LED 17 1 junk', 'LED 99999999999999999999999 1',
                    'LED -1 1', 'CAL -1 2000', 'CAL 0 4096', 'CAL 4095 0', 'CAL 0 31',
                    'CAL 0 2000 junk', 'TAP 320 160', 'TAP 1 -1', 'X' * 110]:
        cmd(invalid, 'ERROR')
        mask(0)
    cmd('CAL 0 32', 'CAL OK')
    edge = state()
    assert (edge['saved_low'], edge['saved_high']) == (0, 32), edge
    cmd('CAL 123 2048', 'CAL OK')
    cmd('LED 17 1', 'LED OK')
    b.close()
    b = Board()  # Actual hardware reset; LEDs must return OFF, range must persist.
    logs.append(b.boot)
    assert 'CYD HARDWARE DEBUG READY' in b.boot
    after = mask(0)
    assert (after['saved_low'], after['saved_high']) == (123, 2048), after
    touch = cmd('TOUCH', 'TOUCH raw_x=')
    pressure = int(re.search(r'pressure=(\d+)', touch)[1])
    assert 0 <= pressure <= 8190, touch
    cmd('STREAM ON', 'STREAM OK')
    streamed = b.until('DEBUG raw=', 3)
    logs.append(streamed)
    cmd('STREAM OFF', 'STREAM OK')
    cmd('OFF', 'OFF OK')
    if original[0] < 0: cmd('CLEAR SAVED', 'CLEAR OK')
    else: cmd(f'CAL {original[0]} {original[1]}', 'CAL OK')
    cmd('RESET', 'RESET OK')
    time.sleep(.25)
    final = mask(0)
    b.drain(.2)
    b.s.timeout = 35
    b.send('SCREEN')
    assert b.s.readline() == b'P6\n'
    assert b.s.readline() == b'320 240\n'
    assert b.s.readline() == b'255\n'
    pixels = b.s.read(230400)
    assert len(pixels) == 230400, len(pixels)
    Image.frombytes('RGB', (320, 240), pixels).save(out / 'calibrator.png')
    b.s.timeout = .05
    final = mask(0)
    (out / 'status.json').write_text(json.dumps(final, indent=2) + '\n')
    logs.append('HARDWARE DEBUG VERIFIED: eight LED latch patterns, three production button toggles, '
                'live ADC tracking, parser recovery, persisted range, all-off reset and LCD readback')
    print(logs[-1], flush=True)
finally:
    try:
        cmd('STREAM OFF', 'STREAM OK')
        cmd('OFF', 'OFF OK')
        if original is not None:
            if original[0] < 0: cmd('CLEAR SAVED', 'CLEAR OK')
            else: cmd(f'CAL {original[0]} {original[1]}', 'CAL OK')
    finally:
        b.close()
        (out / 'hardware.log').write_text('\n'.join(logs))
