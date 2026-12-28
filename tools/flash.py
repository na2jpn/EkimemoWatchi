#!/usr/bin/env python3
"""Flash a verified local image. No erase_flash or automatic COM guessing."""
import argparse, hashlib, importlib.util, json, pathlib, subprocess, sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser();p.add_argument('--port');p.add_argument('--update',action='store_true');p.add_argument('--list',action='store_true')
    p.add_argument('--with-sd',action='store_true')
    a=p.parse_args()
    if importlib.util.find_spec('esptool') is None:
        print('Install once: py -m pip install esptool==4.9.0');return 2
    if a.list or not a.port:
        from serial.tools import list_ports
        for item in list_ports.comports():print(item.device,item.description)
        if a.list:return 0
        a.port=input('ESP32 COM port (example COM7): ').strip()
    if not a.port: print('No port selected.');return 2
    if a.port.isdecimal(): a.port='COM'+a.port
    manifest=json.loads((ROOT/'firmware/manifest.json').read_text())
    filename='EkimemoWatchi_v'+manifest['version']+('_app.bin' if a.update else '_full.bin')
    image=ROOT/'firmware'/filename
    if hashlib.sha256(image.read_bytes()).hexdigest()!=manifest['sha256'][filename]:
        print('Image checksum mismatch. Stopped.');return 2
    print('Disconnect external power from J1/J2. Connect only the ESP32 USB cable.')
    print('Updating app only; settings retained.' if a.update else 'Initial install: partition table and application are written; old NVS settings may reset.')
    items = None
    if a.with_sd:
        import sd_update
        try:
            layout = sd_update.choose_layout(firmware=True)
            if layout:
                items = sd_update.plan(layout)
        except (OSError, ValueError, EOFError, KeyError) as exc:
            print('Preflight failed. Nothing flashed:', exc)
            return 2
    rc = subprocess.call([sys.executable,'-m','esptool','--chip','esp32s3','--port',a.port,'--baud','460800',
        '--before','default_reset','--after','hard_reset','write_flash','0x10000' if a.update else '0x0',str(image)])
    if rc:
        print('Firmware update failed. SD not touched.')
        return rc
    print('Firmware OK:', manifest['version'], flush=True)
    if items:
        try:
            sd_update.run(a.port, items)
        except (OSError, RuntimeError, ValueError, KeyboardInterrupt, EOFError) as exc:
            print('Firmware succeeded. Only SD needs a retry.')
            return sd_update.failed(exc)
    return 0

if __name__=='__main__':sys.exit(main())
