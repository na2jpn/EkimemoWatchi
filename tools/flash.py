"""Install app and Kanto cards in one esptool session on EkimemoWatchi."""
import argparse
import hashlib
import importlib.util
import json
import pathlib
import secrets
import struct
import subprocess
import sys
import tempfile
import time
import zlib
import sd_update

ROOT = pathlib.Path(__file__).resolve().parents[1]
START, END = 0x380000, 0x710000


def make_pack(items):
    if len(items) != 35 or len({i[0] for i in items}) != len(items):
        raise ValueError('Expected 35 distinct Kanto cards')
    data = bytearray(struct.pack('<8sQII', b'EKICARD1', secrets.randbits(64) or 1, len(items), 0))
    for name, path, digest in items:
        raw = path.read_bytes()
        key = name.encode('ascii')
        if (not name.startswith('cards/') or len(key) > 31 or len(raw) != 90444
                or hashlib.sha256(raw).hexdigest() != digest):
            raise ValueError('Unexpected card: ' + name)
        data.extend(struct.pack('<32sI', key, zlib.crc32(raw)))
        data.extend(raw)
    if len(data) > END - START:
        raise ValueError('Pack exceeds app0 staging area')
    struct.pack_into('<I', data, 20, zlib.crc32(data))
    return data


def check_stage(port):
    # Only SD-only updates need to identify the existing firmware.
    import serial
    with serial.Serial(None, 115200, timeout=0.25, write_timeout=2) as s:
        s.dtr = s.rts = False
        s.port = port
        s.open()
        s.reset_input_buffer()
        for _ in range(6):
            s.write(b'\nstage?\n')
            until = time.monotonic() + 1
            while time.monotonic() < until:
                if s.readline(128).strip() == b'EKISTAGE1 380000 710000':
                    return
    raise ValueError('Card staging not confirmed. Run UPDATE_WINDOWS.cmd instead.')


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--port')
    mode = p.add_mutually_exclusive_group()
    mode.add_argument('--update', action='store_true')
    mode.add_argument('--sd-only', action='store_true')
    p.add_argument('--with-sd', action='store_true')
    p.add_argument('--list', action='store_true')
    a = p.parse_args()
    if importlib.util.find_spec('esptool') is None:
        print('Install once: py -3 -m pip install esptool==4.9.0')
        return 2
    if a.list:
        from serial.tools import list_ports
        for item in list_ports.comports():
            print(item.device, item.description)
        return 0
    print('Disconnect external J1/J2 power. Connect the ESP32 USB cable only.')
    port = sd_update.choose_port(a.port)
    flash = []
    if not a.sd_only:
        manifest = json.loads((ROOT/'firmware/manifest.json').read_text('utf-8'))
        filename = 'EkimemoWatchi_v' + manifest['version'] + ('_app.bin' if a.update else '_full.bin')
        image = ROOT/'firmware'/filename
        offset = 0x10000 if a.update else 0
        if (not image.stat().st_size or image.stat().st_size + offset > START
                or hashlib.sha256(image.read_bytes()).hexdigest() != manifest['sha256'][filename]):
            raise ValueError('Firmware size or checksum mismatch')
        print('Updating app: ' + manifest['version'] if a.update else 'Full install: settings may reset.')
        flash.extend([hex(offset), str(image)])
    layout = sd_update.choose_layout(firmware=not a.sd_only) if a.with_sd or a.sd_only else None
    # Disarm a previously interrupted pack even for firmware-only installs.
    packet = make_pack(sd_update.plan(layout)) if layout else b'\xff' * 24
    with tempfile.TemporaryDirectory() as tmp:
        stage = pathlib.Path(tmp)/'cards.bin'
        stage.write_bytes(packet)
        if a.sd_only:
            check_stage(port)
        flash.extend([hex(START), str(stage)])
        rc = subprocess.call([sys.executable, '-m', 'esptool', '--chip', 'esp32s3', '--port', port,
                              '--baud', '460800', '--before', 'default_reset', '--after', 'hard_reset',
                              'write_flash', *flash])
    if rc:
        print('Flash failed. Retry UPDATE_WINDOWS.cmd.')
        return rc
    if layout:
        print('Flash OK. Keep USB connected! The device now checks and installs 35 cards.')
        print('Wait for SD OK 35 / 35 on the LCD and the title screen before unplugging.')
        print('If SD ERROR appears, check the card with power off, then restart.')
    else:
        print('Firmware OK. SD update skipped.')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, RuntimeError, ValueError, EOFError, KeyError) as exc:
        print('Update failed:', exc)
        sys.exit(2)
