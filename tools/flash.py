"""Install a full nationwide set without writing beyond app0 or clearing NVS."""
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
import zipfile
import zlib
import sd_update

ROOT = pathlib.Path(__file__).resolve().parents[1]
START, END = 0x380000, 0x710000
ARCHIVE = ROOT/'downloads/EkiW_031_Cards188_SD.zip'
ARCHIVE_HASH = 'a3f8c7019447bb5bc624bc41020fc3701280f906f7ec08258de713576548ed02'
COUNT, BATCH = 188, 38
PARTS = (COUNT+BATCH-1)//BATCH


def packs(layout):
    """Validate every card before flashing the first part."""
    if layout not in ('station', 'equal') or hashlib.sha256(ARCHIVE.read_bytes()).hexdigest() != ARCHIVE_HASH:
        raise ValueError('Invalid national SD archive. Extract the update ZIP again.')
    prefix = layout + '/ekimemo/'
    with zipfile.ZipFile(ARCHIVE) as z:
        keys = sorted(k[len(prefix):] for k in z.namelist() if k.startswith(prefix))
        if len(keys) != COUNT or len(set(keys)) != COUNT:
            raise ValueError('Expected 188 unique image files')
        result = []
        for part, start in enumerate(range(0, COUNT, BATCH), 1):
            token = (0xec28 << 48) | (part << 40) | (PARTS << 32) | secrets.randbits(32)
            batch = keys[start:start+BATCH]
            data = bytearray(struct.pack('<8sQII', b'EKICARD1', token, len(batch), 0))
            for key in batch:
                raw = z.read(prefix+key)
                if not key.startswith('cards/') or len(key)>31:
                    raise ValueError('Unexpected path: '+key)
                sd_update.check(key, raw)
                data.extend(struct.pack('<32sI', key.encode('ascii'), zlib.crc32(raw)))
                data.extend(raw)
            if len(data)>END-START:
                raise ValueError('Pack exceeds app0 staging area')
            struct.pack_into('<I', data, 20, zlib.crc32(data))
            result.append((token, data))
    return result


def wait_for_pack(port, token=None, timeout=180):
    """Require a fresh response; opening the ESP USB-JTAG port must not reset it."""
    import serial
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        try:
            with serial.Serial(None, 115200, timeout=0.3, write_timeout=1) as s:
                s.dtr = s.rts = False
                s.port = port
                s.open()
                s.reset_input_buffer()
                while time.monotonic() < end:
                    s.write(b'\npack?\n')
                    until = time.monotonic()+1
                    while time.monotonic()<until:
                        line = s.readline(128).strip()
                        if line == b'NO STAGE':
                            raise ValueError('No staging area. Stopped.')
                        fields = line.split(b' ',2)
                        if len(fields)!=3 or fields[0]!=b'EKIPACK2':
                            continue
                        if token is None:
                            return  # v0.2.8 capability probe, including retries after an SD error
                        if fields[1] != ('%016x'%token).encode():
                            continue
                        if fields[2] != b'DONE':
                            raise ValueError('SD error: '+fields[2].decode('ascii','replace'))
                        return
        except OSError:  # COM device is re-enumerating
            time.sleep(0.6)
    if token is None:
        raise ValueError('0.2.8+ not confirmed. Use UPDATE_WINDOWS.cmd. Nothing written.')
    raise ValueError('SD completion not confirmed. Check LCD and COM port. No further writes.')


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
    layout = None
    if a.with_sd or a.sd_only:
        layout = sd_update.choose_layout(firmware=not a.sd_only, nationwide=True)
    if a.sd_only:
        wait_for_pack(port, timeout=12)
    # Firmware-only still disarms a previous staged update.
    packets = packs(layout) if layout else [(None, b'\xff' * 24)]
    with tempfile.TemporaryDirectory() as tmp:
        stage = pathlib.Path(tmp)/'cards.bin'
        for part, (token, packet) in enumerate(packets, 1):
            stage.write_bytes(packet)
            if layout:
                print('SD batch %d/%d. Keep USB connected.' % (part, PARTS), flush=True)
            rc = subprocess.call([sys.executable, '-m', 'esptool', '--chip', 'esp32s3', '--port', port,
                                  '--baud', '460800', '--before', 'default_reset', '--after', 'hard_reset',
                                  'write_flash', *flash, hex(START), str(stage)])
            if rc:
                print('Flash failed. Retry the update after checking USB.')
                return rc
            if layout:
                print('Waiting for SD verification on the device...', flush=True)
                wait_for_pack(port, token)
                print('SD verified %d / %d' % (min(part*BATCH,COUNT), COUNT), flush=True)
                flash.clear()  # only the first write contains the app
    if layout:
        print('SD OK 188 / 188. Update complete.')
    else:
        print('Firmware OK. SD update skipped.')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, RuntimeError, ValueError, EOFError, KeyError, zipfile.BadZipFile) as exc:
        print('Update failed:', exc)
        sys.exit(2)
