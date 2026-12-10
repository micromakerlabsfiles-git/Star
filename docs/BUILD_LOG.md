# Build Log: From First Blink to a 50-Effect CH32V006 WS2812B Star

*A first-person bring-up log written as a starting point for a Hackaday.io or forum post.*

---

## 1. Starting Simple: Blinking an LED on `PC0`

Before touching addressable LEDs or rotary encoders, I wanted to prove the Windows PlatformIO toolchain and my WCH-LinkE programmer could build and flash a bare-metal `ch32v003fun` project. The goal was as minimal as it gets: blink the onboard LED on `PC0`.

Getting the first upload to go through on Windows took a few tries, and almost every roadblock turned out to be configuration rather than broken hardware:

- **OpenOCD crash:** Without `upload_protocol = minichlink` in `platformio.ini`, PlatformIO defaulted to OpenOCD, which immediately crashed with a Windows access-violation error. Switching to `minichlink` solved that.
- **Wrong programmer mode:** My WCH-LinkE was sitting in ARM mode (showing up as `CMSIS-DAP`), so `minichlink` refused to talk to it with `"found programmer in ARM mode, but couldn't open it"`. Switching the LinkE into RISC-V mode got it recognized.
- **Windows USB driver:** `minichlink` still needed the **WinUSB** driver bound to the LinkE debug interface via **Zadig** before Windows would let it open the device.
- **Outdated board ID:** I also learned that `genericCH32V006F8P6` is outdated in `platform-ch32v` and had to switch to `genericCH32V006F8P7`.

---

## 2. The Chip Mix-Up

Once the blink sketch compiled and flashed cleanly, I hit a classic embedded trap: **the flash succeeded, but the board didn't behave right**.

It turned out I had mistaken a CH32V003 board for a CH32V006. Because the programmer still writes bytes to flash without complaining loudly enough to stop you, it took comparing two lines in the console output to spot the mistake:

- The **`Processing <board>`** line from PlatformIO (what I *compiled* for)
- The **`Detected CH32V00x`** line from `minichlink` (what was *actually plugged in*)

Lesson learned: always read both lines on every upload.

---

## 3. Getting WS2812B LEDs Talking

Next came driving WS2812B LEDs using `ws2812b_simple.h` from `ch32v003fun`.

The very first compile failed immediately with:

```text
#error WS2812B Driver Requires FUNCONF_SYSTICK_USE_HCLK
```

Adding `#define FUNCONF_SYSTICK_USE_HCLK 1` to `src/funconfig.h` (alongside `FUNCONF_USE_HSI 1` and `FUNCONF_USE_PLL 1` for the 48 MHz clock) fixed the build.

Then I ran into a subtle hardware gotcha: **WS2812B LEDs remember their last colour**. If a strip was already lit from an earlier test and you flash broken firmware, the LEDs stay lit in whatever state they were last sent. Seeing a lit strip made me think new firmware was running when the MCU wasn't actually updating the strip at all. Power-cycling the 5 V rail between tests (or explicitly clearing the strip first) became part of my routine.

---

## 4. Prototyping the UI on a CH32V003 (SH1106 OLED + Rotary Encoder)

Before committing to the final star firmware, I prototyped the user interface on a CH32V003 board by wiring up an **SH1106 OLED** display and a **rotary encoder**. That setup made it easy to test debouncing, direction detection on `CLK`/`DT`, and distinguishing a short button tap from a long press while seeing immediate feedback on screen.

---

## 5. Moving to the 50-Effect LED Star (CH32V006F8P7)

With the LED driver and encoder logic worked out, I built the physical star and moved the firmware over to the **CH32V006F8P7** (48 MHz, 8 KB RAM, 62 KB flash):

- **The star frame:** I cut and joined a WS2812B strip into a star shape with **~9 cm outer sides** and **~5 cm inner sides**, coming out to **roughly 140 cm** of strip and **about 84 LEDs** (`NUM_LEDS = 84` in `src/main.c`).
- **Power & signal sanity:** Because ~84 LEDs over ~140 cm will sag in voltage and draw substantial current, the strip gets its own separate 5 V supply (with a shared ground back to the MCU), power injection at both ends of the star, and a **128 / 255 (50%) brightness cap** in `send_frame()`.
- **The 50-effect engine:** I wrote a compact integer-math renderer (`src/main.c`) with **10 continuously moving base patterns × 5 variants** (50 effects total)—covering travelling waves, multi-wrap rainbows, fade-tail chase dots, theater chase, bouncing comets, wipes, scrolling two-colour bands, three orbiting comets, xorshift-flickering flames, and sharp ripples.
- **Simple one-knob controls:** Turning the encoder steps through effects `0–49`, a short press cycles brightness (`16/255` to `128/255`), and holding the button for ~0.6 s toggles auto-play.

### What Still Needs Verification on This Board

A couple of pieces in the current `CH32V006F8P7` star build still need hands-on confirmation:

1. **`ws2812b_simple.h` timing on the CH32V006:** The driver is cycle-counted bit-banging written for the CH32V003, so its exact pulse timing on the CH32V006 is not yet proven.
2. **Encoder wiring on this board:** `src/main.c` assumes `CLK` on `PD2`, `DT` on `PD3`, and `SW` on `PC3` with internal pull-ups enabled—that pinout has not yet been verified on the final CH32V006 hardware.
3. **3.3 V data without a level shifter:** `PA1` outputs 3.3 V logic to a 5 V WS2812B strip, so a `74AHCT125` level shifter may be needed if the strip shows glitches.
