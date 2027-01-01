"""Run from the repository root with pyserial, g++ and Python 3."""
import io, pathlib, sys, subprocess, tempfile, zipfile
from unittest.mock import patch
sys.path.insert(0,'tools')
import flash, serial

with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    exe, packet, sd = root/'receiver', root/'pack.bin', root/'ekimemo'
    subprocess.check_call(['g++','-std=c++14','-Iinclude','-O2','tests/pack.cpp','-o',str(exe)])
    (sd/'cards').mkdir(parents=True)
    (sd/'config.ini').write_bytes(b'volume=75')
    (sd/'audio').mkdir()
    (sd/'audio/123.wav').write_bytes(b'test')
    for layout in ['station','station','equal','equal']:
        with zipfile.ZipFile(flash.ARCHIVE) as z:
            prefix = layout+'/ekimemo/'
            expected = {k[len(prefix):]:z.read(k) for k in z.namelist() if k.startswith(prefix)}
        writes = sum(not (sd/k).exists() or (sd/k).read_bytes()!=v for k,v in expected.items())
        result = [0,0]
        for i,(token,data) in enumerate(flash.packs(layout),1):
            assert token>>32 == 0xec280005 + (i<<8)
            packet.write_bytes(data)
            pair = subprocess.check_output([str(exe),str(packet),str(sd)],text=True)
            result = [a+int(b) for a,b in zip(result,pair.split())]
        assert len(expected)==187 and result==[writes,187-writes]
        assert all((sd/k).read_bytes()==v for k,v in expected.items())
        assert (sd/'config.ini').read_bytes()==b'volume=75'
        assert (sd/'audio/123.wav').read_bytes()==b'test'
        print(layout,'written/kept',result)

    class Port:
        def __init__(self,*args,**kw): pass
        def __enter__(self): return self
        def __exit__(self,*args): pass
        def open(self): pass
        def reset_input_buffer(self): pass
        def write(self,b):
            assert b==b'\npack?\n'
            self.buf=io.BytesIO(b'noise\nEKIPACK2 0000000000000000 READY\n'+reply)
        def readline(self,n): return self.buf.readline(n)

    def check(args):
        global reply
        assert args[args.index('--port')+1]=='COM9'
        offsets=args[args.index('write_flash')+1::2]
        assert offsets==(['0x10000','0x380000'] if mode=='--update' and run.call_count==1 else ['0x380000'])
        raw=pathlib.Path(args[-1]).read_bytes()
        if choice=='3':
            assert raw==b'\xff'*24
        else:
            assert raw[:8]==b'EKICARD1'
            token=int.from_bytes(raw[8:16],'little')
            assert (token>>40)&255==run.call_count
            reply=('EKIPACK2 %016x '%token).encode()+(b'WRITE\n' if run.call_count==fail else b'DONE\n')
        return 0

    for mode,choice,fail in [('--update','',0),('--sd-only','2',0),('--update','3',0),('--update','1',2)]:
        reply=b''
        with patch.object(sys,'argv',['flash.py',mode,'--with-sd','--port','9']), \
             patch('builtins.input',return_value=choice), patch.object(serial,'Serial',Port), \
             patch('subprocess.call',side_effect=check) as run, patch('importlib.util.find_spec',return_value=True):
            try:
                assert flash.main()==0 and not fail
            except ValueError as exc:
                assert fail and str(exc)=='SD error: WRITE'
            assert run.call_count==(fail or (1 if choice=='3' else 5))
    print('PASS all modes, stale reply, matching token, SD error stops at part 2')
