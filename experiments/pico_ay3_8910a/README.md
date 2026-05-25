# AY-3-8910A driven by a Raspberry Pi Pico — minimal "does it work" test

The simplest workable design that proves a Raspberry Pi Pico can drive an
AY-3-8910A and make it produce sound. If the speaker emits a steady ~440 Hz
tone after flashing, the wiring and bus protocol are correct.

## Why this is the minimum

- **No level shifters.** The Pico's 3.3 V outputs are above the AY's TTL-high
  threshold (≥ 2.0 V). We never read from the AY, so the Pico never sees 5 V
  on an input.
- **No crystal.** The Pico generates the AY clock from a PWM output
  (~2 MHz, within the AY's 1–2 MHz spec).
- **A8 / /A9 left unconnected.** They have an internal pull-up / pull-down,
  so the chip is selected by default.
- **BC2 hard-tied to 5 V.** Reduces the bus protocol to BC1 + BDIR only
  (3 useful states: inactive / latch-address / write-data).
- **Passive audio mixer.** Three resistors and one capacitor — no op-amp.
- **One power rail.** Pico over USB; AY runs from the Pico's VBUS pin.

## Bill of materials

| Qty | Part                                                |
|----:|-----------------------------------------------------|
| 1   | AY-3-8910A (DIP-40)                                 |
| 1   | Raspberry Pi Pico (or Pico 2, pin-compatible)       |
| 3   | 1 kΩ resistor (audio mixer)                         |
| 1   | 10 µF electrolytic capacitor (audio DC-block)       |
| 1   | 0.1 µF ceramic capacitor (AY VCC decoupling)        |
| 1   | Breadboard + jumpers                                |
| 1   | Powered speaker or amplifier with 3.5 mm input      |

## Pin map

### Pico → AY (12 wires)

| Pico GPIO | AY pin     | Function                  |
|----------:|-----------:|---------------------------|
| GP0..GP7  | 37..30     | DA0..DA7 (data bus)       |
| GP10      | 29         | BC1                       |
| GP11      | 27         | BDIR                      |
| GP15      | 23         | /RESET (active low)       |
| GP21      | 22         | CLOCK (~2 MHz from PWM)   |

### Power and tie-offs

| AY pin     | Connect to                          |
|-----------:|-------------------------------------|
| 40 (VCC)   | Pico VBUS (5 V from USB) + 0.1 µF to GND |
| 1 (VSS)    | GND                                 |
| 28 (BC2)   | 5 V                                 |
| 24 (/A9)   | leave open (internal pull-down)     |
| 25 (A8)    | leave open (internal pull-up)       |
| IOA / IOB  | leave open                          |
| TEST 1/2   | leave open                          |

### Audio output

```
AY pin 4  (CHA) ──[1 kΩ]──┐
AY pin 3  (CHB) ──[1 kΩ]──┼───┤(+)10 µF(-)├─── TIP   ──► powered speaker
AY pin 38 (CHC) ──[1 kΩ]──┘                     SLEEVE ── GND ──►
```

The three analog outputs sum at the resistor junction; the cap blocks DC.

## Firmware behavior

The test firmware (`main.c`):

1. Drives GP0..GP7, BC1, BDIR, /RESET as outputs.
2. Starts a 2 MHz square wave on GP21 (PWM).
3. Pulses /RESET low for 10 µs.
4. Writes four AY registers:
   - R0 = 0x1C, R1 = 0x01 — tone period for channel A (~440 Hz at 2 MHz clock).
   - R7 = 0x3E — mixer: enable tone A only, disable noise and I/O outputs.
   - R8 = 0x0F — channel A volume at max, fixed (no envelope).
5. Loops forever — tone should be continuous.

### Bus protocol (BC2 hard-tied high)

| BDIR | BC1 | State           |
|:----:|:---:|-----------------|
| 0    | 0   | inactive        |
| 0    | 1   | read (unused)   |
| 1    | 0   | write data      |
| 1    | 1   | latch address   |

Each write to a register is two phases: place the register number on
DA0..DA7 with BC1=1 BDIR=1 (latch address), return to inactive, then place
the value with BC1=0 BDIR=1 (write data), return to inactive.

The Pico drives 2 µs holds between transitions — far more than the AY's
~500 ns minimum, so timing margins are not a concern.

## Build

Requires the Pico SDK on the host. Standard out-of-tree build:

```
cd experiments/pico_ay3_8910a
mkdir build && cd build
cmake -DPICO_SDK_PATH=/path/to/pico-sdk ..
make -j
```

This produces `pico_ay_test.uf2`. Hold BOOTSEL on the Pico, plug in USB,
drop the .uf2 onto the mass-storage device.

## What "works" looks like

Within a second of power-up, a steady tone near 440 Hz is audible from the
speaker. If silent: check the AY clock with a scope or logic analyzer on
pin 22 (should be ~2 MHz square wave), check VCC = 5 V on pin 40, check
that GP15 went high after the reset pulse, and confirm BC2 is actually at
5 V.

## References

- General Instrument AY-3-8910/8912 Programmable Sound Generator Data Manual
- Raspberry Pi Pico C/C++ SDK documentation
