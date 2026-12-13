from pathlib import Path
import hashlib
d=Path(__file__).resolve().parent
b=b''.join(p.read_bytes() for p in sorted(d.glob('part[0-9][0-9]')))
assert hashlib.sha256(b).hexdigest()=='c0a8913bcff858f76a4a7c92597af7804c0555d5bf0b97f5ec74cc0c88283548'
(d.parent/'Waveshare_ESP32-S3-LCD-1.47B_KiCad.zip').write_bytes(b)
