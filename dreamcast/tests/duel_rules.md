# Resident duel rules

Run `sh dreamcast/tests/check_duel_rules.sh /path/to/sh-elf-gcc` with an SH-4
GCC/binutils toolchain and GDB simulator. The script uses the real ten
resident rule translation units. It retains the relocatable group, its
external symbol list, the fixture executable and its execution log in a new
directory under `build/dreamcast`.

The simulator executes the game's destruction-completion and effect-module
bookkeeping routines. Its 84 checks cover all three busy renderer handles,
no destruction before all handles finish, enumeration of the 22 board slots
across both sides, and success/failure accounting without overwriting adjacent
state. Unit deletion and module admission are controlled at their interfaces.

Two calling conventions matter beyond this fixture. The original duel action
passes the hand-operation request and state for both setup (mode 0) and poll
(mode -1); the native dispatcher passes all three on to fusion, equip or
failure. Revival also consumes the unit record returned by the add-unit
wrapper. Dropping that pointer or relying on the old CPU's argument registers
surviving a call is not equivalent.

The ten-object group linked with 225 unresolved external names. That is a
relocatable link, not a runnable duel; it does not validate the game renderer,
overlay loading, or visible card animations.
