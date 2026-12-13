import os,sys,types,wave,csv,multiprocessing,time
from pathlib import Path
import numpy as np
from scipy.signal import resample_poly
import importlib.util,shutil,zipfile,hashlib
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'dist'/'card'
D=str(Path(importlib.util.find_spec('pyopenjtalk').origin).parent)
from pyopenjtalk.openjtalk import OpenJTalk
from pyopenjtalk.htsengine import HTSEngine
def init():
 global j,h
 j=OpenJTalk((D+'/dictionary').encode());h=HTSEngine((D+'/htsvoice/mei_normal.htsvoice').encode())
def make(g):
 kana,codes=g
 text=kana+'えきのちかくです。'
 labels=j.make_label(j.run_frontend(text))
 x=h.synthesize(labels); y=resample_poly(x,1,3)
 assert h.get_sampling_frequency()==48000 and np.isfinite(y).all() and np.max(abs(y))>100
 b=np.rint(np.clip(y,-30000,30000)).astype('<i2').tobytes()
 for code in codes:
  with wave.open(str(OUT/'ekimemo'/'audio'/(code+'.wav')),'wb') as w:
   w.setparams((1,2,16000,0,'NONE','not compressed'));w.writeframes(b)
if __name__=='__main__':
 shutil.copytree(ROOT/'sdcard'/'ekimemo',OUT/'ekimemo',dirs_exist_ok=True)
 data={}
 for r in csv.DictReader((ROOT/'sdcard/ekimemo/stations.csv').open(encoding='utf-8')):
  data.setdefault(r['kana'] or r['name'],[]).append(r['code'])
 t=time.monotonic()
 with multiprocessing.Pool(min(7,os.cpu_count() or 1),init) as p:
  for i,_ in enumerate(p.imap_unordered(make,data.items(),chunksize=6),1):
   if i%500==0: print(i,len(data),round(time.monotonic()-t,1),flush=True)

 different=0
 target=ROOT/'dist/EkimemoWatchi_SD_AllStations.zip'
 with zipfile.ZipFile(target,'w') as z:
  for row in (ROOT/'reference/sd-entries.tsv').read_text(encoding='utf-8').splitlines():
   digest,date,name=row.split('\t')
   b=(OUT/name).read_bytes()
   if hashlib.sha256(b).hexdigest()!=digest: different+=1
   zi=zipfile.ZipInfo(name,tuple(map(int,date.split(','))));zi.create_system=3
   z.writestr(zi,b,compress_type=zipfile.ZIP_DEFLATED,compresslevel=1)
 print(f'{target}; {different} file(s) differ from the recorded checksums',flush=True)
 sys.exit(1 if different else 0)
