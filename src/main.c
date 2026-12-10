#include "ch32fun.h"

#if FUNCONF_SYSTICK_USE_HCLK != 1
#error WS2812B Driver Requires FUNCONF_SYSTICK_USE_HCLK
#endif

// CH32V006-safe WS2812B bit-bang driver (GPIO_CFGLR_OUT_PP is valid on the V006).
static void ws2812_send(GPIO_TypeDef *port, int pin, uint8_t *data,
                        int len_in_bytes) {
  int port_id = (((intptr_t)port - (intptr_t)GPIOA) >> 10);
  RCC->APB2PCENR |= (RCC_APB2Periph_GPIOA << port_id);

  int poffset = pin * 4;
  port->CFGLR =
      (port->CFGLR & (~(0xf << poffset))) | (GPIO_CFGLR_OUT_PP << poffset);

  int maskon = 1 << pin;
  int maskoff = 1 << (16 + pin);
  port->BSHR = maskoff;

  uint8_t *end = data + len_in_bytes;
  while (data != end) {
    uint8_t byte = *data++;
    for (int i = 0; i < 8; i++) {
      if (byte & 0x80) {
        port->BSHR = maskon;
        DelaySysTick(25);
        port->BSHR = maskoff;
        DelaySysTick(1);
      } else {
        __disable_irq();
        port->BSHR = maskon;
        asm volatile("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop");
        port->BSHR = maskoff;
        __enable_irq();
        DelaySysTick(15);
      }
      byte <<= 1;
    }
  }
  port->BSHR = maskoff;
}

// ---------------- configuration ----------------
#define OUT_N          58                     // outer star: LEDs 0..57
#define IN_N           26                     // inner star: LEDs 58..83
#define NUM_LEDS       (OUT_N + IN_N)
#define NUM_PATTERNS   10
#define NUM_VARIANTS   5
#define NUM_EFFECTS    (NUM_PATTERNS * NUM_VARIANTS) // 50
#define LED_PORT       GPIOA
#define LED_PIN        1                      // PA1
#define BRIGHTNESS     255                    // 0..255
#define EFFECT_SECONDS 5                      // change effect every 5 seconds
#define RANDOM_ORDER   0                      // 0 = step through distinct patterns, 1 = random
#define INNER_REVERSE  0                      // set to 1 if the inner strip runs the other way round
#define LOCK_EFFECT    -1                     // set to 0..49 to lock one effect for testing
// -----------------------------------------------

static uint8_t  px[NUM_LEDS * 3];             // working frame, order G R B
static uint8_t  outbuf[NUM_LEDS * 3];
static uint32_t t = 0;
static uint16_t rng = 0xACE1;
static uint8_t  effect = 0;

static const uint8_t HUE5[5] = { 0, 85, 170, 42, 212 }; // red, green, blue, gold, magenta

static uint8_t rnd(void) {
  rng ^= rng << 7;
  rng ^= rng >> 9;
  rng ^= rng << 8;
  return rng & 0xFF;
}

static int segN(int s) { return s ? IN_N : OUT_N; }

// ring s (0 = outer, 1 = inner), position k (wraps) -> chain index
static int ledof(int s, int k) {
  int n = segN(s);
  k %= n;
  if (k < 0) k += n;
  if (s) {
    if (INNER_REVERSE) k = n - 1 - k;
    return OUT_N + k;
  }
  return k;
}

static void setpx(int i, uint8_t r, uint8_t g, uint8_t b) {
  if (i < 0 || i >= NUM_LEDS) return;
  px[i * 3] = g;
  px[i * 3 + 1] = r;
  px[i * 3 + 2] = b;
}

static void wheel(uint8_t h, uint8_t *r, uint8_t *g, uint8_t *b) {
  if (h < 85) {
    *r = 255 - h * 3; *g = h * 3; *b = 0;
  } else if (h < 170) {
    h -= 85; *r = 0; *g = 255 - h * 3; *b = h * 3;
  } else {
    h -= 170; *r = h * 3; *g = 0; *b = 255 - h * 3;
  }
}

static void put(int i, uint8_t h, uint8_t v) {
  uint8_t r, g, b;
  wheel(h, &r, &g, &b);
  setpx(i, (r * v) >> 8, (g * v) >> 8, (b * v) >> 8);
}

static uint8_t tri(uint8_t p) {
  return (p < 128) ? (p << 1) : ((255 - p) << 1);
}

static void fade(uint8_t k) {
  for (int j = 0; j < NUM_LEDS * 3; j++) px[j] = (px[j] * k) >> 8;
}

static void render(uint8_t e) {
  uint8_t pat = e % NUM_PATTERNS; // cycle through all 10 distinct patterns first
  uint8_t v   = e / NUM_PATTERNS; // 5 variants per pattern (0..4)
  int i, s, k;

  switch (pat) {

  case 0: { // DUAL-RING COMETS: dark background, segmented outer vs inner comet tails
    static const uint8_t co[5]  = { 1, 2, 3, 5, 2 };
    static const uint8_t ci[5]  = { 1, 1, 2, 3, 2 };
    static const uint8_t cho[5] = { 85, 0, 42, 170, 0 };   // outer: green, red, gold, blue, rainbow
    static const uint8_t chi[5] = { 170, 140, 212, 30, 0 }; // inner: blue, cyan, magenta, orange, rainbow
    fade(180);
    for (int j = 0; j < co[v]; j++) {
      int pos = (t + j * (OUT_N / co[v])) % OUT_N;
      put(ledof(0, pos), (v == 4) ? (uint8_t)(t * 2 + j * 90) : cho[v], 255);
    }
    for (int j = 0; j < ci[v]; j++) {
      int pos = (j * (IN_N / ci[v])) - (int)(t >> 1);
      put(ledof(1, pos), (v == 4) ? (uint8_t)(t * 2 + 128 + j * 90) : chi[v], 255);
    }
    break; }

  case 1: // STARLIGHT TWINKLE: dark star with crisp random pops
    fade(222);
    if ((t & 1) == 0) {
      for (int p = 0; p < 2; p++) {
        int idx = rnd() % NUM_LEDS;
        switch (v) {
        case 0: setpx(idx, 255, 230, 170); break; // warm white
        case 1: setpx(idx, 140, 220, 255); break; // ice blue
        case 2: put(idx, rnd(), 255); break;      // rainbow confetti
        case 3: if (rnd() & 1) setpx(idx, 255, 20, 0); else setpx(idx, 0, 255, 40); break;
        default: if (rnd() & 1) setpx(idx, 255, 0, 200); else setpx(idx, 0, 230, 255); break;
        }
      }
    }
    break;

  case 2: { // RADIAL SHOCKWAVE: inner ring pulses, then outer ring fires (segmented colours)
    static const uint8_t pho[5] = { 85, 0, 212, 42, 0 };    // outer: green, red, magenta, gold
    static const uint8_t phi[5] = { 170, 42, 128, 170, 0 }; // inner: blue, gold, cyan, blue
    for (s = 0; s < 2; s++) {
      uint8_t w = tri((uint8_t)(t * 5 - (s ? 0 : 80)));
      w = (w * w) >> 8;
      w = (w * w) >> 8;
      uint8_t h = (v == 4) ? (uint8_t)(t + s * 85) : (s ? phi[v] : pho[v]);
      for (k = 0; k < segN(s); k++) put(ledof(s, k), h, w);
    }
    break; }

  case 3: { // THEATER MARQUEE: crisp spaced bulbs marching with dark gaps
    int mod = (v == 3) ? 4 : 3;
    int spd = (v == 3) ? (int)(t >> 1) : (int)(t >> 2);
    for (i = 0; i < NUM_LEDS; i++) {
      if (((i + spd) % mod) == 0) {
        switch (v) {
        case 0: setpx(i, 255, 200, 110); break; // warm marquee
        case 1: if ((i / 3) & 1) setpx(i, 255, 0, 0); else setpx(i, 0, 255, 0); break;
        case 2: setpx(i, 40, 170, 255); break;
        case 3: setpx(i, 255, 160, 0); break;
        default: put(i, (uint8_t)(i * 6 + t), 255); break;
        }
      } else {
        setpx(i, 0, 0, 0);
      }
    }
    break; }

  case 4: { // WIPE FILL & DRAIN: fills 0..83, then wipes back to black (segmented outer/inner hues)
    static const uint8_t h_out[5] = { 85, 0, 170, 42, 0 };
    static const uint8_t h_in[5]  = { 170, 42, 212, 128, 0 };
    int p = t % (2 * NUM_LEDS);
    for (i = 0; i < NUM_LEDS; i++) {
      int on = (p < NUM_LEDS) ? (i <= p) : (i > p - NUM_LEDS);
      if (on) {
        uint8_t h = (v == 4) ? (uint8_t)(i * 3) : ((i < OUT_N) ? h_out[v] : h_in[v]);
        put(i, h, 255);
      } else {
        setpx(i, 0, 0, 0);
      }
    }
    break; }

  case 5: // CRACKLING FIRE: organic randomized flicker along the strip
    for (i = 0; i < NUM_LEDS; i++) {
      uint8_t wv = tri((uint8_t)(i * 11 - (int)t * 5));
      uint8_t hh = ((60 + rnd() % 185) * ((wv >> 1) + 128)) >> 8;
      switch (v) {
      case 0: setpx(i, hh, hh >> 2, 0); break;        // classic fire
      case 1: setpx(i, hh >> 3, hh >> 2, hh); break;  // blue gas flame
      case 2: setpx(i, hh >> 3, hh, 0); break;        // emerald flame
      case 3: setpx(i, hh, hh >> 1, 0); break;        // golden torch
      default: setpx(i, hh >> 1, 0, hh); break;       // purple plasma
      }
    }
    break;

  case 6: { // SATURATED RAINBOW FLOW: rich full-colour bands
    static const uint8_t mult[5] = { 1, 2, 4, 2, 2 };
    int step = (256 * mult[v]) / NUM_LEDS;
    for (s = 0; s < 2; s++) {
      int dr = (v == 3) ? -4 : (v == 4 && s ? -3 : 3);
      for (k = 0; k < segN(s); k++) {
        int idx = ledof(s, k);
        put(idx, (uint8_t)(idx * step + (int)t * dr), 255);
      }
    }
    break; }

  case 7: { // BOUNCING PING-PONG: fast comet bouncing end-to-end across all 84 LEDs
    fade(195);
    int period = 2 * (NUM_LEDS - 1);
    int p = (t * 2) % period;
    int pos = (p < NUM_LEDS) ? p : period - p;
    put(pos, (v == 4) ? (uint8_t)(t * 2) : HUE5[v], 255);
    break; }

  case 8: { // SEGMENTED DUAL-STAR: outer and small inner star hold separate contrasting colours
    // [variant][0 = outer, 1 = inner][R, G, B]
    static const uint8_t SEG[5][2][3] = {
      {{  0, 255,   0}, {  0,   0, 255}}, // v0: outer green,  small star blue
      {{255,   0,   0}, {255, 170,   0}}, // v1: outer red,    small star gold
      {{  0, 220, 255}, {255,   0, 180}}, // v2: outer cyan,   small star magenta
      {{  0,  80, 255}, {255, 220, 160}}, // v3: outer blue,   small star warm white
      {{160,   0, 255}, { 60, 255,  40}}, // v4: outer purple, small star lime green
    };
    for (s = 0; s < 2; s++) {
      const uint8_t *c = SEG[v][s];
      int dr = s ? -2 : 2;
      for (k = 0; k < segN(s); k++) {
        uint8_t w = tri((uint8_t)((k * 256) / segN(s) + dr * (int)t));
        uint8_t br = (uint8_t)(145 + ((w * 110) >> 8)); // keeps ring always brightly visible (145..255)
        setpx(ledof(s, k), (c[0] * br) >> 8, (c[1] * br) >> 8, (c[2] * br) >> 8);
      }
    }
    break; }

  case 9: // CRISP MARCHING STRIPES: sharp 4-LED blocks, opposite ring spin
    for (s = 0; s < 2; s++) {
      int dr = s ? -1 : 1;
      int spd = (v == 4) ? (int)(t >> 1) : (int)(t >> 2);
      for (k = 0; k < segN(s); k++) {
        int blk = ((k + dr * spd) & 4) != 0;
        int idx = ledof(s, k);
        switch (v) {
        case 0: if (blk) setpx(idx, 255, 0, 0); else setpx(idx, 255, 255, 255); break; // candy cane
        case 1: if (blk) setpx(idx, 0, 50, 255); else setpx(idx, 180, 230, 255); break;
        case 2: if (blk) setpx(idx, 255, 160, 0); else setpx(idx, 0, 0, 0); break;    // gold spokes
        case 3: if (blk) setpx(idx, 255, 0, 150); else setpx(idx, 70, 255, 0); break;  // neon stripes
        default: if (blk) setpx(idx, 0, 220, 255); else setpx(idx, 0, 0, 0); break;   // fast cyan spokes
        }
      }
    }
    break;
  }
}

static void send_frame(void) {
  for (int j = 0; j < NUM_LEDS * 3; j++)
    outbuf[j] = (BRIGHTNESS >= 255) ? px[j] : (uint8_t)((px[j] * BRIGHTNESS) >> 8);
  ws2812_send(LED_PORT, LED_PIN, outbuf, NUM_LEDS * 3);
}

static void new_scene(void) {
  if (LOCK_EFFECT >= 0) {
    effect = LOCK_EFFECT % NUM_EFFECTS;
  } else if (RANDOM_ORDER) {
    uint8_t n;
    do { n = rnd() % NUM_EFFECTS; } while (n == effect);
    effect = n;
  } else {
    effect = (effect + 1) % NUM_EFFECTS;
  }
  for (int j = 0; j < NUM_LEDS * 3; j++) px[j] = 0;
}

int main() {
  SystemInit();
  funGpioInitAll();
  Delay_Ms(100);

  rng ^= (uint16_t)SysTick->CNT;
  if (rng == 0) rng = 0xACE1;

  if (RANDOM_ORDER) {
    effect = rnd() % NUM_EFFECTS;
  } else {
    effect = NUM_EFFECTS - 1; // first new_scene() starts at effect 0
  }
  new_scene();
  uint32_t last_change = funSysTick32();
  const uint32_t interval_ticks = (uint32_t)Ticks_from_Ms((uint32_t)EFFECT_SECONDS * 1000UL);

  while (1) {
    t++;
    if (LOCK_EFFECT < 0 && (uint32_t)(funSysTick32() - last_change) >= interval_ticks) {
      new_scene();
      last_change = funSysTick32();
    }
    render(effect);
    send_frame();
    Delay_Ms(15);
  }
}
