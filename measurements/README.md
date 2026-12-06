# Measurements

Probe layouts and the capture command are in [PROBES.md](PROBES.md).

## berr1.sr: BERR release on a plain STE (2026-11-26)

STE without the TF536, BERRTEST.PRG reading `$FFFA40`. Kingst LA2016 with
sigrok, 200 MHz (5 ns resolution), threshold 1.4 V, triggered on BERR falling,
10 ms. Open it with PulseView, or `sigrok-cli -i berr1.sr`.

| Channel | Signal |
|---|---|
| 0 | AS |
| 1 | BERR |
| 2 | DTACK |
| 3 | UDS |
| 4 | LDS |
| 5 | R/W |
| 6 | A1 |
| 7 | CLK8 |

487 bus errors, all word reads (R/W high, A1 low, UDS and LDS low).

- BERR held after AS rises: 70-80 ns, mean 74 ns.
- BERR low for 400-410 ns.
- CLK8 period 124.7 ns (8.02 MHz).
- AS rises 20-30 ns after a CLK8 falling edge.
- BERR rises 30-45 ns after a CLK8 rising edge, and falls 5-10 ns after one.

So GLUE releases BERR on the first CLK8 rising edge after it sees AS high,
about 35 ns after that edge. With a 68000, AS always rises at the same point
in the clock, half a clock before that edge, which gives the 70-80 ns. A 68030
negates AS at any point in the CLK8 cycle, so the release can come up to about
one CLK8 period plus 45 ns, about 170 ns, after AS. The full-speed variant
holds BR30 until BERR is high (section 16 of the specification).

## E-std1-acsidbg.sr: ACSI command bytes with the card (2026-12-04)

STE with the TF536 and standard firmware phase 1, Atari-Link on the ACSI port.
A diagnostic EmuTOS (loaded with TOSLOAD) counted down 60 s after probing the
floppy, and the capture was armed during the countdown. Floppy activity makes
bursts of 5-15 ns glitches on every channel, which fired the trigger in earlier
tries. Layout E of [PROBES.md](PROBES.md), 200 MHz, threshold 1.4 V, trigger
CS falling, 50 ms. The AS and LDS leads were swapped in this capture: the
channel named LDS is AS, and the one named AS is LDS.

The first command is a read of sector 0 on unit 0. Each byte written to the DMA
chip gives a correct ACSI chip select: about 250 ns, starting 400 ns after AS
falls, with the right data (byte 0 = `08` with A1 low, later bytes with A1
high). The Atari-Link acknowledges each one with IRQ.

Every write is then followed by a second chip select, with no socket cycle
under way:

| Real CS (us) | Second CS (us) | Length of the second (ns) |
|---|---|---|
| 2359.490 | 2359.985 | 250 |
| 2376.195 | 2376.695 | 85 |
| 2390.655 | 2391.155 | 80 |
| 2405.120 | 2405.620 | 75 |

- The second chip select starts on the first CLK8 rising edge after AS rises,
  70-75 ns after AS and 30-35 ns after that edge.
- AS falls 5-10 ns after a CLK8 rising edge and rises 15-25 ns after a falling
  edge. That is the same phase as a 68000 (see berr1.sr).
- A1 keeps its value until the next socket cycle.

The Atari-Link counts six chip selects (three real, three extra) as a complete
6-byte command, so it does not answer the fourth real byte. This matches the
diagnostic log, where every command stops at byte 3 without an IRQ. Layout F
probes the DMA chip's FCS input to find where the extra select comes from.

## F-std1-acsidbg.sr: DMA chip select and DTACK (2026-12-05)

Same setup and diagnostic EmuTOS as E-std1-acsidbg.sr, firmware phase 1 as
it was before the DTACK fix. Layout F of [PROBES.md](PROBES.md), 200 MHz,
threshold 1.4 V, trigger HDCS falling, armed during the countdown, 50 ms.

The same four real and four extra ACSI chip selects appear (HDCS at the DMA
chip, 245-250 ns and 75-250 ns). What the DMA chip sees:

- FCS goes low once per register write and rises 15-20 ns after AS. So the
  GSTMCU does not select the DMA chip twice.
- The extra HDCS starts about 20 ns after the first CLK8 rising edge after AS
  rises, 60-65 ns after AS. In byte 1, R/W and the address still hold
  `$FF8604` then, so the 68030 moving on is not the cause.
- On DMA-chip cycles the GSTMCU asserts DTACK only 20-25 ns before a CLK8
  falling edge. On the other socket cycles in the capture (about 60,000) it is
  80-100 ns before. A 68000 needs 20 ns.
- On 11 of the 12 DMA-chip cycles, the card took DTACK one falling edge late,
  so AS and FCS stayed low one CLK8 period longer than with a 68000. The DMA
  chip, still seeing FCS on the clock edge after its HDCS had ended, started a
  second access.

The firmware sampled DTACK through two flip-flops at a point 10 ns before the
socket clock fall, which needs about 30 ns of setup. It now takes DTACK
straight from the pin (specification section 6.1, bench test 22). With that
change the ROM EmuTOS finds the Atari-Link ACSI disk and boots from it.

## F-std2-acsidbg.sr: phase 2 with the DTACK fix (2026-12-05)

Same probes (layout F), diagnostic EmuTOS and settings as F-std1-acsidbg.sr,
with firmware phase 2 including the DTACK fix. EmuTOS finds no ACSI disk with
phase 2; phase 1 works.

- DTACK is now taken on the first edge: on all 16 DMA-chip cycles the GSTMCU
  asserts it 20 ns before a CLK8 falling edge, and AS rises after that edge.
- AS rises 30-35 ns after the CLK8 fall (about 10 ns later than phase 1), and
  FCS 15 ns after AS. So FCS rises only 15-20 ns before the next CLK8 rise.
- The first command byte got an extra HDCS (at 730 ns, 20 ns after the second
  CLK8 rise after AS), with the same FCS timing as the five bytes that did
  not. The DMA chip's sample of FCS at that rise is marginal. One extra chip
  select is enough to put Atari-Link out of step with the command.

So the phase option also sets how close the end of a DMA-chip cycle comes to
the DMA chip's clock edge. Phase 1 is the setting for this machine.

## B-fs1-berrtest.sr: bus errors at full speed (2026-12-06)

Full-speed firmware phase 1 with the STERM fix, BERRTEST.PRG looping on a bus
error. Probe layout B, 200 MHz, threshold 1.4 V, trigger BERR falling, 50 ms.
Two more captures of the same run gave the same figures.

1300 bus errors, none with a fault:

- BERR is low for 120-155 ns.
- BR30 falls 5-10 ns after BERR, stays low until BERR is high and rises 5-25
  ns after it. AS30 rises 60-75 ns before BERR does.
- The CPU grants the bus (BG30 low) while BR30 is held and takes it back
  after BR30 rises. It starts no new cycle while BERR is low.
- BG to the socket never falls.

## B-fs1-dma.sr: DMA bus arbitration at full speed (2026-12-06)

Same firmware, probes and settings as B-fs1-berrtest.sr, trigger BR falling,
52 ms of disk DMA. Two more captures gave the same figures.

5925 DMA requests (BR low 280 ns or longer), none with a fault:

- BR30 follows BR in 5-15 ns, and the CPU answers with BG30 40-125 ns later.
- The card passes BG to the socket 40-820 ns after BG30, always with socket
  AS and AS30 high (AS30 for at least 40 ns) and the card's bus buffers off.
- BGACK is low for about 4 us per burst (8 us for two bursts back to back).
  BGACK30 follows it in 5-10 ns, and the buffers stay off throughout.
- The first socket cycle starts 310-330 ns after BGACK rises.

BG30 falls twice per request (11850 times). The DMA chip asserts BGACK while
BR is still low, so the 68030 negates BG30 and then asserts it again for
40-100 ns until BR rises. When the DMA chip releases BR, the line often
bounces low again for 5-10 ns. With the disk-activity noise (bursts of
5-10 ns glitches on many channels at once, seen before), 1303 BR pulses are
shorter than 100 ns. BG to the socket falls exactly 5925 times, once per real
request: the socket gets the bus only while it asks for it.
