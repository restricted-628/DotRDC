#!/usr/bin/env python3
from math_provider import host_math_flags
from pathlib import Path
import subprocess,sys
sdk=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve();native=Path(__file__).resolve().parents[1]
hw=sdk/'kernel/arch/dreamcast/hardware/pvr'
cmd=['cc',*host_math_flags(),'-std=gnu17','-O1','-g','-fsanitize=address,undefined','-I'+str(sdk/'utils/pvr-residency-test/include'),'-I'+str(sdk/'kernel/arch/dreamcast/include'),'-I'+str(native/'include'),'-I'+str(out/'generated'),str(native/'tests/practice_picture_test.c'),*[str(hw/(x+'.c')) for x in ('pvr_mem_reservation','pvr_texture_layout','pvr_texture_reservation','pvr_texture_residency')],'-o',str(out/'practice-picture-test')]
subprocess.run(cmd,check=True);subprocess.run([str(out/'practice-picture-test')],check=True)
