# pulse_counter

Single-channel pulse counter for the **ESP32-C3 SuperMini with built-in 0.42" OLED**. Rising edges on a 12 V signal are counted, and the count is shown on the display.

## Hardware

| Item | Details |
|---|---|
| Board | ESP32-C3 SuperMini with 0.42" OLED (ESP32-C3FH4, 4 MB flash, USB-C, purple PCB) |
| Display | SSD1306, I²C address `0x3C`, 72×40 visible area |
| Input | GPIO3 (pin labelled `3`) |
| Button | BOOT (GPIO9): short click resets the counter, long press toggles LED blink |
| LED | Onboard blue LED (GPIO8, active low) |
| Reserved | GPIO5/6 (OLED I²C), GPIO2 (strapping) |

The silkscreen numbers on this board are the GPIO numbers.

### 12 V input divider

The ESP32-C3 inputs are 3.3 V only. Use a divider on the input:

```
12 V signal ──[R1 10k]──┬── GPIO3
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
- The firmware enables the internal pull-down (about 45 kΩ) on GPIO3, so an unconnected input reads low and does not count noise. In parallel with R2 it gives an effective R2 of about 3.07 kΩ: 12 V gives 2.82 V and 11 V gives 2.59 V on the pin, both above VIH.

## Counting logic

- One pulse is one rising edge on GPIO3, counted in an interrupt.
- The count only goes up.
- There is no software debounce. A bouncing source, such as a relay or mechanical contact, needs an RC filter across R2.

## Button and LED

| Action on BOOT | Result |
|---|---|
| Short click (< 1 s) | Reset the counter to 0. |
| Long press (≥ 1 s) | Toggle LED blink on pulse. Default is off. |

- With LED blink enabled, the onboard LED flashes for 5 ms on each new pulse. A one-shot `esp_timer` turns it off, so the flash length does not depend on display updates.
- At high pulse rates the flashes merge, and the LED looks constantly on.
- The LED state is not saved. It is off after every restart.

## Display

- Header `PULSES`.
- The pulse count is right-aligned in the largest text size that fits.
- The display uses the Adafruit SSD1306 driver in 128×64 mode with offset `X_OFFSET 28` and `Y_OFFSET 24`. If the image sits too low on another batch of this board, change `Y_OFFSET` to 12.

## Serial output

115200 baud over the native USB port. A line is printed on every change:

```
pulses=12
[BUTTON] LED blink on
[BUTTON] Counter reset
```

## Build and flash

Requires [PlatformIO](https://platformio.org/).

```sh
pio run -t upload
pio device monitor
```

If the board does not show up as a COM port, hold BOOT, press RST and release BOOT to enter download mode.
