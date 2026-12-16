# 5. Plan: build it yourself with AI

Rule: ask AI to explain and review, write the code yourself first, and accept
nothing until a test passes. Times assume about 8 hours a week (estimates).

| # | Week | Build | Done when |
|---|---|---|---|
| 1 | 1 | setup, hello-world module | insmod/rmmod works in a VM |
| 2 | 2 | CRC and whitening in Python, then C | test_model.py passes on your C |
| 3 | 3 | register map | you can defend every bit |
| 4 | 4 | platform + misc device with sim backend | /dev/blepkt0 appears |
| 5 | 5 | ioctl, locking, fake interrupt | run_qemu.sh passes |
| 6 | 6-7 | your own Verilog | test_rtl.py passes |
| 7 | 8-10 | QEMU ARM device model + device tree | driver runs with sim=0 |
| 8 | 11-12 | FPGA SoC board (e.g. Zynq) with AXI-Lite wrapper | same tests on hardware |

Milestones 7 and 8 are **not in this package**. They are where the untested
real-hardware path gets exercised, so they matter most for a job.

## Prompts
- M2: "Explain an LFSR with a 4-bit example. Then quiz me. No BLE code yet."
- M3: "Act as the software engineer reviewing this register map. Find races and
  missing error cases: <paste 02-registers.md>"
- M4: "Here is my probe(). List every error path that leaks or crashes. Do not
  rewrite it."
- M5: "What happens if two processes call the ioctl while one gets a signal?
  Point to the lines."
- M6: "Here is my failing simulation output. Help me find the first cycle where
  RTL and model differ."
- M7: "Explain how to add a memory-mapped device to the QEMU ARM virt machine,
  for my QEMU version. Cite the source files."

## Working habits
- One milestone per chat; paste the register map at the start.
- Check AI claims about kernel APIs in the source of *your* kernel version.
- Run `scripts/checkpatch.pl` and build with `W=1`.

## Stretch goals
1. Support several instances (number the /dev nodes).
2. Device tree binding in YAML, checked with dt_binding_check.
3. DMA instead of word-by-word buffer writes; then measure both.
4. debugfs register dump.

## For your CV
A public repo with test output, a short demo, and one page explaining a bug you
found and how. Say clearly which parts ran on real hardware.
