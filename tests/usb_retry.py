"""Exercise actual 0.2.6 receiver timeouts, reconnection and SD readback over a PTY."""
from pathlib import Path
from unittest.mock import patch
import os, pty, tty, subprocess, sys, tempfile
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'tools'))
import sd_update as sd

connect = sd.connect
peers = []
masters = []
attempts = []
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/'peer'
    card = Path(tmp)/'ekimemo'
    subprocess.check_call(['g++','-std=c++11','-O2','-I'+str(root/'include'),str(root/'tests/usb_sd.cpp'),'-o',str(exe)])
    items = sd.plan()[:3]

    def reconnect(port_name):
        assert port_name == 'COM9'
        if peers:
            assert peers[-1].wait(timeout=5) == 1
            assert (card/items[0][0]).read_bytes() == items[0][1].read_bytes()
            assert not (card/items[1][0]).exists()
        m, s = pty.openpty()
        tty.setraw(s)
        peers.append(subprocess.Popen([str(exe),str(m),str(card)], pass_fds=[m]))
        port = connect(os.ttyname(s),5)
        # Keep the endpoint alive until the host has read the final status,
        # as in the device's 1 s delay before ESP.restart().
        masters.append(m)
        os.close(s)
        write = port.write
        stats = {'max':0, 'file':0, 'dropped':False}
        attempts.append(stats)

        def faulty_write(data):
            if data.startswith(b'PUT '):
                stats['file'] += 1
            elif len(data) > 16:
                stats['max'] = max(stats['max'],len(data))
                if stats['file'] == 2 and len(attempts) < 3 and not stats['dropped']:
                    stats['dropped'] = True
                    return write(data[:-1])+1
            return write(data)
        port.write = faulty_write
        return port

    with patch.object(sd,'connect',reconnect):
        assert sd.run('COM9',items) == 2
    assert peers[-1].wait(timeout=5) == 0
    for fd in masters:
        os.close(fd)
    assert [a['max'] for a in attempts] == [255,127,63]
    for name,path,_ in items:
        assert (card/name).read_bytes()==path.read_bytes()
    print('PASS dropped bytes twice, fresh sessions, exact SD contents')
