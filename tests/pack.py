"""Run from the repository root: python3 tests/pack.py"""
import pathlib, sys, tempfile, subprocess, shutil
from unittest.mock import patch
sys.path.insert(0, 'tools')
import flash, sd_update

with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    exe, packet, sd = root/'receiver', root/'pack.bin', root/'ekimemo'
    subprocess.check_call(['g++','-std=c++14','-Iinclude','-O2','tests/pack.cpp','-o',str(exe)])
    (sd/'cards').mkdir(parents=True)
    (sd/'config.ini').write_bytes(b'volume=75')
    (sd/'audio').mkdir()
    (sd/'audio/123.wav').write_bytes(b'test')
    items = sd_update.plan()
    for name, file, digest in items[:20]:
        shutil.copyfile(file,sd/name)
    for layout, expected in [('station','15 20'),('station','0 35'),('equal','34 1')]:
        items = sd_update.plan(layout)
        packet.write_bytes(flash.make_pack(items))
        result = subprocess.check_output([str(exe),str(packet),str(sd)],text=True).strip()
        print(layout, 'written kept:',result)
        assert result == expected
        for name, file, digest in items:
            assert file.read_bytes()==(sd/name).read_bytes()
        assert (sd/'config.ini').read_bytes()==b'volume=75'
        assert (sd/'audio/123.wav').read_bytes()==b'test'

    def check(args):
        assert args[args.index('--port')+1]=='COM9'
        offsets = args[args.index('write_flash')+1::2]
        assert offsets==(['0x380000'] if mode=='--sd-only' else ['0x10000','0x380000'])
        data=pathlib.Path(args[-1]).read_bytes()
        if choice=='3':
            assert data==b'\xff'*24
        else:
            assert data[:8]==b'EKICARD1' and len(data)==3166824
        return 0

    for mode,choice in [('--update',''),('--update','3'),('--sd-only','2')]:
        with patch.object(sys,'argv',['flash.py',mode,'--with-sd','--port','9']), \
             patch('builtins.input',return_value=choice), patch.object(flash,'check_stage') as probe, \
             patch('subprocess.call',side_effect=check) as run, patch('importlib.util.find_spec',return_value=True):
            assert flash.main()==0 and run.call_count==1
            assert probe.call_count==int(mode=='--sd-only')
