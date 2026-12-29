#!/usr/bin/env python3
"""Compile the real vertex program lookup of stone_d9.h against counted mock programs."""
from pathlib import Path
import subprocess, tempfile
HERE=Path(__file__).resolve().parent
s=(HERE.parent/'next/surfaces/stone_d9.h').read_text()
a='static int swProgramOf('; b='    static DWORD program[SW_PROGRAM_WORDS];'
assert s.count(a)==1 and s.count(b)==1
with tempfile.TemporaryDirectory() as t:
    (Path(t)/'actual.h').write_text(s[s.index(a):s.index(b)]+'    (void)color; assert(size==swPrograms[k].words*4 && code[0]==1000u*k); built++; sw.vs[k]=ours; return 1;\n}\n')
    subprocess.run(['clang','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-fsanitize=address,undefined','-fno-sanitize-recover=all','-I',t,HERE/'program_table.c','-o',f'{t}/x'],check=True)
    subprocess.run([f'{t}/x'],check=True)
