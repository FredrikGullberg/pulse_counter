# pulse_counter

Bidirectional quadrature pulse counter for the **ESP32-C3 SuperMini with built-in 0.42" OLED**. Two phase-shifted 12 V signals (A/B) are decoded, and the signed pulse count is shown on the display. The count goes up or down depending on which channel leads.

## Hardware

| Item | Details |
|---|---|
| Board | ESP32-C3 SuperMini with 0.42" OLED (ESP32-C3FH4, 4 MB flash, USB-C, purple PCB) |
| Display | SSD1306, I²C address `0x3C`, 72×40 visible area |
| Input A | GPIO3 (pin labelled `3`) |
| Input B | GPIO4 (pin labelled `4`) |
| Reset counter | BOOT button (GPIO9) |
| Reserved | GPIO5/6 (OLED I²C), GPIO8 (LED, strapping), GPIO2 (strapping) |

The silkscreen numbers on this board are the GPIO numbers.

### 12 V input divider

The ESP32-C3 inputs are 3.3 V only. Use one divider per channel:

```
12 V signal ──[R1 10k]──┬── GPIO3 / GPIO4
                        │
                     [R2 3k3]
                        │
GND (common) ───────────┴── GD on the board
```

| Input | GPIO |
|---|---|
| 11 V | 2.73 V |
| 12 V | 2.98 V |
| 13.8 V | 3.42 V |

- VIH of the ESP32-C3 is 0.75 × VDD ≈ 2.48 V, and the absolute maximum is VDD + 0.3 V ≈ 3.6 V.
- If the source can exceed about 14 V, use R2 = 2k7 or add a 3.3 V clamp across R2.
- Optional noise filter: 100 pF to 1 nF across R2.
- The divider suits push-pull and PNP/sourcing outputs. NPN open-collector outputs need a different interface.
- The firmware configures A/B as `INPUT`, because R2 sets the low level.

## Counting logic

The idle state is **A = B = 0**. One pulse is a full cycle that starts and ends in the idle state:

| Direction | Sequence | Count |
|---|---|---|
| Up | A↑ B↑ A↓ B↓ | +1 |
| Down | B↑ A↑ B↓ A↓ | −1 |

- Both edges of both channels are decoded in an interrupt, with a 16-entry transition table.
- A cycle is counted only when its net edge count is exactly +4 or −4.
- Direction reversal or bounce mid-cycle gives a net of 0, so nothing is counted.
- An invalid transition (both channels changed between interrupts) increments the error counter and discards the current cycle.
- The ESP32-C3 has no PCNT peripheral, so decoding is done in software. It handles a few tens of kHz. At higher rates the error counter starts to increase.

## Display

- Header `PULSES`, with `E<n>` in the top-right corner when errors have occurred.
- The pulse count is right-aligned in the largest text size that fits.
- The display uses the Adafruit SSD1306 driver in 128×64 mode with offset `X_OFFSET 28` and `Y_OFFSET 24`. If the image sits too low on another batch of this board, change `Y_OFFSET` to 12.

## Serial output

115200 baud over the native USB port. A line is printed on every change:

```
pulses=12 edges=48 errors=0
```

## Build and flash

Requires [PlatformIO](https://platformio.org/).

```sh
pio run -t upload
pio device monitor
```

If the board does not show up as a COM port, hold BOOT, press RST and release BOOT to enter download mode.
