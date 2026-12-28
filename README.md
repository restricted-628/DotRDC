# DotRDC

A Dreamcast port of the PS2 game Yu-Gi-Oh! The Duelists of the Roses.

Based on [dotr-decomp](https://github.com/kira-502/dotr-decomp/tree/03cd12eb3a78228b10277a1fdb161998e1c37778).
See [LICENSE.decomp](LICENSE.decomp) and [third-party notices](THIRD_PARTY_NOTICES.md).

## Building for Dreamcast

Use Python 3, an SH-4 GCC toolchain and [KOS Experimental](https://github.com/restricted-628/KallistiOS)
with its matching addons. Supply your own NTSC-U disc (`SLUS_205.15`). Game data,
generated tables, SDK binaries and disc images are not included.

- Prepare the local assets with the cookers in `dreamcast/graphics/tools/`,
  `dreamcast/storage/tools/`, `bgm_author.py`, `sfx_author.py` and `prepare_movies.py`
  under `dreamcast/`. For board LOD, point `DOTR_MESHOPTIMIZER` at meshoptimizer v1.0.
- Run `python3 dreamcast/compile_c.py --help` for SDK and asset inputs. The full
  overlay profile uses `--stock-overlay-pilot --shared-overlay-window --sectl-afs`.
- Use `dreamcast/startup_link.py` to probe resident addresses. Link all 762 members
  with `dreamcast/effects/link_shared_members.py`, then rerun the resident link
  with the matching packages and `--shared-bindings`. Check `matched_packages`
  in `shared-overlay-link.json` before staging. The probe ELF is not bootable.
