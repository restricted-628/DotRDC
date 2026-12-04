"""Run the local disc probe once with a private emulator config and serial log."""
import hashlib
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time

image, exe, bios, lease = (Path(x).resolve() for x in sys.argv[1:5])
mode = sys.argv[5]
if mode not in ("dynarec","interpreter") or not image.is_file(): raise SystemExit("invalid probe")
kind=sys.argv[6] if len(sys.argv)>6 else "disc"
marker = {"campaign":"DOTR campaign-ui ","windows":"DOTR duel-windows ","texanim":"DOTR model-texanim ", "battle":"DOTR battle-stage ", "sfx":"DOTR sfx-banks ", "disc":"DOTR real-disc ", "screen":"DOTR screen ", "present":"DOTR present ", "sound":"DOTR sound-disc ", "bgm":"DOTR sound-disc ", "profiles":"DOTR profiles ", "numbers":"DOTR projection-numbers ", "startup":"DOTR message-startup ", "model":"DOTR model-startup ", "duel":"DOTR duel-startup ", "camera":"DOTR camera-startup "}[kind]
out = Path(tempfile.mkdtemp(prefix=mode+"-",dir=image.parent))
lease.mkdir()
token = str(os.getpid())
owner = lease/"owner.txt"
try:
    owner.write_text(token)
    if subprocess.run(["pgrep","-f",str(exe)],stdout=subprocess.DEVNULL).returncode == 0:
        raise SystemExit("existing emulator left alone")
    for name in ("dc_boot.bin","dc_flash.bin"):
        shutil.copyfile(bios/name,out/name)
    framebuffer = marker == "DOTR present "
    enabled = "yes" if mode=="dynarec" else "no"
    (out/"emu.cfg").write_text("[config]\nDebug.SerialConsoleEnabled=yes\nUseReios=no\nbios.UseReios=no\n"
        f"Dreamcast.BiosPath={out}\nDynarec.Enabled={enabled}\nDreamcast.RamMod32MB=no\n"
        + ("rend.EmulateFramebuffer=yes\n" if framebuffer else "") +
        "Dreamcast.AutoLoadState=no\nDreamcast.AutoSaveState=no\nFetchBoxart=no\n[audio]\nbackend=sdl2\n")
    env = dict(os.environ, SDL_AUDIODRIVER="dummy"); env.pop("HOME",None)
    if kind=="bgm":
        env.update(SDL_AUDIODRIVER="disk",SDL_DISKAUDIOFILE=str(out/"audio.raw"))
    log = out/"console.log"
    with log.open("wb") as stream:
        proc = subprocess.Popen([exe,"-config","config:Dynarec.Enabled="+enabled,
            "-config","config:UseReios=no",*(["-config","config:rend.EmulateFramebuffer=yes"] if framebuffer else []),image],cwd=out,env=env,stdout=stream,stderr=subprocess.STDOUT,
            start_new_session=True)
        try:
            # Host wall clock includes BIOS boot in the SH-4 interpreter;
            # this does not change any timeout or check inside the guest.
            until = time.monotonic()+int(os.environ.get("DOTR_PROBE_BOOT_SECONDS",
                240 if mode=="interpreter" else 75))
            while proc.poll() is None and time.monotonic() < until:
                if marker.encode() in log.read_bytes(): break
                time.sleep(.2)
        finally:
            if proc.poll() is None:
                os.killpg(proc.pid,signal.SIGTERM)
                try: proc.wait(4)
                except subprocess.TimeoutExpired:
                    os.killpg(proc.pid,signal.SIGKILL); proc.wait()
    rows = [x for x in log.read_text(errors="replace").splitlines() if "DOTR " in x]
    print(out, hashlib.sha256(image.read_bytes()).hexdigest(), *rows, sep="\n")
    if not any(marker+"PASS " in x and "failures=0" in x for x in rows):
        raise SystemExit("no passing guest result; retained log and disc")
finally:
    if owner.is_file() and owner.read_text()==token:
        owner.unlink(); lease.rmdir()
