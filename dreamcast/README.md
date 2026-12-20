# Dreamcast title milestone

This directory is the native SH-4/KallistiOS application for the first playable
milestone:

1. Receive control from the opening-movie player.
2. Start the original title BGM.
3. Display the title screen and blinking `PRESS START` prompt.
4. Open the four-item menu: New Game, Continue, Custom Duel, and Trade.
5. Route each choice into an explicit next-state placeholder.

The opening player is intentionally isolated behind `opening_player.h`. Its
current implementation immediately hands off to the title while the PSS/video
path is being developed.

The visual reference establishes the original on-screen menu order and labels
as New Game, Continue, Custom Duel, and Trade. The four plaques are vertically
distributed over the title logo rather than presented as a compact list. The
native state order and fallback layout follow that reference; recovered source
textures from `TEXETC.MRG` now supply the title composition, original type, and
colored brick plaques. The selected-item ornament placement remains an interim
reconstruction pending recovery of the original draw coordinates.

## Hardware path

- CPU/runtime: native SH-4 C built with KallistiOS
- Video: 640x480 RGB565 through KOS multibuffered framebuffers
- Input: Maple controller on the first available port
- Music: KOS `snd_stream` feeding stereo PCM16 to the AICA
- Storage: ISO9660 files read through `/cd`

The title BGM is the game's original `SOUND/BGM/00/0002.PCM`. Its 16-byte
header stores the byte count, stereo-frame count, loop start, and loop end; it
does not store a sample rate. The original `KCEJEAST.IRX` driver routes this
PCM through the PS2 stereo AutoDMA input, establishing a 48 kHz rate. The file
contains 1,085,088 stereo frames (22.61 seconds), looping from frame 221,088
(4.61 seconds) to the end. The payload can be streamed directly on Dreamcast
without a lossy conversion.

Initial title-state memory budget:

| Resource | Main/AICA/VRAM cost |
|---|---:|
| RGB565 background copy in main RAM | 600 KiB |
| RGB565 menu atlas | 128 KiB main RAM |
| Menu alpha mask | 64 KiB main RAM |
| 640x480 RGB565 framebuffers | KOS-managed multibuffered VRAM |
| Interleaved stream refill buffer | 128 KiB main RAM |
| Per-channel KOS stream buffers | 128 KiB AICA RAM |
| Entire music track | 0 bytes resident; streamed from disc |

This leaves most of the Dreamcast's 16 MiB main RAM and 8 MiB VRAM available
for the opening decoder and later menu/game assets.

## Disc layout

The program currently expects:

```text
/cd/MOVIE/OPMV_US.PSS
/cd/SOUND/BGM/00/0002.PCM
/cd/ASSETS/TITLE.RGB
/cd/ASSETS/MENU.RGB
/cd/ASSETS/MENU.A8
/cd/SOUND/SYSTEM/START.WAV
/cd/SOUND/SYSTEM/MOVE.WAV
/cd/SOUND/SYSTEM/CONFIRM.WAV
```

`TITLE.RGB` is a headerless 640x480 RGB565 image, exactly 614,400 bytes.
`MENU.RGB` and `MENU.A8` are a 256x256 RGB565 atlas and its alpha plane. They
are generated from records 0 and 1 of the user's `DATA/TEXETC.MRG`:

```sh
python3 ../tools/build_title_assets.py \
  "/path/to/DATA/TEXETC.MRG" \
  "/disc/root/ASSETS"
```

The program retains a built-in fallback when these files are absent.
Proprietary game assets remain outside this repository and are staged only
from the user's own disc.

`tools/dotr_system_sfx.py` decodes the PS2 ADPCM entries in
`SOUND/SYSTEM/SYSTEM0.GRP` to mono PCM16 WAV files. The retail title/menu
routine at `SLUS_205.15` addresses `0x1AC700-0x1ACC40` establishes the mapping:
entry 4 for Press Start, entry 3 for cursor movement, and entry 4 again for
menu confirmation.

## Build and verification

The installed Dreamcast toolchain lives at `/opt/toolchains/dc`. From this
directory, load its KallistiOS environment and build the native SH-4 ELF:

```sh
source /opt/toolchains/dc/kos/environ.sh
make
```

The resulting executable is `dotr_title.elf`. This is the Dreamcast program
ELF; producing a self-booting CDI and testing it in Flycast or on hardware are
separate packaging and verification steps.

The platform-independent menu state can be tested without KOS:

```sh
make -f Makefile.host test
```

Validate the original title music before staging it:

```sh
python3 tools/validate_assets.py \
  "/path/to/SOUND/BGM/00/0002.PCM"
```

## Completion gate

This milestone is complete only when it boots on Flycast and real Dreamcast
hardware, survives repeated opening-to-title transitions, loops the title BGM
without an audible seam, responds to controller hot-plugging, and renders the
recovered title artwork rather than the fallback.
