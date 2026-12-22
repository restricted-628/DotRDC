# DotRDC audio budget probes

Run from the retarget snapshot with the SH-4 GCC/GDB toolchain. The probes
write build products to a temporary directory and consume the SDK checkout
and private authored bank directory read-only.

- `sh dreamcast/audio_budget/run.sh /path/to/sh-elf-gcc` links the game
  sound lifecycle, cue, and movie transition functions with controlled
  device, file and graphics services. It executes them in GDB's SH-4
  instruction simulator and scans the real `dotr_sd_work` allocation.
  With ADX and banked voices the control area is 192 bytes (previously
  10,880), plus the unchanged 32-byte guard. The native owners handle
  their own reads. Comparison builds retain their separate PCM workspace.
  The movie overlap mask has bits 1 for BGM, 2 for an SFX bank and 4 for the
  game's sound enabled flag. Both admitted movies have mask 6: the bank
  stays resident, the game stays enabled, and BGM is stopped. A failed BGM
  stop refuses the intervening movie; a later retry succeeds. This checks
  ownership, not AICA mixer output.
- `sh dreamcast/audio_budget/measure_movie.sh /path/to/sh-elf-gcc /path/to/pinned/kos [/path/to/pinned/sh4zam]`
  measures the retired SFD profile only. Do not count this as TM2X memory.
- `python3 dreamcast/audio_budget/banks.py /path/to/existing/full-sfb-output`
  verifies the private authoring manifest and measures images, metadata
  and aligned upload payloads. It reports arithmetic bounds for four
  loaded slots and an old-plus-new replacement. Allocator fragmentation
  and slot loans can prevent a mathematically fitting replacement.
