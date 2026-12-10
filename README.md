# WS2812B LED Star Controller (CH32V006F8P7)

A 50-effect animated two-ring WS2812B LED star controller written in C for the **WCH CH32V006F8P7** RISC-V microcontroller, built with **PlatformIO** and the **ch32v003fun** framework (`ch32fun`).

The star is wired as a single 84-LED chain divided into an **outer star (`OUT_N = 58`, LEDs `0..57`)** and an **inner star (`IN_N = 26`, LEDs `58..83`)**. The firmware automatically cycles through **50 effects (10 distinct animation patterns × 5 variants)** every 5 seconds.

---

## Hardware

| Component | Details |
| :--- | :--- |
| **MCU** | WCH CH32V006F8P7 (32-bit RISC-V, 48 MHz, 8 KB RAM, 62 KB flash) |
| **Programmer** | WCH-LinkE (configured in RISC-V mode, WinUSB driver on Windows) |
| **LED Strip** | WS2812B addressable RGB LEDs, 84 LEDs total (`58` outer + `26` inner, configurable in `src/main.c`) |
| **Star Geometry** | Cut and joined into a two-ring star: ~9 cm outer sides, ~5 cm inner sides (~140 cm total) |
| **Power Supply** | Separate 5 V DC power supply for the LED strip |
| **Level Shifter (optional)** | 74AHCT125 (recommended if 3.3 V MCU data does not reliably drive the 5 V WS2812B strip) |

---

## Wiring

Pin definitions are declared in `src/main.c` under `configuration`:

| MCU Pin | Signal | Code Define | Notes |
| :--- | :--- | :--- | :--- |
| `PA1` | WS2812B Data In (`DIN`) | `LED_PORT` (`GPIOA`), `LED_PIN` (`1`) | 3.3 V data output; may require a 74AHCT125 level shifter for a 5 V strip |
| `GND` | Common Ground | — | Must connect MCU, 5 V PSU, LED strip, and programmer |
| External `5V` | WS2812B `5V` / `VCC` | — | Powered from a separate 5 V supply, **not** from the MCU 3.3 V pin |

*(For flashing via WCH-LinkE, connect `3V3`, `GND`, and `SWDIO` → `PD1`/SWIO with external 5 V / the LED strip disconnected if the programmer cannot detect the chip.)*

---

## Power & Signal Notes

- **Use a separate 5 V supply:** 84 WS2812B LEDs draw far more current than the MCU board's 3.3 V regulator or the WCH-LinkE can supply. Power the strip directly from a dedicated 5 V power supply.
- **Share a common ground:** Connect the `GND` of the 5 V LED supply, the LED strip `GND`, and the CH32V006 board `GND` together so the data signal on `PA1` has a valid reference.
- **Inject power at both ends:** Because the star uses roughly 140 cm of joined strip, feed 5 V and `GND` into **both ends** of the strip to reduce voltage drop and avoid dim or discoloured LEDs at the far end.
- **Brightness setting in firmware:** `BRIGHTNESS` in `src/main.c` is currently set to `255` (full brightness). Lower `#define BRIGHTNESS` (e.g., `96` or `128`) if using a smaller 5 V supply or to reduce heat.
- **3.3 V data vs. 5 V strip:** The CH32V006 outputs 3.3 V logic on `PA1`, whereas 5 V WS2812B chips typically expect a logic-high threshold around 3.5 V (0.7 × VDD). If the strip flickers or stays dark, insert a **74AHCT125** buffer powered at 5 V to shift `PA1` up to 5 V.
- **CH32V006 GPIO fix (`ws2812_send()`):** `ch32v003fun`'s `ws2812b_simple.h` configures the output pin with `(GPIO_Speed_2MHz | GPIO_CNF_OUT_PP)` (`0b0010`), which is a reserved `CFGLR` mode on the CH32V006. `src/main.c` replaces it with a local `ws2812_send()` routine that uses `GPIO_CFGLR_OUT_PP` (`0b0001`).

---

## Configuration (`src/main.c`)

All user-tunable constants live in the configuration block near the top of `src/main.c`:

| Macro | Default | Purpose |
| :--- | :---: | :--- |
| `OUT_N` | `58` | Number of LEDs in the outer star (`0..57`) |
| `IN_N` | `26` | Number of LEDs in the inner star (`58..83`) |
| `LED_PORT` / `LED_PIN` | `GPIOA` / `1` | Data output pin (`PA1`) |
| `BRIGHTNESS` | `255` | Global brightness (`0..255`) |
| `EFFECT_SECONDS` | `5` | Seconds each effect plays before switching |
| `RANDOM_ORDER` | `0` | `0` = step through distinct patterns first (`0..49`), `1` = random |
| `INNER_REVERSE` | `0` | Set to `1` if the inner ring is wired in the opposite direction |
| `LOCK_EFFECT` | `-1` | Set to `0..49` to lock a single effect for testing, or `-1` for random cycling |

---

## Build and Flash (Windows PowerShell)

### Prerequisites

1. **PlatformIO** (CLI `pio` or VS Code PlatformIO extension).
2. **WCH-LinkE in RISC-V mode:** If the programmer shows up as `CMSIS-DAP` (ARM mode), switch it to RISC-V mode using WCH-LinkUtility or the mode button on the adapter.
3. **WinUSB driver via Zadig:** Install the WinUSB driver on the WCH-LinkE debug interface so `minichlink` can open it on Windows.
4. **Configuration check:** `platformio.ini` already specifies `board = genericCH32V006F8P7`, `framework = ch32v003fun`, and `upload_protocol = minichlink`. `src/funconfig.h` defines `FUNCONF_SYSTICK_USE_HCLK 1` as required by the SysTick bit-bang driver.

### Commands

Build the firmware:

```powershell
pio run
```

Build and flash to the CH32V006F8P7 via `minichlink`:

```powershell
pio run -t upload
```

> [!IMPORTANT]
> Always check two lines in the upload output:
> - `Processing genericCH32V006F8P7` (from PlatformIO)
> - `Detected CH32V00x` (from `minichlink`)
>
> Make sure the detected chip matches the target board in `platformio.ini`. Also note that WS2812B LEDs hold their last colour until new data arrives or power is removed—a lit strip does not prove new firmware is running.

---

## Effects Summary (50 Effects = 10 Patterns × 5 Variants)

Each effect index `0..49` maps to `pat = effect % 10` (so sequential playback jumps to a **different animation family every 5 seconds**) and `v = effect / 10` (`0..4` colour/speed variants per pattern):

- **0 — Dual-Ring Comets:** Dark background with opposing comet tails on outer and inner rings (1, 2, 3, or 5 comets, plus rainbow).
- **1 — Starlight Twinkle:** Dark star with crisp random pops (warm white, ice blue, rainbow confetti, red/green, magenta/cyan).
- **2 — Radial Shockwave:** Inner ring pulses then triggers the outer ring, dropping cleanly to dark between beats.
- **3 — Theater Marquee:** Spaced chasing bulbs with dark gaps (warm marquee, red/green, blue, fast gold, rainbow).
- **4 — Wipe Fill & Drain:** Fills all 84 LEDs one by one, then wipes back to black (red, green, blue, gold, rainbow).
- **5 — Crackling Fire:** Randomized flickering flame (classic fire, blue gas, emerald, gold torch, violet plasma).
- **6 — Saturated Rainbow Flow:** Full-saturation rainbow bands (1/2/4 wraps, reversed fast, opposite ring spin).
- **7 — Bouncing Ping-Pong:** Fast comet bouncing end-to-end across all 84 LEDs.
- **8 — Segmented Dual-Star:** Outer star and small inner star hold separate contrasting colours with a gentle opposing shimmer (outer green + small star blue, red + gold, cyan + magenta, blue + warm white, purple + lime).
- **9 — Crisp Marching Stripes:** Sharp 4-LED solid blocks spinning in opposite directions on the two rings (candy cane, blue/ice, gold spokes, neon, fast cyan spokes).

---

## Documentation

- [Troubleshooting](docs/TROUBLESHOOTING.md) — Bring-up lessons and LED hardware fixes
- [Build Log](docs/BUILD_LOG.md) — First-person narrative of bringing up the board and star
- [Code Walkthrough](docs/CODE_WALKTHROUGH.md) — *Written for an earlier single-ring + rotary-encoder version of `src/main.c`*
- [Effects Reference](docs/EFFECTS.md) — *Written for the earlier 50-effect table before the 10-theme × 5-style dual-ring rewrite*

---

## What Is Unverified

- **`ws2812_send()` pulse timing on CH32V006:** The SysTick/NOP timings are adapted from `ws2812b_simple.h` (originally tuned for the CH32V003) and have not yet been verified on CH32V006 hardware with a logic analyzer or oscilloscope.
- **Physical LED counts & ring orientation (`OUT_N`, `IN_N`, `INNER_REVERSE`):** Configured as `58` outer + `26` inner (`84` total) with `INNER_REVERSE = 0`; verify on your assembled star.
- **3.3 V data signal reliability:** Driving a 5 V WS2812B strip directly from `PA1` (3.3 V) without a 74AHCT125 level shifter has not been verified on the final star build.
