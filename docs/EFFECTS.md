# Effects Reference (0–49)

`src/main.c` implements **50 continuously moving effects**, arranged as **10 base patterns (`base = e / 5`) × 5 variants (`v = e % 5`)**.

Most patterns use the `HUE[5]` palette (`0` = Red, `85` = Green, `170` = Blue, `42` = Gold) for variants `0..3` and a colour-cycling/rainbow mode for variant `4`. Three patterns (`Rainbow Flow`, `Flowing Flame`, and `Sharp Ripples`) define custom parameters or RGB palettes across all five variants.

---

## All 50 Effects

| # | Pattern | Variant | Description |
| :---: | :--- | :--- | :--- |
| **0** | Travelling Wave | Red | Smooth squared triangle wave (`tri(i * step - t * 3)`) scrolling in red (`HUE[0] = 0`). |
| **1** | Travelling Wave | Green | Smooth squared triangle wave scrolling in green (`HUE[1] = 85`). |
| **2** | Travelling Wave | Blue | Smooth squared triangle wave scrolling in blue (`HUE[2] = 170`). |
| **3** | Travelling Wave | Gold | Smooth squared triangle wave scrolling in gold (`HUE[3] = 42`). |
| **4** | Travelling Wave | Rainbow | Smooth squared triangle wave with a drifting rainbow hue (`(t >> 1) + i`). |
| **5** | Rainbow Flow | 1 Wrap (Forward) | Full 360° rainbow stretched once across the strip, scrolling forward (`sp = 1`). |
| **6** | Rainbow Flow | 2 Wraps (Forward) | Two rainbow cycles across the strip, scrolling forward (`sp = 1`). |
| **7** | Rainbow Flow | 3 Wraps (Forward) | Three rainbow cycles across the strip, scrolling forward (`sp = 1`). |
| **8** | Rainbow Flow | 1 Wrap (Reversed) | Single rainbow cycle scrolling in the reverse direction (`i * step - t * 1`). |
| **9** | Rainbow Flow | 1 Wrap (Fast) | Single rainbow cycle scrolling forward at 4× speed (`sp = 4`). |
| **10** | Chase Dot | Red | Single red pixel moving along the strip with a fading trail (`fade(200)`). |
| **11** | Chase Dot | Green | Single green pixel moving along the strip with a fading trail. |
| **12** | Chase Dot | Blue | Single blue pixel moving along the strip with a fading trail. |
| **13** | Chase Dot | Gold | Single gold pixel moving along the strip with a fading trail. |
| **14** | Chase Dot | Colour-Cycling | Single pixel cycling through the colour wheel (`hue = t`) with a fading trail. |
| **15** | Theater Chase | Red | Every 3rd LED lit in red, stepping along the strip (`(i + (t >> 2)) % 3 == 0`). |
| **16** | Theater Chase | Green | Every 3rd LED lit in green, stepping along the strip. |
| **17** | Theater Chase | Blue | Every 3rd LED lit in blue, stepping along the strip. |
| **18** | Theater Chase | Gold | Every 3rd LED lit in gold, stepping along the strip. |
| **19** | Theater Chase | Rainbow | Every 3rd LED lit with a position-based rainbow hue (`i * 3`), stepping along the strip. |
| **20** | Bouncing Comet | Red | Red comet head bouncing back and forth end-to-end with a fading tail (`fade(180)`). |
| **21** | Bouncing Comet | Green | Green comet head bouncing back and forth with a fading tail. |
| **22** | Bouncing Comet | Blue | Blue comet head bouncing back and forth with a fading tail. |
| **23** | Bouncing Comet | Gold | Gold comet head bouncing back and forth with a fading tail. |
| **24** | Bouncing Comet | Colour-Cycling | Comet head cycling hue over time (`t >> 1`), bouncing back and forth with a fading tail. |
| **25** | Wipe | Red | Fills the strip LED by LED in red, then clears it LED by LED. |
| **26** | Wipe | Green | Fills the strip LED by LED in green, then clears it LED by LED. |
| **27** | Wipe | Blue | Fills the strip LED by LED in blue, then clears it LED by LED. |
| **28** | Wipe | Gold | Fills the strip LED by LED in gold, then clears it LED by LED. |
| **29** | Wipe | Rainbow | Fills the strip LED by LED with a rainbow gradient (`i * 3`), then clears it LED by LED. |
| **30** | Two-Colour Bands | Red & Green | Scrolling 6-LED alternating blocks of red (`0`) and green (`85`). |
| **31** | Two-Colour Bands | Green & Blue | Scrolling 6-LED alternating blocks of green (`85`) and blue (`170`). |
| **32** | Two-Colour Bands | Blue & Red | Scrolling 6-LED alternating blocks of blue (`170`) and red (`255`). |
| **33** | Two-Colour Bands | Gold & Cyan-Green | Scrolling 6-LED alternating blocks of gold (`42`) and cyan-green (`127`). |
| **34** | Two-Colour Bands | Complementary Drift | Scrolling 6-LED alternating blocks using a drifting hue (`t >> 1`) and its +128 complement. |
| **35** | Three Comets | Red | Three evenly spaced red comets (`NUM_LEDS / 3` apart) orbiting with fading tails (`fade(190)`). |
| **36** | Three Comets | Green | Three evenly spaced green comets orbiting with fading tails. |
| **37** | Three Comets | Blue | Three evenly spaced blue comets orbiting with fading tails. |
| **38** | Three Comets | Gold | Three evenly spaced gold comets orbiting with fading tails. |
| **39** | Three Comets | Tri-Hue Cycling | Three comets 120° apart in hue (`t + k * 85`), shifting colours as they orbit. |
| **40** | Flowing Flame | Fire (Red-Orange) | Flowing flicker (`tri(i * 6 - t * 4)` + `rnd()`) rendered in warm fire tones (`r=hh, g=hh>>2, b=0`). |
| **41** | Flowing Flame | Blue Flame | Flowing flicker rendered in cool blue tones (`r=hh>>3, g=hh>>2, b=hh`). |
| **42** | Flowing Flame | Green Flame | Flowing flicker rendered in green tones (`r=hh>>3, g=hh, b=0`). |
| **43** | Flowing Flame | Gold Flame | Flowing flicker rendered in gold/amber tones (`r=hh, g=hh>>1, b=0`). |
| **44** | Flowing Flame | Purple Flame | Flowing flicker rendered in purple/violet tones (`r=hh>>1, g=0, b=hh`). |
| **45** | Sharp Ripples | 1 Wave (Forward) | 1 sharp pulse (`tri()` raised to the 4th power) scrolling forward with drifting hue (`(t >> 2) + i`). |
| **46** | Sharp Ripples | 2 Waves (Forward) | 2 sharp pulses scrolling forward with drifting hue. |
| **47** | Sharp Ripples | 3 Waves (Forward) | 3 sharp pulses scrolling forward with drifting hue. |
| **48** | Sharp Ripples | 1 Wave (Reversed) | 1 sharp pulse scrolling in reverse with drifting hue. |
| **49** | Sharp Ripples | 1 Wave (Fast) | 1 sharp pulse scrolling forward at double speed (`sp = 8`) with drifting hue. |

---

## How to Add an Effect

Because `render()` splits every effect index into 5 variants (`base = e / 5`, `v = e % 5`), the cleanest way to extend the list is to add a new **5-variant pattern** (`case 10:`):

1. **Update `NUM_EFFECTS`** in `src/main.c`:

   ```c
   #define NUM_EFFECTS 55      // 11 moving patterns x 5 variants
   ```

2. **Add `case 10:` inside `render()`** in `src/main.c`. Use `v` (`0..4`) to select the 4 fixed palette hues `HUE[v]` plus a rainbow/special mode for `v == 4`:

   ```c
   case 10: { // 50-54 SPARKLE: random twinkles on a fading background
       fade(210);
       int pos = rnd() % NUM_LEDS;
       put(pos, (v == 4) ? rnd() : HUE[v], 255);
       break; }
   ```

3. **Keep the animation non-blocking:** Never call `Delay_Ms()` inside `render()`. Use the frame counter `t` (which increments every ~20 ms) for all motion and speed control so the rotary encoder stays responsive.

4. **Rebuild and upload** in PowerShell:

   ```powershell
   pio run -t upload
   ```
