"""Compile one DotRDC resident from local, user-owned inputs."""
import os, sys, json, subprocess
from pathlib import Path
root=Path.cwd()
a={k:Path(v) for k,v in json.loads(Path("xcast/local.json").read_text()).items()}
sdk=Path(os.environ["KOS_BASE"])
q=root/"build/media"
lib=q/"stage/lib/dreamcast"
f,p,r=a["assets"],a["title"],a["scene"]
cmd=[sys.executable,"-Bu","dreamcast/compile_c.py","--cc",os.environ["KOS_CC"],"--jobs","3","--sections",
     "--narration-bank","--shared-overlay-window","--sectl-afs",r/"files/SOUND/CARD/SECTL.AFS",
     "--original-disc",a["disc"],"--effect-elf",a["retail"]/"SLUS_205.15","--effect-modules",a["retail"]/"modules",
     "--kos-base",sdk,"--sfd-port",q,"--movie-assets",a["movies"],"--shared-monster-sfx",
     "--adx-bgm",sdk/"addons/libKOSdec/libACX",lib/"libADX.a",lib/"libACX.a",
     "--checked-bgm-restart","--shared-media-executor","--flycast-bank-reuse","--flycast-monster-pool","--flycast-cloud-sfx",
     "--bgm-volumes",a["audio"]/"BGM","--native-assets",f/"UI",f/"UI/CARDFRME.PVR",p/"title_chunks.h",
     "--rose-assets",p/"title_roses.generated.h",f/"MODEL/TROSES.BIN",
     "--title-scene",f/"UI/TITLE.PVR",p/"title_rose_ranges.generated.h",p/"loading.generated.h",f/"UI/LOADING.PVR",
     "--scene-banks","--campaign-opening-assets",r/"campaign_opening","--first-practice-assets",r/"first_practice",
     "--campaign-map-models","--compact-monsters","--practice-effect-assets",a["effects"]]
if sys.argv[1]=="Debug":
    cmd+=["--boot-lesson","1"]
os.environ["DOTR_MESHOPTIMIZER"]=str(a["mesh"])
with subprocess.Popen(cmd,stdout=subprocess.PIPE,text=True) as proc:
    out=Path(proc.stdout.readline().strip())
    print(out,flush=True)
    for line in proc.stdout:print(line,end="",flush=True)
    if proc.wait():sys.exit(1)
report=json.loads((out/"report.json").read_bytes())
if report["totals"]!={"object":108}:sys.exit(f"Unexpected compile results: {report['totals']}")
Path(sys.argv[2]).write_text(str(out)+"\n")
