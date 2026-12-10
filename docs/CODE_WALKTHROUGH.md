# Code Walkthrough (`src/main.c`)

This guide walks through `src/main.c` (and its companion `src/funconfig.h`) for a beginner-to-intermediate embedded developer. Instead of reading top-to-bottom like a compiler, we follow the program's execution flow from the main loop down into the helper functions.

---

## 1. Main Loop and Timing

Before `main()` runs, `src/funconfig.h` configures the clock and SysTick timer for the `ch32v003fun` framework:

```c
#define FUNCONF_USE_HSI 1
#define FUNCONF_USE_PLL 1
#define FUNCONF_SYSTICK_USE_HCLK 1
```

This enables the internal oscillator (HSI) and PLL to run the core at 48 MHz, and sets SysTick to run from `HCLK`. That last line (`FUNCONF_SYSTICK_USE_HCLK 1`) is mandatory because `ws2812b_simple.h` checks for it at compile time.

At startup, `main()` initializes the chip, enables all GPIO ports, waits 100 ms for voltages to settle, and configures the encoder pins with internal pull-ups:

```c
int main() {
    SystemInit();
    funGpioInitAll();
    Delay_Ms(100);

    funPinMode(ENC_CLK, GPIO_CFGLR_IN_PUPD);  funDigitalWrite(ENC_CLK, FUN_HIGH);
    funPinMode(ENC_DT,  GPIO_CFGLR_IN_PUPD);  funDigitalWrite(ENC_DT,  FUN_HIGH);
    funPinMode(ENC_SW,  GPIO_CFGLR_IN_PUPD);  funDigitalWrite(ENC_SW,  FUN_HIGH);

    uint8_t lastclk = funDigitalRead(ENC_CLK) ? 1 : 0;
    uint32_t ms = 0;
```

Notice how `ch32fun` configures an input pull-up: you set the pin mode to `GPIO_CFGLR_IN_PUPD` (input with pull-up/pull-down) and write `FUN_HIGH` to select the pull-up resistor.

Inside `while (1)`, the loop ticks once per millisecond using `Delay_Ms(1)` and increments `ms`:

```c
    while (1) {
        Delay_Ms(1);
        ms++;
        ...
        // One animation frame every ~20 ms
        if ((ms % 20) == 0) {
            t++;
            if (autoplay && (t % 500) == 0) change_effect(1);
            render(effect);
            send_frame();
        }
    }
```

Every 20 ms (`(ms % 20) == 0`), the firmware increments the frame counter `t`, optionally advances the effect in auto-play mode (every 500 frames, or roughly 10 seconds), renders the new frame into the pixel buffer, and pushes it to the LED strip. That gives roughly **50 frames per second** (`1000 ms / 20 ms = 50`), while still polling the rotary encoder every ~1 ms so turns and button presses feel responsive.

*(Note: Because the encoder debounce, button hold loop, and `WS2812BSimpleSend()` also take time, `ms` is an approximate millisecond counter rather than a hardware-timed wall clock.)*

---

## 2. State Variables

At the top of `src/main.c`, all global state is kept `static` and compact to fit comfortably in the CH32V006's 8 KB of RAM:

```c
static uint8_t  px[NUM_LEDS * 3];    // working frame, order G R B
static uint8_t  outbuf[NUM_LEDS * 3];
static uint32_t t = 0;               // frame counter (~50 per second)
static uint16_t rng = 0xACE1;
static uint8_t  effect = 0, level = 2, autoplay = 0;

static const uint8_t HUE[5] = { 0, 85, 170, 42, 212 };  // red green blue gold magenta
```

- **`px[]` and `outbuf[]`:** With `NUM_LEDS = 84`, each buffer is `84 * 3 = 252` bytes (504 bytes total). Why two buffers? `px[]` holds the **full-brightness animation state**—which fade-and-draw effects rely on from frame to frame—while `outbuf[]` holds the **brightness-scaled copy** sent to the strip. If you scaled `px[]` in place, fading effects would decay too fast or lose colour precision at low brightness.
- **GRB byte order:** WS2812B LEDs expect Green, then Red, then Blue (`G, R, B`), not RGB.
- **`t`:** Unsigned 32-bit frame counter. At 50 fps, `t` won't overflow for years.
- **`rng`:** 16-bit seed (`0xACE1`) for a tiny shift-XOR pseudo-random number generator used by the flame effect.
- **`effect`, `level`, `autoplay`:** Current effect index (`0..49`), brightness step (`1..8`, starting at `2`), and auto-play flag (`0` = off, `1` = on).
- **`HUE[5]`:** Lookup table of 5 byte-sized hue values for `wheel()`.

---

## 3. Helper Functions

### `rnd()` — Fast 16-bit Xorshift PRNG

```c
static uint8_t rnd(void) {
    rng ^= rng << 7; rng ^= rng >> 9; rng ^= rng << 8;
    return rng & 0xFF;
}
```

Instead of pulling in `rand()` from `<stdlib.h>` (which costs flash and RAM), `rnd()` uses a 16-bit xorshift LFSR and returns the low 8 bits (`0..255`). It takes only a few RISC-V instructions and is plenty random for flickering flames.

### `setpx()` — Safe GRB Pixel Write

```c
static void setpx(int i, uint8_t r, uint8_t g, uint8_t b) {
    if (i < 0 || i >= NUM_LEDS) return;
    px[i * 3] = g; px[i * 3 + 1] = r; px[i * 3 + 2] = b;
}
```

`setpx()` protects against out-of-bounds array writes (`if (i < 0 || i >= NUM_LEDS) return;`) and translates human-friendly `(r, g, b)` arguments into the WS2812B's `(g, r, b)` memory order.

### `wheel()` — 8-Bit Colour Wheel and `uint8_t` Wraparound

```c
static void wheel(uint8_t h, uint8_t *r, uint8_t *g, uint8_t *b) {
    if (h < 85)       { *r = 255 - h * 3; *g = h * 3;       *b = 0; }
    else if (h < 170) { h -= 85;  *r = 0;       *g = 255 - h * 3; *b = h * 3; }
    else              { h -= 170; *r = h * 3;   *g = 0;       *b = 255 - h * 3; }
}
```

`wheel()` maps a single byte `h` (`0..255`) around the RGB rainbow:
- `0..84`: Red fades down to Green (`h = 0` is pure red, `h = 85` is pure green).
- `85..169`: Green fades down to Blue (`h = 170` is pure blue).
- `170..255`: Blue fades back up to Red.

**Why `uint8_t` wraparound is so useful for hues:** Because `h` is an unsigned 8-bit integer (`0..255`), adding an offset past `255` naturally wraps back to `0` (`255 + 1 == 0`). When `render()` writes `(uint8_t)((t >> 1) + i)`, the hue glides continuously around the wheel with **zero** bounds-checking or `% 256` operations.

### `put()` — Hue + Brightness Using Integer Maths and `>> 8`

```c
static void put(int i, uint8_t h, uint8_t v) {
    uint8_t r, g, b;
    wheel(h, &r, &g, &b);
    setpx(i, (r * v) >> 8, (g * v) >> 8, (b * v) >> 8);
}
```

`put()` converts a hue `h` and intensity `v` (`0..255`) into a scaled pixel in `px[]`.

**Why integer maths and `>> 8` are used:**
- The CH32V006 has no hardware floating-point unit (FPU). Using `float` (for example `r * (v / 255.0f)`) forces the compiler to link software floating-point emulation routines, eating precious flash out of the 62 KB budget and slowing down loops.
- Multiplying two `uint8_t` values (`0..255`) promotes them to `int` (`0..65025`), and shifting right by 8 bits (`>> 8`) divides by 256 in a single CPU shift instruction.
- Notice one small quirk of `>> 8`: `(255 * 255) >> 8` equals `254` instead of `255`. For LED animations, a 1-step difference at full scale is invisible, and the code stays tiny and fast.

### `tri()` — Triangle Wave

```c
static uint8_t tri(uint8_t p) { return (p < 128) ? (p << 1) : ((255 - p) << 1); }
```

`tri()` turns a sawtooth phase `p` (`0..255`) into a triangle wave that ramps smoothly up from `0` to `254` (for `p = 0..127`) and back down to `0` (for `p = 128..255`). Again, because `p` is a `uint8_t`, any phase arithmetic like `(uint8_t)(i * step - (int)t * 3)` wraps smoothly every 256 counts, repeating the wave forever.

### `fade()` — Frame-Buffer Decay

```c
static void fade(uint8_t k) {
    for (int j = 0; j < NUM_LEDS * 3; j++) px[j] = (px[j] * k) >> 8;
}
```

`fade(k)` multiplies every R, G, and B byte in `px[]` by `k / 256`. Calling `fade(200)` keeps ~78% of each pixel's previous brightness; `fade(180)` keeps ~70%.

---

## 4. `render()` and Pattern/Variant Mapping

`render(uint8_t e)` turns a single effect number `e` (`0..49`) into two indices:

```c
static void render(uint8_t e) {
    uint8_t base = e / 5, v = e % 5;
    int i;
    switch (base) {
```

- `base = e / 5` selects one of **10 patterns** (`0..9`).
- `v = e % 5` selects one of **5 variants** (`0..4`) within that pattern.

For example, effect `23` gives `base = 23 / 5 = 4` (Bouncing Comet) and `v = 23 % 5 = 3` (Gold, `HUE[3]`).

### Full-Redraw vs. Fade-and-Draw Effects

`render()` uses two distinct rendering strategies:

1. **Full-redraw effects** (`case 0, 1, 3, 5, 6, 8, 9`):
   Every frame loops `for (i = 0; i < NUM_LEDS; i++)` and writes a new colour to **every** LED in `px[]` (either a calculated colour or `(0, 0, 0)` to turn an LED off). Previous frames are completely overwritten.
   For example, `case 0` (Travelling Wave) squares the triangle wave `(val * val) >> 8` to give the brightness peaks sharper contrast:

   ```c
   uint8_t val = tri((uint8_t)(i * step - (int)t * 3));
   val = (val * val) >> 8;
   put(i, (v == 4) ? (uint8_t)((t >> 1) + i) : HUE[v], val);
   ```

2. **Fade-and-draw effects** (`case 2, 4, 7`):
   Instead of clearing the strip, these effects keep history in `px[]`. First they dim the whole buffer with `fade(...)`, then they stamp only the new head pixel(s) at full intensity `255`:

   ```c
   case 2: { // 10-14 CHASE DOT with tail
       fade(200);
       put((t >> 1) % NUM_LEDS, (v == 4) ? (uint8_t)t : HUE[v], 255);
       break; }
   ```

   Each frame, older pixels shrink exponentially (`255 -> 199 -> 155 -> 121 ...`), creating a glowing comet tail automatically without tracking tail coordinates.

---

## 5. `send_frame()` and Brightness Scaling

```c
static void send_frame(void) {
    uint16_t bright = level * 16;                // 16..128, max 50%
    for (int j = 0; j < NUM_LEDS * 3; j++) outbuf[j] = (px[j] * bright) >> 8;
    WS2812BSimpleSend(LED_PORT, LED_PIN, outbuf, NUM_LEDS * 3);
}
```

- `level` ranges from `1` to `8`, so `bright` steps from `16` (`16/256`, ~6%) up to `128` (`128/256`, 50%).
- Scaling `px[]` into `outbuf[]` using `>> 8` preserves full-resolution animation state in `px[]`.
- `WS2812BSimpleSend()` bit-bangs `outbuf` out of `PA1` (`GPIOA`, pin `1`). *(Remember: `ws2812b_simple.h` was written for the CH32V003; its cycle-counted timing on the CH32V006 is unverified.)*

---

## 6. Encoder and Button Handling

### Turning the Encoder (Effect Selection)

```c
        // Encoder: falling edge of CLK, DT gives direction
        uint8_t clk = funDigitalRead(ENC_CLK) ? 1 : 0;
        if (lastclk == 1 && clk == 0) {
            Delay_Ms(2);
            if (!funDigitalRead(ENC_CLK)) {
                change_effect(funDigitalRead(ENC_DT) ? 1 : -1);
            }
        }
        lastclk = clk;
```

1. On each 1 ms tick, the code checks if `ENC_CLK` transitioned from high (`1`) to low (`0`) — a falling edge.
2. It waits `2 ms` to let mechanical contact bounce settle, then confirms `ENC_CLK` is still low.
3. Reading `ENC_DT` at that instant determines direction (`1` for next effect, `-1` for previous effect).

### Pressing the Button (Brightness vs. Auto-Play)

```c
        // Button: short = brightness step, long = auto-play toggle
        if (!funDigitalRead(ENC_SW)) {
            Delay_Ms(20);
            if (!funDigitalRead(ENC_SW)) {
                uint16_t held = 20;
                while (!funDigitalRead(ENC_SW) && held < 600) { Delay_Ms(1); held++; }
                if (held >= 600) {
                    autoplay = !autoplay;
                    while (!funDigitalRead(ENC_SW)) {}
                } else {
                    level = (level >= 8) ? 1 : level + 1;
                }
                Delay_Ms(20);
                lastclk = funDigitalRead(ENC_CLK) ? 1 : 0;
            }
        }
```

1. When `ENC_SW` goes low (`0`), a `20 ms` delay debounces the press.
2. A loop counts `held` up to `600 ms` while the button remains pressed.
3. **Long press (`held >= 600`):** toggles `autoplay` and blocks in `while (!funDigitalRead(ENC_SW)) {}` until you release the button so it doesn't re-trigger.
4. **Short press (`held < 600`):** advances `level` from `1..8`, wrapping back to `1`.
5. After another `20 ms` release debounce, `lastclk` is re-sampled so any jitter on `CLK` while pushing the shaft doesn't trigger a false effect change.

---

## 7. `change_effect()`

```c
static void change_effect(int d) {
    effect = (effect + NUM_EFFECTS + d) % NUM_EFFECTS;
    for (int j = 0; j < NUM_LEDS * 3; j++) px[j] = 0;
}
```

Two details make this helper clean and bug-free:

1. **Safe wraparound for negative `d`:** In C, `%` on a negative number (like `(0 - 1) % 50`) gives `-1`, which would index outside the `0..49` effect range. Adding `NUM_EFFECTS` first (`(0 + 50 - 1) % 50 = 49`) guarantees a positive dividend so turning backward from effect `0` wraps cleanly to `49`.
2. **Clearing `px[]`:** Zeroing the working frame buffer ensures leftover trails from a fade-and-draw effect (such as Chase Dot or Comets) don't linger when you switch to a new pattern.
