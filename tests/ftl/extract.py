#!/usr/bin/env python3
"""extract.py FILE: takes from FILE (rk30_ftl.c, the real driver) the FTL part (reading and writing, without
the controller and without the block layer) to compile it in the simulator (sim.c)."""
import os, sys
d = os.path.dirname(os.path.abspath(__file__))
s = open(sys.argv[1]).read()

def cut(a, b):
    i = s.index(a); j = s.index(b, i)
    return s[i:j]

SEP = '/* ------------------------------------------------------------------------------------------ */\n'
head = cut('#define DRV_NAME', SEP + '/* controller ')
ftl = cut(SEP + '/* FTL ', '/* -------- controller: program and erase -------- */')
wr = cut('/*\n * orig: Ftl2FlashProg.', SEP + '/* block devices ')
open(os.path.join(d, 'ftl_extracted.c'), 'w').write(
    '/* made by extract.py: do not edit */\n' + head + '#include "sim_flash.h"\n' + ftl + wr)
