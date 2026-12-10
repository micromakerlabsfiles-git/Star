# Troubleshooting

Use this guide when building, flashing, or debugging the WS2812B LED star on Windows with PlatformIO and `minichlink`.

---

## Toolchain, Programmer, and Build Issues

| Symptom | Cause | Fix |
| :--- | :--- | :--- |
| **Firmware flashes without errors, but the board behaves weirdly or does nothing** | Firmware was compiled for the wrong MCU family (for example, building for CH32V006 when the plugged-in board is actually a CH32V003, or vice versa). | Always compare the `Processing <board>` line in PlatformIO's build output with the `Detected CH32V00x` line from `minichlink`. Make sure `board = ...` in `platformio.ini` matches the actual silicon on your board. |
| **PlatformIO upload crashes with a Windows access-violation error** | Without `upload_protocol = minichlink`, PlatformIO falls back to OpenOCD, which crashes on Windows in this setup. | Add `upload_protocol = minichlink` under `[env:genericCH32V006F8P7]` in `platformio.ini`. |
| **`minichlink` reports `"found programmer in ARM mode, but couldn't open it"`** | The WCH-LinkE is currently in ARM mode (it enumerates as `CMSIS-DAP` in Device Manager). | Switch the WCH-LinkE to **RISC-V mode** (using WCH-LinkUtility or the mode switch button/procedure on the programmer) before running `pio run -t upload`. |
| **WCH-LinkE is in RISC-V mode, but `minichlink` still cannot open the USB device on Windows** | Windows does not have the WinUSB driver bound to the LinkE debug interface. | Run **Zadig**, locate the WCH-LinkE debug interface, and install the **WinUSB** driver on it. |
| **Build fails with `#error WS2812B Driver Requires FUNCONF_SYSTICK_USE_HCLK`** | `ws2812b_simple.h` depends on the SysTick counter running at `HCLK` (48 MHz), which is disabled by default unless enabled in `funconfig.h`. | Ensure `src/funconfig.h` contains `#define FUNCONF_SYSTICK_USE_HCLK 1`. |
| **Build fails or rejects board name `genericCH32V006F8P6`** | `genericCH32V006F8P6` is an outdated board identifier in the `platform-ch32v` definition. | Use `board = genericCH32V006F8P7` in `platformio.ini`. |
| **LEDs are still lit after flashing, so it looks like the new firmware is working even when it isn't** | WS2812B LEDs latch their last received colour internally and stay lit until new valid data arrives or 5 V power is removed. | Power-cycle the 5 V LED supply (or flash a known blink/clear test) before assuming a lit strip proves your new firmware is running. |

---

## LED Strip Hardware & Signal Issues

| Symptom | Cause | Fix |
| :--- | :--- | :--- |
| **Dark strip (no LEDs light up)** | Missing 5 V power, missing common `GND` between the 5 V PSU and MCU, wrong data pin, data connected to `DOUT` instead of `DIN`, or `ws2812b_simple.h` timing/3.3 V logic threshold not accepted by the strip. | 1. Verify 5 V across the strip and a shared `GND` with the CH32V006.<br>2. Confirm `PA1` goes to `DIN` (following the arrows on the strip).<br>3. Check if a **74AHCT125** 3.3 V → 5 V level shifter is needed.<br>4. Note that `ws2812b_simple.h` timing on the CH32V006 is **unverified** (written for CH32V003). |
| **Flickering, random flashes, or erratic colours** | Missing common ground, marginal 3.3 V logic high on a 5 V strip (WS2812B typically needs ~3.5 V), or bit-bang timing mismatch. | Add a solid `GND` wire between the 5 V supply and MCU, and buffer `PA1` through a **74AHCT125** powered at 5 V. Remember that `ws2812b_simple.h` cycle-counted timing on the CH32V006 is unproven. |
| **Wrong colours (for example, red and green swapped)** | Byte order mismatch (RGB vs. GRB), or corrupted data pulses from voltage-level/timing glitches. | `setpx()` in `src/main.c` writes `G, R, B` (`px[i * 3] = g; px[i * 3 + 1] = r; px[i * 3 + 2] = b;`). If your strip expects a different byte order, swap the indices in `setpx()`. If colours shift randomly, see the flicker fixes above. |
| **Far end of the star is dim, warm/pinkish, or drops out** | Voltage drop across ~140 cm of narrow copper traces and solder joints (~84 LEDs). | Inject **5 V and `GND` at both ends** of the star strip (and keep `bright` capped at `128/255` as configured in `send_frame()`). |
