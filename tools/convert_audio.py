#!/usr/bin/env python3
"""Convert user-supplied audio with ffmpeg to the firmware WAV format."""
import argparse,pathlib,re,shutil,subprocess
def main():
    p=argparse.ArgumentParser();p.add_argument('input',type=pathlib.Path);p.add_argument('code');p.add_argument('--output',type=pathlib.Path,default=pathlib.Path(__file__).resolve().parents[1]/'sdcard/ekimemo/audio');a=p.parse_args()
    if not re.fullmatch(r'[1-9][0-9]{0,9}',a.code):p.error('code must be a positive station code')
    if not shutil.which('ffmpeg'):p.error('Install ffmpeg and add it to PATH first')
    a.output.mkdir(parents=True,exist_ok=True)
    subprocess.run(['ffmpeg','-n','-i',str(a.input),'-vn','-ac','1','-ar','22050','-c:a','pcm_s16le',str(a.output/(a.code+'.wav'))],check=True)
if __name__=='__main__':main()
