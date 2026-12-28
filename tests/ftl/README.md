# FTL simulator

Runs the real FTL code of `rk30_ftl.c` on a NAND in memory, with random writes, restarts, program errors and
power cuts, and checks all the data against a copy in RAM.

    scripts/fetch-sources.sh      # once
    tests/ftl/run.sh [seeds]      # default 1; each one takes about 3 minutes

The big NAND is needed too: a table of only 1024 pairs once lost data on a tablet with 1135 rewritten blocks,
and this cannot happen with 300 blocks.

The controller code (stalls, read-retry) is not simulated. On the tablet,
`echo 97 > /sys/module/rk30_ftl/parameters/test_stall` pretends a stall every 97 pages written.
