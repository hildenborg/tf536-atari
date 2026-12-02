# Probe layouts for the Kingst LA2016

Fixed channel layouts, so that every capture in this folder uses the same
names. Pin numbers are CPLD pins (TQFP-144, section 3.1 of the
specification). A signal that also goes to the motherboard can be probed
wherever it is easier to reach, such as the 68000 socket.

Channels 5 (RW30) and 6 (AS30) are the same in every layout, so those two
probes never move.

## Settings

- Threshold 1.4 V: it suits both the CPLD's 3.3 V outputs and the 5 V
  motherboard signals.
- 200 MHz (5 ns per sample) unless stated otherwise.
- Several ground leads close to the card.
- The CPLD's pins are 0.5 mm apart, and hook clips easily bridge two of
  them. Thin wires (about 30 AWG) soldered to vias, series resistors or the
  motherboard end are safer. Keep the leads short.

What 5 ns resolution cannot show: SDRAM setup and hold margins (4.2 and
5.8 ns), the 68030's minimum clock phase (9.5 ns) and CLKRAM (100 MHz). CLKCPU
at 50 MHz gets only 4 samples per period: enough to see 50 MHz against 25 MHz
and when it switches, but not exact phase lengths. Those need an oscilloscope.

## A: motherboard cycles (main layout)

| Ch | Name | CPLD pin | Notes |
|---|---|---|---|
| 0 | CLK8 | 66 | CLK7M_RAW, the 8 MHz socket clock |
| 1 | AS | 77 | |
| 2 | UDS | 76 | |
| 3 | LDS | 75 | |
| 4 | DTACK | 60 | |
| 5 | RW30 | 80 | |
| 6 | AS30 | 86 | |
| 7 | DSACK1 | 92 | |
| 8 | CLKCPU | 94 | Connect only when needed; it loads the CPU's clock line |
| 9 | BERR | 87 | |
| 10 | VPA | 68 | |
| 11 | VMA | 70 | |
| 12 | E | 69 | |
| 13 | BUSEN | 88 | |
| 14 | STERM | 91 | |
| 15 | RESET | 74 | |

    -C CH0=CLK8,CH1=AS,CH2=UDS,CH3=LDS,CH4=DTACK,CH5=RW30,CH6=AS30,CH7=DSACK1,CH8=CLKCPU,CH9=BERR,CH10=VPA,CH11=VMA,CH12=E,CH13=BUSEN,CH14=STERM,CH15=RESET

Uses:

- **Clock phase** (standard firmware): CLK8 against AS, UDS and LDS. By
  calculation, phase 1 puts AS 12-22 ns after CLK8 rises. Trigger `AS=f`.
- **BERR with the card fitted:** run BERRTEST and trigger `BERR=f`. This
  shows how long after AS30 and AS the socket releases BERR (estimated at up to
  about 170 ns).
- **6800-style cycles:** trigger `VMA=f` and check E, VPA and the strobes.
- **Reset:** use 1 MHz, 200000 samples (200 ms) and trigger `RESET=f` with
  `captureratio=5`. This shows the RESET length, including the open question
  of whether the STE reset button holds RESET longer than 17 ms.

## B: bus arbitration (floppy DMA, STE blitter)

Changes from A: channels 8, 10, 11, 12, 14 and 15.

| Ch | Name | CPLD pin |
|---|---|---|
| 0 | CLK8 | 66 |
| 1 | AS | 77 |
| 2 | UDS | 76 |
| 3 | LDS | 75 |
| 4 | DTACK | 60 |
| 5 | RW30 | 80 |
| 6 | AS30 | 86 |
| 7 | DSACK1 | 92 |
| 8 | BR30 | 97 |
| 9 | BERR | 87 |
| 10 | BR | 71 |
| 11 | BG | 61 |
| 12 | BGACK | 64 |
| 13 | BUSEN | 88 |
| 14 | BG30 | 100 |
| 15 | BGACK30 | 104 |

    -C CH0=CLK8,CH1=AS,CH2=UDS,CH3=LDS,CH4=DTACK,CH5=RW30,CH6=AS30,CH7=DSACK1,CH8=BR30,CH9=BERR,CH10=BR,CH11=BG,CH12=BGACK,CH13=BUSEN,CH14=BG30,CH15=BGACK30

Uses:

- **DMA and blitter handover:** trigger `BR=f`.
- **Full-speed variant after a bus error:** run BERRTEST and trigger `BERR=f`.
  BR30 should go low with BERR and stay low until BERR is high. BG30 may go
  low meanwhile, but BG must stay high.

## C: SDRAM

Changes from A: everything except channels 5, 6, 14 and 15.

| Ch | Name | CPLD pin |
|---|---|---|
| 0 | RAMCS | 21 |
| 1 | RAS | 20 |
| 2 | CAS | 19 |
| 3 | RAMWE | 17 |
| 4 | CLKRAME | 5 |
| 5 | RW30 | 80 |
| 6 | AS30 | 86 |
| 7 | RAMOE | 2 |
| 8 | CBREQ | 81 |
| 9 | CBACK | 85 |
| 10 | ARAM10 | 24 |
| 11 | BA0 | 23 |
| 12 | BA1 | 22 |
| 13 | CIIN | 78 |
| 14 | STERM | 91 |
| 15 | RESET | 74 |

    -C CH0=RAMCS,CH1=RAS,CH2=CAS,CH3=RAMWE,CH4=CLKRAME,CH5=RW30,CH6=AS30,CH7=RAMOE,CH8=CBREQ,CH9=CBACK,CH10=ARAM10,CH11=BA0,CH12=BA1,CH13=CIIN,CH14=STERM,CH15=RESET

Uses:

- **Command order** and bursts: trigger `STERM=f`. A command is the state of
  RAMCS, RAS, CAS and RAMWE; ARAM10 shows auto-precharge and precharge-all.
- **Refresh rate:** a refresh is RAMCS, RAS and CAS low with RAMWE high
  (`-t RAMCS=0,RAS=0,CAS=0,RAMWE=1`). Use 20 MHz and a long capture to count
  them; there should be one at least every 7.8 us on average.
- **Start-up:** trigger `RESET=r` after power-up, or after a reset longer
  than the limit in section 10.5, to see the SDRAM initialisation. Shorter
  resets keep the SDRAM contents and do not initialise it.

## D: IDE

Changes from A: channels 0-4 and 8.

| Ch | Name | CPLD pin |
|---|---|---|
| 0 | IDECS0 | 33 |
| 1 | IDECS1 | 59 |
| 2 | IOR | 57 |
| 3 | IOW | 58 |
| 4 | IDEWAIT | 34 |
| 5 | RW30 | 80 |
| 6 | AS30 | 86 |
| 7 | DSACK1 | 92 |
| 8 | IDEINT | 35 |
| 9 | BERR | 87 |
| 10 | VPA | 68 |
| 11 | VMA | 70 |
| 12 | E | 69 |
| 13 | BUSEN | 88 |
| 14 | STERM | 91 |
| 15 | RESET | 74 |

    -C CH0=IDECS0,CH1=IDECS1,CH2=IOR,CH3=IOW,CH4=IDEWAIT,CH5=RW30,CH6=AS30,CH7=DSACK1,CH8=IDEINT,CH9=BERR,CH10=VPA,CH11=VMA,CH12=E,CH13=BUSEN,CH14=STERM,CH15=RESET

Uses:

- **Strobe timing:** trigger `IOR=f` or `IOW=f`. Data cycles are 800 ns in the
  full-speed variant and 900 ns in the standard firmware.
- **IORDY:** check that DSACK1 waits while IDEWAIT is low.

## Capture command

Add the `-C` line of the layout in use:

    sigrok-cli -d kingst-la2016 \
        -c samplerate=200MHz:voltage_threshold=1.4-1.4:captureratio=10 \
        -C ... --samples 2000000 -t BERR=f -o measurements/NAME.sr

2000000 samples at 200 MHz is 10 ms. Name each file after the layout, the
firmware and what was running, for example `A-fs1-berrtest.sr`, and add a
section about it to README.md.
