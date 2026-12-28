"""Linux integration test: pyserial -> PTY -> production SD receiver -> temp directory."""
from pathlib import Path
import os, pty, tty, subprocess, sys, tempfile, contextlib, zlib
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'tools'))
import sd_update as sd


@contextlib.contextmanager
def peer(result=0):
    m,s=pty.openpty()
    tty.setraw(s)
    proc=subprocess.Popen([str(exe),str(m),str(card)],pass_fds=[m])
    try:
        with sd.connect(os.ttyname(s),5) as port:
            yield port
        assert proc.wait(timeout=5)==result
    finally:
        os.close(m)
        os.close(s)
        if proc.poll() is None:
            proc.kill()
            proc.wait()


with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'peer'
    card=Path(tmp)/'ekimemo'
    subprocess.check_call(['g++','-std=c++11','-O2','-fsanitize=undefined','-I'+str(root/'include'),str(root/'tests/usb_sd.cpp'),'-o',str(exe)])
    card.mkdir()
    (card/'config.ini').write_bytes(b'night_start=18\n')
    (card/'audio').mkdir()
    (card/'audio/123.wav').write_bytes(b'preserve')
    for layout in ('station','station','equal'):
        items=sd.plan(layout)
        changed=sum(not (card/n).exists() or (card/n).read_bytes()!=p.read_bytes() for n,p,h in items)
        with peer() as port:
            assert sd.transfer(port,items)==changed
        for n,p,h in items:assert (card/n).read_bytes()==p.read_bytes()
        assert (card/'config.ini').read_bytes()==b'night_start=18\n'
        assert (card/'audio/123.wav').read_bytes()==b'preserve'
    name,path,_=items[0]
    original=path.read_bytes()
    target=card/name
    for payload,crc in [(original,0),(original[:-1]+bytes([original[-1]^1]),None)]:
        if crc is None:crc=zlib.crc32(payload)
        with peer(1) as port:
            sd.send(port,('PUT %s 90444 %08x\n'%(name,crc)).encode())
            for i in range(0,len(payload),2048):
                assert sd.response(port)=='NEXT %d'%i
                sd.send(port,payload[i:i+2048])
            assert port.readline()==b'EKISD1 ERR VERIFY\n'
        assert target.read_bytes()==original
    with peer(1) as port:
        sd.send(port, b'PUT ../test 15 0\n')
        assert port.readline()==b'EKISD1 ERR REQUEST\n'
    with peer(1) as port:
        sd.send(port,('PUT %s 90444 00000000\n'%name).encode())
        assert sd.response(port)=='NEXT 0'
        sd.send(port,b'truncated')
        port.timeout=5
        assert port.readline()==b'EKISD1 ERR TIMEOUT\n'
    assert target.read_bytes()==original
    target.rename(str(target)+'.ewbak')
    (card/'ew26.txn').write_bytes(name.encode()+b'\0')
    (card/'ew26.tmp').write_bytes(b'partial')
    with peer() as port:assert sd.transfer(port,items[:1])==0
    assert target.read_bytes()==original and not list(card.glob('ew26.*'))
    print('USB SD protocol checks passed')
