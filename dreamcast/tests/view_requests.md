# Resident camera and its overlay callers

`sh dreamcast/tests/check_view_requests.sh /path/to/sh-elf-gcc` compiles
the real camera translation unit and executes its accessor, inquiry, pause
and free routines on the SH-4 simulator. The fixture supplies the single
view handle and eight request records, not a renderer. The 49 checks cover
the live vector at offset 0x20, invalid or empty views, and matching active
requests by owner and target without changing their neighboring flag bits.

The old module name `func_001F9AD0` refers to `SzView_GetSP`, which returns
the address of four floats, not an integer result. Most consumers copy that
vector; a few retain the address in an integer slot or use another vector
layout. Keep those conversions at the consumer and use one provider.

In the full working-tree SH-4 compile, this interface unblocked the resident
camera and 12 battle overlays: b051, b106, b164, b172, b173, b179, b199,
b398, b626, b630, b700 and b748. Each object imported the resident spelling,
and a separate relocatable link of each with the camera object resolved it.
That does not establish an overlay load address, a complete game link, or
correct rendered frames.
