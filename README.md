# DotRDC

A Dreamcast port of the PS2 game Yu-Gi-Oh! The Duelists of the Roses.

Based on [dotr-decomp](https://github.com/kira-502/dotr-decomp/tree/03cd12eb3a78228b10277a1fdb161998e1c37778).
See [LICENSE.decomp](LICENSE.decomp) and [third-party notices](THIRD_PARTY_NOTICES.md).

## Open in Xcast

Open this folder as a KOS-Experimental project. Select SDK-57bf4067273f.
**Release** starts with the memory card check, opening and
title. **Debug** starts Practice Lesson 1 with resident debug information.
Run the CDI so the game has its data and the matching overlay archives.

The game uses the AICA stream provider and KOSdec ADX restart support
from this SDK revision. Both schemes build the same sound configuration.
The stream session keeps a 512-byte silent PCM loop in sound RAM. Before
a stopped voice's bank or ring can be rewritten, the playback owner checks
the channel identity and sees its cursor move on that independent loop.
An uncertain handoff keeps the original storage reserved.

The same Xcast actions are available from the project directory.

```sh
workspace="$HOME/Developer/KOS-Workspace-Dev"
"$workspace/driver" image Release
"$workspace/driver" image Debug
```

Each image gets a new name under its scheme in `build/`. To verify the
latest build for one scheme, use the path printed by that image action.

```sh
source "$workspace/SDK-57bf4067273f/env.sh"
python3 -B xcast/disc.py build/Release/Game-YYYYMMDD-HHMMSS-PID.cdi
```

The verifier checks the scrambled boot file, all staged files, and the
762 fixed members inside the three module archives. Keep the corresponding
`dotrdc.json` with an archived image. Rebuilding can move resident symbols.

## Local data and media

`xcast/local.json` holds absolute paths to the private NTSC-U source disc
and the prepared inputs. Keep them outside the project. `Disc/` is generated
and shared between schemes. Edit the sources, never the staged files. Keep
the original disc inventory for the AFS packer. Build from one scheme at a time.

Music uses 41 ACX archives with 62 stereo cues at the source rate of 24 kHz.
The game adapter in `xcast/adx/` adds the borrowed producer, cue trim and
linear channel levels to a private build of the SDK's libADX. The game
services the player on owner visits and permits additional output refills
on new display fields during long draws. Only the normal owner advances
the cue sequencer.

The opening and both endings use MPEG-2 SFD with 640×448 video at 30 fps
and 32 kHz stereo ADX. Movie playback takes exclusive ownership of the
disc and audio paths. KOSdec services decoding separately from display.
The renderer holds a packed picture through YUV DMA and waits for the
previous render before reusing its 640-pixel-stride surface.

To prepare replacement movies, see `python3 dreamcast/prepare_movies.py --help`.
Use a new output directory and point the local movies setting at it after
the cook succeeds. The optional opening argument accepts the tuned SFD.

## Manual build tools

Use Python 3, an SH-4 GCC toolchain and [KOS Experimental](https://github.com/restricted-628/KallistiOS)
with its matching addons. Supply your own NTSC-U disc (`SLUS_205.15`). Game data,
generated tables, SDK binaries and disc images are not included.

- Prepare the local assets with the cookers in `dreamcast/graphics/tools/`,
  `dreamcast/storage/tools/`, `bgm_author.py`, `sfx_author.py` and `prepare_movies.py`
  under `dreamcast/`. For board LOD, point `DOTR_MESHOPTIMIZER` at meshoptimizer v1.0.
- Run `python3 dreamcast/compile_c.py --help` for SDK and asset inputs. The full
  overlay profile uses `--shared-overlay-window --sectl-afs`. To start a diagnostic
  build in Practice, add `--boot-lesson 1`, `2` or `3` to the full game options.
- For a full map build, run `python3 dreamcast/effects/build_practice_members.py
  BUILD OUTPUT --from-source` to generate `OUTPUT/members.json` and the rooted
  objects in `OUTPUT/audited/` without an old object archive.
- Use `dreamcast/startup_link.py` to probe resident addresses. Link all 762 members
  with `dreamcast/effects/link_shared_members.py`, then rerun the resident link
  with the matching packages and `--shared-bindings`. Check `matched_packages`
  in `shared-overlay-link.json` before staging. The probe ELF is not bootable.

## Verify the staged media on the Mac

From the project directory, with the SDK environment loaded, run the following
for the scheme you just built.

```sh
bash xcast/check_sfd.sh
python3 -B xcast/check_adx.py "$workspace/Runtime/HostTools/KOSenc/adxcheck" Release
```

The first check decodes video in display order and tests the timestamps.
The second checks the ACX extents against the music manifest and verifies
decoded lengths, sample rates, stereo channels and loop points for the staged
music and movie audio. Listen for glitches in the emulator separately.

## Test simultaneous sound restarts

With the project SDK environment sourced, build the standalone Dreamcast test.

```sh
sound="$KOS_BASE/kernel/arch/dreamcast/sound"
kos-cc -DAICA_PCM16_RESTART -I"$sound" xcast/check_audio.c "$sound/snd_stream.c" -o build/check_audio.elf
```

Boot the ELF and look for `AUDIO PASS cycles=64`. The test keeps two stereo
streams open, alternates their restart order and exercises a mono port with
PCM16 and ADPCM. It uses silent samples and the game's SYSTEM0 ring size and
deadlines. The restart limit covers both channel handoffs. The shorter stop
limit still applies to an ordinary stop.

## Dreamcast runtime checks

Xcast builds the native game and all 762 fixed overlays together. When
linking, it checks the SH-4 objects, required SDK providers, retired
platform symbols and renderer contracts. To repeat the symbol and contract
checks on the latest link, use the SDK environment from the image check.

```sh
python3 -B xcast/check_native.py build/Release/dotrdc.json
python3 -B xcast/test_native.py
```

The game thread owns PVR submission, render tickets and scene changes.
The four passes share depth and use two capture banks. Game logic normally
advances once per two display fields. The original 640×448 view is centered
on a 640×480 display. Effect records still use packed coordinates relative to
2048. Keep those data formats separate from PVR vertex coordinates.

The field-card cooker extends the final sampled row of each twiddled base
before packing. Keep the private source unchanged. Texture DMA does not
need to read that row back from VRAM. Dynamic cards extend their edge in RAM.

A clean link and disc check do not exercise the scenes. Use Release for
normal startup and Debug for the Practice cold start. Confirm scene transitions,
visuals and audible playback separately. Emulator tests cannot establish
the timing of the last sample fetch on a physical console.
