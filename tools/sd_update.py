"""EKISD1: one verified file at a time over the ESP32-S3 USB serial port."""
import argparse
import hashlib
import json
import pathlib
import re
import struct
import sys
import time
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]

# Firmware 0.2.6 acknowledges exactly 2048 bytes at a time. Split only
# the host writes, ending each burst with a short USB packet.
BURSTS = (255, 127, 63)


class RetryTransfer(RuntimeError):
    """The session must end before the file can be retried."""


def choose_port(port):
    if not port:
        from serial.tools import list_ports
        for item in list_ports.comports():
            print(item.device, item.description)
        port = input('ESP32 COM port (example COM9 or 9): ').strip()
    if not port:
        raise ValueError('No port selected.')
    return 'COM' + port if port.isdecimal() else port


def check(name, data):
    if not 0 < len(data) <= 4000000:
        raise ValueError('Invalid size: ' + name)
    card = re.fullmatch(r'cards/([1-9][0-9]{0,9})(?:_2)?\.ekc', name)
    if card:
        if len(data) != 90444 or struct.unpack_from('<4sI', data) != (b'EKC1', int(card[1])):
            raise ValueError('Invalid card: ' + name)
        h = 2166136261
        for b in data[12:]:
            h = (h ^ b) * 16777619 & 0xffffffff
        if h != struct.unpack_from('<I', data, 8)[0]:
            raise ValueError('Corrupt card: ' + name)
    elif name == 'stations.csv':
        if not data.startswith(b'code,name,kana,lat,lon') or len(data.splitlines()) < 2:
            raise ValueError('Invalid station CSV')
        data.decode('utf-8')
    elif name == 'config.ini':
        if len(data) > 65536 or b'=' not in data:
            raise ValueError('Invalid config.ini')
        data.decode('utf-8')
    elif re.fullmatch(r'audio/[1-9][0-9]{0,9}\.wav', name):
        if data[:4] != b'RIFF' or data[8:12] != b'WAVE':
            raise ValueError('Invalid WAV: ' + name)
    else:
        raise ValueError('Unsupported file: ' + name)


def plan(layout='station', folder=None):
    base = pathlib.Path(folder) if folder else ROOT / 'sd-update' / layout / 'ekimemo'
    if not base.is_dir():
        raise ValueError('Missing SD update folder: ' + str(base))
    if folder:
        names = sorted(f.relative_to(base).as_posix() for f in base.rglob('*') if f.is_file())
        hashes = {}
    else:
        hashes = json.loads((ROOT / 'sd-update' / 'cards.json').read_text('utf-8'))[layout]
        names = sorted(hashes)
    if not names:
        raise ValueError('Empty SD package')
    items = []
    for name in names:
        path = (base / name).resolve()
        if base.resolve() not in path.parents or path.stat().st_size > 4000000:
            raise ValueError('Unexpected path or size: ' + name)
        data = path.read_bytes()
        check(name, data)
        digest = hashlib.sha256(data).hexdigest()
        if hashes and hashes[name] != digest:
            raise ValueError('Package checksum mismatch: ' + name)
        items.append((name, path, digest))
    return items


def response(port, seconds=18, hello=False):
    end = time.monotonic() + seconds
    buf = bytearray()
    while time.monotonic() < end:
        c = port.read(1)
        if c != b'\n':
            buf.extend(c)
            if len(buf) > 512:
                del buf[:256]
            continue
        line = bytes(buf).strip()
        buf.clear()
        if not line.startswith(b'EKISD1 '):
            continue  # unrelated boot and GNSS diagnostics
        msg = line[7:].decode('ascii')
        if msg == 'ERR TIMEOUT':
            raise RetryTransfer('Device: ERR TIMEOUT')
        if msg.startswith('ERR '):
            raise RuntimeError('Device: ' + msg)
        if not hello and msg.startswith('READY '):
            continue
        return msg
    raise TimeoutError('No reply from EkimemoWatchi')


def send(port, data):
    if port.write(data) != len(data):
        raise RetryTransfer('Short USB write')


def send_block(port, data, burst):
    for start in range(0, len(data), burst):
        if start:
            time.sleep(0.002 if burst == 63 else 0.0015)
        send(port, data[start:start+burst])


def connect(name, wait=40):
    import serial
    end = time.monotonic() + wait
    # The native USB port can disappear and return during reset. Never choose
    # a different device just because its COM number appeared more recently.
    while time.monotonic() < end:
        port = serial.Serial(port=None, baudrate=115200, timeout=0.2, write_timeout=6)
        port.dtr = port.rts = False
        port.port = name
        try:
            port.open()
            while time.monotonic() < end:
                send(port, b'\nEKISD1\n')
                try:
                    if response(port, 2, hello=True) == 'READY 2048':
                        return port
                except TimeoutError:
                    pass
        except serial.SerialException:
            pass
        except BaseException:
            port.close()
            raise
        port.close()
        time.sleep(.4)
    raise TimeoutError('Check COM port, firmware 0.2.6+, and close serial monitors.')


def transfer(port, items, burst=BURSTS[0]):
    changed = 0
    for idx, (name, path, digest) in enumerate(items, 1):
        data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError('File changed since validation: ' + name)
        print('[%d/%d] %s' % (idx, len(items), name), end=' ', flush=True)
        stage = 'waiting for PUT reply'
        try:
            send(port, ('PUT %s %d %08x\n' % (name, len(data), zlib.crc32(data))).encode('ascii'))
            msg = response(port)
            if msg == 'SAME':
                print('unchanged')
                continue
            for pos in range(0, len(data), 2048):
                if msg != 'NEXT %d' % pos:
                    raise RuntimeError('Unexpected offset: ' + msg)
                stage = 'block %d/%d, offset %d' % (pos//2048+1, (len(data)+2047)//2048, pos)
                send_block(port, data[pos:pos+2048], burst)
                msg = response(port)
        except (OSError, RetryTransfer) as exc:
            raise RetryTransfer('%s (%s): %s' % (name, stage, exc)) from exc
        if msg != 'DONE':
            raise RuntimeError('Missing SD verification: ' + msg)
        changed += 1
        print('verified')
    send(port, b'END\n')
    if response(port) != 'BYE':
        raise RuntimeError('Missing final acknowledgement')
    print('SD OK: %d verified, %d written, %d unchanged. Device restarting.' %
          (len(items), changed, len(items) - changed))
    return changed


def run(name, items):
    print('SD updater 0.2.6-r2 on %s. Keep USB connected.' % name)
    for attempt in range(6):
        burst = BURSTS[min(attempt, len(BURSTS)-1)]
        print('Connecting to %s (burst %d bytes)...' % (name, burst), flush=True)
        port = connect(name)
        try:
            with port:
                return transfer(port, items, burst)
        except (OSError, RetryTransfer) as exc:
            if attempt == 5:
                raise
            # Do not inject commands into a receiver that may still be in
            # binary mode. It aborts after 12 s and restarts 1 s later.
            pause = 4 if 'Device: ERR TIMEOUT' in str(exc) else 16
            print('\n%s\nAuto retry %d/5 in %ds. Rechecking SD; verified files will be skipped.'
                  % (exc, attempt+1, pause), flush=True)
            time.sleep(pause)


def choose_layout(firmware=False, nationwide=False):
    label = 'Japan 176' if nationwide else 'Kanto 35'
    print(f'1: {label} (large station name, default)   2: {label} (equal text size)')
    if firmware:
        print('3: Firmware only, skip SD')
    answer = input('Select [1]: ').strip() or '1'
    if answer == '3' and firmware:
        return None
    if answer not in ('1','2'):
        raise ValueError('Unknown selection')
    return 'station' if answer == '1' else 'equal'


def failed(exc):
    print('\nSD UPDATE FAILED:', exc)
    print('Check FAT32 card, free space and COM port. Wait for restart, then retry UPDATE_SD_WINDOWS.cmd.')
    return 1


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--port')
    group = p.add_mutually_exclusive_group()
    group.add_argument('--layout', choices=['station', 'equal'])
    group.add_argument('--folder', help='Custom ekimemo directory; only listed files are replaced')
    args = p.parse_args()
    try:
        name = choose_port(args.port)
        items = plan(args.layout or ('station' if args.folder else choose_layout()), args.folder)
        run(name, items)
    except (OSError, RuntimeError, ValueError, KeyboardInterrupt, EOFError, KeyError) as exc:
        return failed(exc)
    return 0


if __name__ == '__main__':
    sys.exit(main())
