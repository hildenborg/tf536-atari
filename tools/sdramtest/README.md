# SDRAMTEST.PRG

Tests the TF536's 64 MB SDRAM (`$01000000`-`$04FFFFFF`), step 3 of section 13.2
of the specification. Needs the TF536 Atari ST firmware: it stops unless
`$05000000` reads `$E05x`.

## What it tests

Each test fills the whole range, then reads it all back. It runs them once
with the 68030 caches off, and once with them on as EmuTOS sets them (data
cache with bursts and write-allocate, instruction cache):

- **data lines**: walking ones and zeros on all 32 data lines;
- **address** and **inverted address**: every longword holds its own address,
  which finds address lines that are stuck or shorted;
- **random**: pseudo-random values;
- **byte and word writes**: each longword is written as a long, then
  overwritten in bytes and words, which tests the byte lanes (DQM).

Then **refresh**: it fills the SDRAM with random values, waits 60 seconds with
caches off, and checks it.

For each test it prints OK, or the number of errors and which data bits
differed, followed by the first 8 errors. An error shows the address, the value
written and the value read, and then a second read with the data cache cleared.
If the second read is right, the fault was in reading; if it shows the same
wrong value, the write went wrong. Esc stops it. A full run takes a few minutes.

## When the OS already uses the SDRAM

EmuTOS finds the SDRAM at boot as fast RAM (it calls it TT-RAM) and uses it.
TOSLOAD adds it with `Maddalt` too. In both cases SDRAMTEST tests only the
largest free block, which it claims with `Mxalloc` and gives back at the end;
it prints the range. Run it straight after booting, so that almost all of the
SDRAM is free. It never tests outside `$01000000`-`$04FFFFFF` (or above
`$04F80000` with the shadow on), whatever the OS has. If the OS's fast RAM goes
past `$05000000` it warns: that memory is the control register and, above
`$0500FFFF`, ST-RAM seen again through the motherboard, so the OS can overwrite
itself. An EmuTOS that probes for TT-RAM finds that much on the TF536. With a TOS that does not use the SDRAM, all 64 MB are tested.
It refuses to run while the ROM shadow is on without the OS knowing the SDRAM,
since the copy of the OS is then in the top 512 KB.

## Building

`make`, with the same toolchain as TOSLOAD. `-DHATARI_TEST` builds a version
that skips the `$05000000` check, for Hatari with `--ttram 64` (and
`--addr24 false`); Hatari has no TF536, so that build must not be used on a
real machine. Hatari does not model the SDRAM's timing, so it only checks the
program.
