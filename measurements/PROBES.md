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

## E: ACSI command bytes (Atari-Link)

Probes the ACSI bus at the Atari-Link's Pico, which shows exactly what the
Pico sees after its level buffers. The Pico's legs are 2.54 mm apart, so hook
clips are safe here. Header pins are the standard Raspberry Pico pinout;
GPIO numbers are from `atari-link/firmware/src/acsi/acsi.cpp`. The Pico's
ground pins are 3, 8, 13, 18, 23, 28, 33 and 38.

Channels 5 and 6 stay on RW30 and AS30, so the data lines are split around
them.

| Ch | Name | Where | Notes |
|---|---|---|---|
| 0 | D0 | Pico GPIO 4, pin 6 | ACSI data |
| 1 | D1 | Pico GPIO 5, pin 7 | |
| 2 | D2 | Pico GPIO 6, pin 9 | |
| 3 | D3 | Pico GPIO 7, pin 10 | |
| 4 | D4 | Pico GPIO 8, pin 11 | |
| 5 | RW30 | CPLD 80 | |
| 6 | AS30 | CPLD 86 | |
| 7 | D5 | Pico GPIO 9, pin 12 | |
| 8 | D6 | Pico GPIO 10, pin 14 | |
| 9 | D7 | Pico GPIO 11, pin 15 | |
| 10 | CS | Pico GPIO 13, pin 17 | ACSI chip select, active low |
| 11 | A1 | Pico GPIO 14, pin 19 | Low for the first command byte |
| 12 | IRQ | Pico GPIO 21, pin 27 | Atari-Link's side of its IRQ buffer |
| 13 | LDS | CPLD 75 | The DMA chip is on D0-D7, so writes to it use LDS |
| 14 | AS | CPLD 77 | |
| 15 | CLK8 | CPLD 66 | |

    -C CH0=D0,CH1=D1,CH2=D2,CH3=D3,CH4=D4,CH5=RW30,CH6=AS30,CH7=D5,CH8=D6,CH9=D7,CH10=CS,CH11=A1,CH12=IRQ,CH13=LDS,CH14=AS,CH15=CLK8

How the Atari-Link reads a command: it waits for CS to fall, checks A1, and
reads D0-D7 about 20 ns later (PIO `wait 0 PIN ACSI_CS` then `in PINS, 8`).
It then pulls IRQ low to ask for the next byte and waits for CS to go high
and fall again. It does not look at the ACSI R/W line.

Uses:

- **First command at boot:** trigger `CS=f`, start the capture, then switch
  on or reset the ST. EmuTOS's first command goes to unit 0, so the first
  byte's top three bits are 000. Check:
  - Is D0-D7 stable when CS falls and for 30 ns after?
  - Is A1 low for the first byte and high for the rest?
  - Does IRQ go low after each byte? If it answers the first byte but not
    the later ones, the data is suspect. If it never answers, suspect CS, A1
    or the Atari-Link itself.
- **CS against the socket cycle:** LDS and AS show which motherboard write
  produced each CS, and CLK8 shows its phase. Measure the time from LDS
  falling to CS falling, and from CS rising to LDS rising.
- **With and without the card:** the same capture with the original 68000
  (channels 5, 6 and 13-15 moved to the 68000 socket's R/W, AS, LDS and CLK)
  gives the reference timing to compare against.

## Capture command

Add the `-C` line of the layout in use:

    sigrok-cli -d kingst-la2016 \
        -c samplerate=200MHz:voltage_threshold=1.4-1.4:captureratio=10 \
        -C ... --samples 2000000 -t BERR=f -o measurements/NAME.sr

2000000 samples at 200 MHz is 10 ms. Name each file after the layout, the
firmware and what was running, for example `A-fs1-berrtest.sr`, and add a
section about it to README.md.
