#!/usr/bin/env python3
"""Check Main_Term against the native renderer retirement contract."""

import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory


GAME = Path(__file__).resolve().parents[3]
HARNESS = r"""
#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
typedef int32_t s32;

static int callback_clears, render_attempts, views, models, pads;
static int render_result, request_pending, dotr_file_servicing;
s32 SzFile_InqRequest(s32 owner) {
    assert(owner == -1);
    return request_pending;
}
s32 RhFile_Term(void);
s32 RhBase_SetVSyncCallback(void (*callback)(void)) {
    assert(!callback && ++callback_clears == 1);
    return 1;
}
s32 RhBase_Term(void) {
    ++render_attempts;
    assert(!views && !models && !pads && callback_clears == 1);
    return RhFile_Term() ? render_result : 0;
}
s32 SzView_Destroy(s32 index) {
    assert(index == 0 && !views && !models && !pads && render_result == 1);
    ++views;
    return 1;
}
s32 SzModel_Destroy(s32 index) {
    assert(views == 1 && index == models && !pads);
    ++models;
    return 1;
}
void SzPad_Term(void) {
    assert(models == 84 && !pads);
    ++pads;
}
"""
CHECK = r"""
int main(int argc, char **argv) {
    assert(argc == 2);
    request_pending = 1;
    render_result = 1;
    assert(Main_Term() == 0);
    request_pending = 0;
    dotr_file_servicing = 1;
    assert(Main_Term() == 0);
    dotr_file_servicing = 0;
    render_result = 0;
    assert(Main_Term() == 0);
    assert(render_attempts == 3 && callback_clears == 1);
    assert(!views && !models && !pads);

    if (!strcmp(argv[1], "fatal")) {
        render_result = -EIO;
        assert(Main_Term() == -EIO);
        render_result = 1;
        assert(Main_Term() == -EIO);
        assert(!views && !models && !pads);
    } else {
        assert(!strcmp(argv[1], "complete"));
        render_result = 1;
        assert(Main_Term() == 1 && Main_Term() == 1);
        assert(views == 1 && models == 84 && pads == 1);
    }
    assert(render_attempts == 4 && callback_clears == 1);
    return 0;
}
"""


def run(*args):
    print("$", shlex.join(map(str, args)), flush=True)
    subprocess.run(args, check=True)


def main():
    file_source = (GAME / "src/system/szfile.c").read_text()
    file_start = file_source.index("s32 RhFile_Term(void) {")
    file_end = file_source.index("\n}", file_start) + 2
    main_source = (GAME / "src/core/main.c").read_text()
    main_start = main_source.index("/* Shuts the systems down. */")
    main_end = main_source.index("/* The main loop:", main_start)
    with TemporaryDirectory(prefix="dotr-main-term-") as directory:
        temp = Path(directory)
        source = temp / "main_term.c"
        source.write_text(HARNESS + file_source[file_start:file_end] + "\n" +
                          main_source[main_start:main_end] + CHECK)
        for opt in ("-O0", "-O2"):
            executable = temp / "main_term"
            run(os.environ.get("CC", "cc"), "-DDOTR_DREAMCAST", "-std=c17",
                opt, "-g", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
                source, "-o", executable)
            run(executable, "complete")
            run(executable, "fatal")
            print(f"PASS {opt} queued/in-callback file, pending renderer, one-shot completion and fatal hold")


if __name__ == "__main__":
    main()
