# DotRDC audio budget probes

Run from the retarget snapshot with the SH-4 GCC/GDB toolchain. The probes
write build products to a temporary directory and consume the SDK checkout
and private authored bank directory read-only.

- `sh dreamcast/audio_budget/run.sh /path/to/sh-elf-gcc` links the game
  sound lifecycle, cue, and movie transition functions with controlled
  device, file and graphics services. It executes them in GDB's SH-4
  instruction simulator and scans the real `dotr_sd_work` allocation.
  The movie overlap mask has bits 1 for BGM, 2 for an SFX bank and 4 for the
  game's sound enabled flag. The expected three cases are 0 (clean),
  7 (BGM stop times out with a lent bank), and 6 (BGM stop succeeds while
  the bank stays lent). This is a regression witness for the current
  handoff behavior. It does not exercise the AICA mixer.
- `sh dreamcast/audio_budget/measure_movie.sh /path/to/sh-elf-gcc /path/to/pinned/kos [/path/to/pinned/sh4zam]`
  links only the sizing calls for the current `kos_movie.c` configuration.
  It runs the SDK's real measure function using the target's structure
  sizes. Update the probe if the movie workspace configuration changes.
- `python3 dreamcast/audio_budget/banks.py /path/to/existing/full-sfb-output`
  verifies the private authoring manifest and measures images, metadata
  and aligned upload payloads. It reports arithmetic bounds for four
  loaded slots and an old-plus-new replacement. Allocator fragmentation
  and slot loans can prevent a mathematically fitting replacement.
