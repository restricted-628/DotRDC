#!/usr/bin/env python3
"""Check AICA one-shot limits, duration, and offline anti-alias filtering."""
import json
import math
import sys
import wave
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from pcm_resample import resample
out=Path(sys.argv[1])
report=json.loads((out/'audio-assets.json').read_text())
for effect in report['effects']:
    with wave.open(str(out/'disc'/effect['path'][4:])) as source:
        assert source.getnframes()==effect['frames']<=65534
        assert source.getframerate()==effect['rate']
        assert source.getsampwidth()==2 and source.getnchannels()==1
    assert abs(effect['frames']/effect['rate']-effect['source_frames']/effect['source_rate'])<1/effect['rate']
assert resample([1234]*1024,11016,8000)==[1234]*round(1024*8000/11016)
def rms(frequency):
    source=[round(10000*math.sin(2*math.pi*frequency*i/11016)) for i in range(4096)]
    output=resample(source,11016,8000)[100:-100]
    return math.sqrt(sum(v*v for v in output)/len(output))
ratio=rms(5000)/rms(1000)
assert ratio<.02,ratio
print('DOTR RESIDENT PCM PASS effects=',len(report['effects']),
      'duration_preserved=1 sample_limit=65534 constant_gain=1 stopband_ratio=',ratio)
