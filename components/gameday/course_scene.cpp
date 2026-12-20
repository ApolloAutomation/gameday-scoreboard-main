// Golf's and NASCAR's celebrations: drawn for this project.
#include "course_scene.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif

namespace espn {

namespace {

constexpr uint32_t kLeadMs = 3600, kBirdieMs = 3000, kGolfWinMs = 4000, kPassMs = 3200, kRaceWinMs = 4200;
constexpr uint32_t kStartMs = 4000, kOutMs = 2900, kFlagMs = 2600;
// Outlasts any frame gap short of a resync
constexpr uint32_t kWinMs = 200;
// The cars go once the lights' repaint ends
constexpr uint32_t kGoMs = kOutMs + kWinMs;
constexpr uint32_t kFlagRed = 0xE02424, kFlagShade = 0xA01818, kPole = 0xE8E8E8, kBallRgb = 0xF4F4F4;
constexpr uint32_t kSpark = 0xFFD84A;
constexpr float kTau = 6.2831853f;

int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

uint32_t mixc(uint32_t a, uint32_t b, int t) {
  t = clampi(t, 0, 256);
  const uint32_t u = (uint32_t) (256 - t), v = (uint32_t) t;
  return ((((a & 0xFF00FF) * u + (b & 0xFF00FF) * v) >> 8) & 0xFF00FF) |
         ((((a & 0x00FF00) * u + (b & 0x00FF00) * v) >> 8) & 0x00FF00);
}

uint32_t hash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

// 0 to 1, slowing to its end
float ease_out(float p) {
  p = p < 0 ? 0 : p > 1 ? 1 : p;
  return 1 - (1 - p) * (1 - p);
}

float ease_io(float p) {
  p = p < 0 ? 0 : p > 1 ? 1 : p;
  return p * p * (3 - 2 * p);
}

float phase(uint32_t t, uint32_t a, uint32_t b) { return t <= a ? 0.0f : t >= b ? 1.0f : (float) (t - a) / (b - a); }

PxBox box_of(int x, int y, int w, int h) { return PxBox{(int16_t) x, (int16_t) y, (int16_t) w, (int16_t) h}; }

// One scene's places, from its size
struct Geo {
  int w, h, s;
  int cs;      // a car's or trophy's scale
  int hz;      // the horizon's row
  int ground;  // a resting ball's or car's bottom row
  int pin_x, pin_top, cup_y;
  int tee_x;
  int far, near;  // the cars' lanes, bottom rows
  int stand, wall;
  bool open;  // F1's open-wheel car
};

Geo geo(const Scene &sc) {
  const StageGeom &g = sc.g;
  Geo G{};
  G.w = g.w;
  G.h = g.h;
  G.s = g.s;
  const int s = g.s;
  const AnimKind k = sc.args.kind;
  G.open = (sc.args.flags & kAnimOpen) != 0;
  if (k == AnimKind::RACE_PASS || k == AnimKind::RACE_WIN || k == AnimKind::RACE_START || k == AnimKind::RACE_FLAG) {
    G.cs = g.w >= 128 && (G.open || k != AnimKind::RACE_WIN) ? 2 : s;
    G.near = g.h - 3 * s;
    G.far = G.near - 5 * G.cs;
    G.wall = g.field_y - 3 * s;
    G.stand = g.crowd_y - 8 * s;
    return G;
  }
  G.cs = 2 * s;
  G.hz = k == AnimKind::GOLF_BIRDIE ? g.crowd_y : g.crowd_y + 4 * s;
  G.ground = g.feet_y;
  if (k == AnimKind::GOLF_BIRDIE) {
    G.pin_x = g.w * 3 / 4;
    G.cup_y = g.feet_y - 8 * s;
    G.pin_top = G.cup_y - 22 * s;
  } else {
    G.pin_x = g.w - clampi(g.w / 6, 12 * s, 40 * s);
    G.cup_y = g.feet_y - s;
    G.pin_top = g.feet_y - 18 * s;
  }
  G.tee_x = clampi(g.w / 10, 8 * s, 30 * s);
  return G;
}

// ---- Backgrounds: still, a function of the pixel alone ----

uint32_t sky_rgb(const Geo &G, int y, uint32_t top, uint32_t low) { return mixc(top, low, y * 256 / (G.hz > 1 ? G.hz : 1)); }

int tree_h(const Geo &G, int x) {
  const int s = G.s;
  return s * (2 + (int) (hash((uint32_t) (x / (2 * s)) + 11) % 3)) + ((hash((uint32_t) (x / (5 * s)) + 99) & 1) ? s : 0);
}

bool in_ellipse(int x, int y, int cx, int cy, int rx, int ry) {
  const int dx = x - cx, dy = y - cy;
  return rx > 0 && ry > 0 && dx * dx * ry * ry + dy * dy * rx * rx <= rx * rx * ry * ry;
}

uint32_t golf_rgb(const Scene &sc, const Geo &G, int x, int y) {
  const int s = G.s;
  const bool close = sc.args.kind == AnimKind::GOLF_BIRDIE;
  // The flagstick, white
  if (x >= G.pin_x && x < G.pin_x + s && y >= G.pin_top && y < G.cup_y)
    return kPole;
  const int th = G.hz - tree_h(G, x);
  if (y < th)
    return sky_rgb(G, y, 0x061430, 0x1E4C84);
  if (y < G.hz)
    return y == th ? 0x1A5A2C : 0x0E3A1C;
  const int depth = clampi((G.hz + 6 * s - y) * 256 / (6 * s), 0, 256);
  if (close) {
    // The cup, its rim, then the green's grain
    if (in_ellipse(x, y, G.pin_x, G.cup_y, 3 * s, s))
      return 0x080808;
    if (in_ellipse(x, y, G.pin_x, G.cup_y, 4 * s, 2 * s))
      return 0x2E8A3C;
    const uint32_t c = ((x + (y - G.hz) * 2) / (4 * s)) & 1 ? 0x46B454 : 0x3EA84C;
    return mixc(c, 0x1C5A28, depth * 3 / 4);
  }
  if (in_ellipse(x, y, G.pin_x, G.cup_y, 2 * s, s))
    return 0x080808;
  if (in_ellipse(x, y, G.pin_x, G.ground, 13 * s, 3 * s))
    return mixc(0x4CC45A, 0x2E8A3C, depth);
  if (x >= G.tee_x - 4 * s && x < G.tee_x + 6 * s && y >= G.ground - s && y < G.ground + s)
    return 0x3AA04A;
  const uint32_t c = (x / (8 * s)) & 1 ? 0x2C8A3C : 0x257836;
  return mixc(c, 0x103018, depth);
}

// A trophy under a light, on green
uint32_t win_rgb(const Geo &G, int x, int y) {
  const int s = G.s;
  if (y >= G.ground)
    return y == G.ground ? 0x2A7A36 : 0x1C5426;
  const int cx = G.w / 2, cy = G.ground - 19 * G.cs / 2;
  const int r = 22 * G.cs;
  const int dx = (x - cx), dy = (y - cy) * 3 / 2;
  const int d2 = dx * dx + dy * dy, r2 = r * r;
  if (d2 >= r2)
    return 0x060A18;
  (void) s;
  return mixc(0x060A18, 0x283466, (r2 - d2) * 256 / r2 * (r2 - d2) / r2);
}

uint32_t race_rgb(const Geo &G, int x, int y) {
  const int s = G.s;
  if (y < G.stand)
    return mixc(0x050A1C, 0x14203C, y * 256 / (G.stand > 1 ? G.stand : 1));
  if (y < G.wall) {
    // Rows of seats, and the crowd in them
    if ((y - G.stand) % (3 * s) == 0)
      return 0x1C1C22;
    static const uint32_t kCrowd[] = {0x6A2A2A, 0x2A3A6A, 0x7A6A3A, 0x3A5A3A, 0x5A5A5A, 0x6A4A2A};
    const uint32_t hv = hash((uint32_t) (x / s) * 131u + (uint32_t) (y / s) * 7919u);
    return hv % 3 == 0 ? kCrowd[(hv >> 8) % 6] : 0x2A2A30;
  }
  if (y < G.wall + s)
    return 0xD8D8D8;
  if (y < G.wall + 3 * s)
    return 0x9A9AA0;
  if (y >= G.h - s)
    return 0x5A5A5E;
  const uint32_t hv = hash((uint32_t) x * 2654435761u + (uint32_t) y);
  const uint32_t base = y >= G.near - 2 * s && y < G.near ? 0x2A2A30 : 0x34343A;
  return (hv & 15) == 0 ? 0x3E3E44 : base;
}

uint32_t bg_rgb(const Scene &sc, const Geo &G, int x, int y) {
  switch (sc.args.kind) {
    case AnimKind::GOLF_WIN:
      return win_rgb(G, x, y);
    case AnimKind::RACE_PASS:
    case AnimKind::RACE_WIN:
    case AnimKind::RACE_START:
      return race_rgb(G, x, y);
    case AnimKind::RACE_FLAG:
      return mixc(0x020408, 0x0C1426, y * 256 / (G.h > 1 ? G.h : 1));
    default:
      return golf_rgb(sc, G, x, y);
  }
}

// ---- Things that move ----

// The red pin flag; amp: how far it waves
PxBox flag_box(const Geo &G, int amp) {
  return box_of(G.pin_x + G.s, G.pin_top - amp, 7 * G.s, 4 * G.s + 2 * amp);
}

void draw_flag(Px565 &p, const Geo &G, uint32_t t, int amp, uint32_t period) {
  const int s = G.s, fw = 7 * s;
  for (int c = 0; c < fw; c++) {
    const float a = kTau * (float) (t % period) / period - (float) c / s * 0.9f;
    const int dy = (int) lroundf(amp * sinf(a) * c / fw);
    const int x = G.pin_x + s + c;
    // Narrower toward its tip: a pennant
    const int hgt = 4 * s - c * 2 / 7;
    for (int r = 0; r < hgt; r++)
      p.put(x, G.pin_top + dy + r + (4 * s - hgt) / 2, rgb565(r >= hgt - s ? kFlagShade : kFlagRed));
  }
}

void draw_ball(Px565 &p, int x, int y, int d) {
  p.fill(x, y, d, d, rgb565(kBallRgb));
  if (d >= 3)
    for (int cx : {x, x + d - 1})
      for (int cy : {y, y + d - 1})
        p.put(cx, cy, rgb565(0xA8A8A8));
}

// GOLF_LEAD: the ball's top left at t, else false
bool lead_ball(const Geo &G, uint32_t t, int &x, int &y, bool &air) {
  const int s = G.s, d = 2 * s, rest = G.ground - d;
  const int land = G.pin_x - 14 * s;
  air = false;
  if (t < 300) {
    x = G.tee_x;
    y = rest - s;  // up on its tee
    return true;
  }
  if (t < 2000) {
    const float u = phase(t, 300, 2000);
    const int apex = 15 * s;
    x = G.tee_x + (int) lroundf((land - G.tee_x) * u);
    y = rest - (int) lroundf((rest - apex) * 4 * u * (1 - u));
    air = true;
    return true;
  }
  // Two hops, then a roll up to the pin
  struct Hop {
    uint32_t a, b;
    int dx, hgt;
  };
  const Hop hops[2] = {{2000, 2350, 6 * s, 5 * s}, {2350, 2600, 3 * s, 2 * s}};
  int at = land;
  for (const Hop &hp : hops) {
    if (t < hp.b) {
      const float u = phase(t, hp.a, hp.b);
      x = at + (int) lroundf(hp.dx * u);
      y = rest - (int) lroundf(hp.hgt * 4 * u * (1 - u));
      air = true;
      return true;
    }
    at += hp.dx;
  }
  x = at + (int) lroundf(3 * s * ease_out(phase(t, 2600, 3100)));
  y = rest;
  return true;
}

// The club's head at t; false outside its swing
bool club_at(const Geo &G, uint32_t t, int &px, int &py, int &hx, int &hy) {
  if (t >= 480)
    return false;
  const int s = G.s, len = 19 * s;
  px = G.tee_x - 3 * s;
  py = G.ground - s - len;
  const float q = t < 300 ? (float) t / 300 : 0;
  const float a = t < 300 ? -1.1f * (1 - q * q) : 1.1f * (float) (t - 300) / 180;
  hx = px + (int) lroundf(len * sinf(a));
  hy = py + (int) lroundf(len * cosf(a));
  return true;
}

void draw_line(Px565 &p, int x0, int y0, int x1, int y1, int s, uint16_t c) {
  const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    p.fill(x0, y0, s, s, c);
    if (x0 == x1 && y0 == y1)
      break;
    const int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

PxBox span_box(int x0, int y0, int x1, int y1, int pad) {
  const int a = x0 < x1 ? x0 : x1, b = x0 < x1 ? x1 : x0, c = y0 < y1 ? y0 : y1, d = y0 < y1 ? y1 : y0;
  return box_of(a - pad, c - pad, b - a + 1 + 2 * pad, d - c + 1 + 2 * pad);
}

// GOLF_BIRDIE: the ball's middle; size 0 once it drops
void putt_ball(const Geo &G, uint32_t t, int &cx, int &cy, int &d) {
  const int s = G.s;
  if (t >= 2150) {
    d = 0;
    cx = G.pin_x;
    cy = G.cup_y;
    return;
  }
  if (t >= 1900) {
    d = t < 2030 ? 2 * s : s;
    cx = G.pin_x;
    cy = G.cup_y;
    return;
  }
  const float u = ease_out(phase(t, 0, 1900));
  const int x0 = 5 * s, y0 = G.ground - 2 * s;
  cx = x0 + (int) lroundf((G.pin_x - x0) * u);
  cy = y0 + (int) lroundf((G.cup_y - y0) * u - sinf(3.1415926f * u) * 4 * s);
  d = 3 * s;
}

constexpr uint32_t kPopMs = 2150, kPopEnd = 2700;
// The putt's pop: six sparks out from the cup
void pop_at(const Geo &G, uint32_t t, int k, int &x, int &y) {
  const float r = 12.0f * G.s * phase(t, kPopMs, kPopEnd);
  const float a = kTau * k / 6 + 0.5f;
  x = G.pin_x + (int) lroundf(r * cosf(a));
  y = G.cup_y - G.s + (int) lroundf(r * 0.5f * sinf(a));
}

// GOLF_WIN: the trophy's top left
void trophy_at(const Geo &G, uint32_t t, int &x, int &y) {
  const Sprite &sp = kSprGolf[SPR_GOLF_TROPHY];
  x = (G.w - sp.w * G.cs) / 2;
  const int top = G.ground + G.s - sp.h * G.cs;
  y = G.h + 2 + (int) lroundf((top - G.h - 2) * ease_out(phase(t, 0, 1500)));
}

const int kSparks = 6;
// A sparkle's middle, and its size now (0 none)
int spark_at(const Geo &G, uint32_t t, int k, int &x, int &y) {
  const Sprite &sp = kSprGolf[SPR_GOLF_TROPHY];
  const int s = G.s, tw = sp.w * G.cs;
  int tx, ty;
  trophy_at(G, 1500, tx, ty);
  static const int8_t kAt[kSparks][2] = {{-1, 2}, {1, 2}, {-2, 9}, {2, 9}, {-1, -3}, {1, -3}};
  const int side = kAt[k][0], sg = side < 0 ? -1 : 1, far = side == 2 || side == -2;
  x = G.w / 2 + sg * (tw / 2 + (far ? 6 : 3) * s);
  y = ty + kAt[k][1] * G.cs;
  if (t < 1500)
    return 0;
  const uint32_t q = (t - 1500 + (uint32_t) k * 230) % 1200;
  return q >= 420 ? 0 : q < 140 || q >= 280 ? s : 2 * s;
}

void draw_spark(Px565 &p, int x, int y, int r, int s) {
  const uint16_t gold = rgb565(kSpark), white = rgb565(0xFFFFFF);
  for (int k = 1; k <= r; k++) {
    p.fill(x - k, y, 1, 1, gold);
    p.fill(x + k, y, 1, 1, gold);
    p.fill(x, y - k, 1, 1, gold);
    p.fill(x, y + k, 1, 1, gold);
  }
  p.fill(x, y, 1, 1, white);
  (void) s;
}

// The cup, with a light sweeping across it
void draw_trophy(Px565 &p, const Geo &G, uint32_t t) {
  const Sprite &sp = kSprGolf[SPR_GOLF_TROPHY];
  static const uint32_t kInk[8] = {0, 0xFFE070, 0xE0B028, 0x9A6A10, 0xFFF8D8, 0x3A2414, 0x20140A, 0xC8A050};
  int x0, y0;
  trophy_at(G, t, x0, y0);
  const float sweep = phase(t, 1700, 2300);
  const int band = t >= 1700 && t < 2300 ? (int) lroundf(-6 + (sp.w + sp.h + 12) * sweep) : -100;
  const int c = G.cs;
  for (int sy = 0; sy < sp.h; sy++)
    for (int sx = 0; sx < sp.w; sx++) {
      const int i = sy * sp.w + sx;
      const uint8_t v = (sp.px[i >> 1] >> ((i & 1) ? 0 : 4)) & 15;
      if (v == 0)
        continue;
      uint32_t ink = kInk[v & 7];
      const int d = sx + sy - band;
      if (v <= 4 && d >= 0 && d < 3)
        ink = mixc(ink, 0xFFFFFF, 200);
      p.fill(x0 + sx * c, y0 + sy * c, c, c, rgb565(ink));
    }
}

// ---- Cars ----

void car_pal(uint16_t pal[16], uint32_t body) {
  for (int i = 0; i < 16; i++)
    pal[i] = 0;
  pal[1] = rgb565(body);
  pal[2] = rgb565(mixc(body, 0xFFFFFF, 110));
  pal[3] = rgb565(mixc(body, 0, 110));
  pal[4] = rgb565(0x1A2A40);
  pal[5] = rgb565(0x161616);
  pal[6] = rgb565(0x9A9A9A);
}

constexpr uint32_t kCarA = 0x2F6FD0, kCarB = 0xE04A20, kCarWin = 0xF0B020;

const Sprite *car_spr(const Geo &G) { return G.open ? kSprOpen : kSprCar; }
int car_w(const Geo &G) { return car_spr(G)[0].w * G.cs; }
int car_h(const Geo &G) { return car_spr(G)[0].h * G.cs; }

// A real car's color, bright enough on asphalt
uint32_t car_rgb(uint32_t c, uint32_t fallback) {
  if (c == 0)
    return fallback;
  const int r = (int) (c >> 16) & 255, g = (int) (c >> 8) & 255, b = (int) c & 255;
  const int top = std::max(r, std::max(g, b));
  if (top >= 0x90)
    return c;
  if (top == 0)
    return 0x9A9AA0;
  return (uint32_t) (r * 0x90 / top) << 16 | (uint32_t) (g * 0x90 / top) << 8 | (uint32_t) (b * 0x90 / top);
}

// The leader's car and the other's
uint32_t lead_rgb(const Scene &sc, uint32_t fallback) { return car_rgb(sc.ez_rgb, fallback); }
uint32_t other_rgb(const Scene &sc, uint32_t fallback) {
  const uint32_t c = car_rgb(sc.crowd_a, fallback);
  return c == lead_rgb(sc, 0) ? mixc(c, 0, 90) : c;
}

// RACE_PASS: both cars' left edges and bottoms
void pass_cars(const Geo &G, uint32_t t, int &xa, int &ya, int &xb, int &yb) {
  const int cw = car_w(G), cs = G.cs;
  const int base = (G.w - cw) / 2 - cw / 2 + (int) lroundf(G.w / 10.0f * t / kPassMs);
  xa = base;
  ya = G.near;
  const float wob = t < 1100 ? sinf(t / 180.0f) * cs : 0;
  const int behind = -(cw + 2 * cs), ahead = cw + 4 * cs;
  const float rel = behind + wob + (ahead - behind) * ease_io(phase(t, 1500, 2500));
  xb = base + (int) lroundf(rel);
  const float lane = ease_io(phase(t, 1100, 1500)) - ease_io(phase(t, 2500, 2900));
  yb = G.near - (int) lroundf((G.near - G.far) * lane);
}

// Streaks behind a car going fast
PxBox streak_box(const Geo &G, int x, int y) { return box_of(x - 12 * G.cs, y - car_h(G) + 1, 12 * G.cs, car_h(G)); }

void draw_streaks(Px565 &p, const Geo &G, int x, int y, uint32_t t, int seed) {
  const int cs = G.cs;
  static const int8_t kRow[3] = {2, 3, 5};
  for (int k = 0; k < 3; k++) {
    const int len = (3 + (int) (hash((t / 66) * 3 + k + seed) % 6)) * cs;
    const int gap = (1 + (int) (hash((t / 66) * 5 + k + seed + 17) % 3)) * cs;
    p.fill(x - gap - len, y - car_h(G) + 1 + kRow[k] * cs, len, 1, rgb565(k == 1 ? 0x8090A8 : 0x5A6478));
  }
}

void draw_car(Px565 &p, const Geo &G, int x, int y, uint32_t body, int frame) {
  uint16_t pal[16];
  car_pal(pal, body);
  px_sprite(p, car_spr(G)[frame & 1], x, y, pal, G.cs, false);
}

PxBox car_box(const Geo &G, int x, int y) { return sprite_box(car_spr(G)[0], x, y, G.cs, false); }

// ---- F1's start lights ----

struct Lights {
  int x0, y0, r, pitch, gw, gh;
};

Lights lights(const Geo &G) {
  Lights L{};
  L.r = clampi(std::min(G.w / 20, G.h / 14), 3, 7);
  L.pitch = 2 * L.r + 3;
  L.gw = 5 * L.pitch + 3;
  L.gh = 2 * (2 * L.r + 1) + 5;
  L.x0 = (G.w - L.gw) / 2;
  const int top = 14 * G.s, bottom = G.near - car_h(G) - 2;
  L.y0 = top + std::max(0, (bottom - top - L.gh) / 2);
  return L;
}

// Lamps lit at t: one pair each half second
int lamps_lit(uint32_t t) { return t >= kOutMs ? 0 : t < 300 ? 0 : std::min(5, (int) (t - 300) / 500 + 1); }

PxBox lights_box(const Geo &G) {
  const Lights L = lights(G);
  return box_of(L.x0, L.y0, L.gw, L.gh);
}

void draw_lights(Px565 &p, const Geo &G, uint32_t t) {
  const Lights L = lights(G);
  p.fill(L.x0, L.y0, L.gw, L.gh, rgb565(0x141418));
  const int lit = lamps_lit(t), r = L.r;
  for (int k = 0; k < 5; k++) {
    const int px = L.x0 + 3 + k * L.pitch;
    p.fill(px - 1, L.y0 + 1, 2 * r + 3, L.gh - 2, rgb565(0x060608));
    for (int row = 0; row < 2; row++) {
      const int cx = px + r, cy = L.y0 + 2 + r + row * (2 * r + 2);
      for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
          const int d2 = dx * dx + dy * dy;
          if (d2 > r * r + r / 2)
            continue;
          const int edge = d2 * 256 / (r * r + 1);
          const uint32_t c = k < lit ? mixc(dx < 0 && dy < 0 && d2 <= r ? 0xFFC0B0 : 0xFF2A1A, 0x900808, edge)
                                     : mixc(0x3A0C0C, 0x1A0606, edge);
          p.put(cx + dx, cy + dy, rgb565(c));
        }
    }
  }
}

// The grid's two cars: still, then away at lights out
void start_cars(const Geo &G, uint32_t t, int &xa, int &xb) {
  const int cw = car_w(G), x0 = std::max(2, G.w / 5);
  const float go = t > kGoMs ? (float) (t - kGoMs) / (kStartMs - kGoMs) : 0;
  const int run = (int) lroundf((G.w + cw) * go * go);
  xa = x0 + cw + 4 * G.cs + run;
  xb = x0 + (int) lroundf(run * 0.92f);
}

// ---- A waving flag ----

struct FlagGeo {
  int pole_x, top, pole_h, fw, fh, amp;
};

FlagGeo flag_geo(const Geo &G) {
  FlagGeo F{};
  F.fw = std::min(G.w * 5 / 8, 80 * G.s);
  F.pole_x = std::max(3, (G.w - F.fw) / 2 - 4 * G.s);
  // The crest stays under the caption's lines
  const int clear = 15 * G.s;
  int fh = std::min((G.h - clear - 2 * G.s) * 7 / 10, F.fw * 2 / 3);
  F.amp = std::max(1, fh / 8);
  F.top = clear + F.amp + 1;
  F.pole_h = G.h - F.top - 2 * G.s;
  F.fh = std::min(F.pole_h * 7 / 10, F.fw * 2 / 3);
  F.amp = std::min(F.amp, std::max(1, F.fh / 8));
  return F;
}

uint32_t flag_rgb(const Scene &sc) {
  return sc.args.dist == kWaveYellow ? 0xFFD000 : sc.args.dist == kWaveRed ? 0xE82020 : 0x22C845;
}

PxBox wave_box(const Geo &G) {
  const FlagGeo F = flag_geo(G);
  return box_of(F.pole_x + 1, F.top - F.amp - 1, F.fw + G.s, F.fh + 2 * F.amp + 2);
}

void draw_wave(Px565 &p, const Scene &sc, const Geo &G, uint32_t t) {
  const FlagGeo F = flag_geo(G);
  p.fill(F.pole_x, F.top - G.s, G.s, F.pole_h + G.s, rgb565(kPole));
  p.fill(F.pole_x - G.s / 2, F.top - 2 * G.s, G.s + G.s / 2 + 1, G.s, rgb565(kSpark));
  const uint32_t ink = flag_rgb(sc);
  // Unfurls, then waves from the pole outward
  const int fw = std::max(2, (int) lroundf(F.fw * ease_out(phase(t, 0, 450))));
  for (int c = 0; c < fw; c++) {
    const float a = kTau * (float) (t % 900) / 900 - (float) c / G.s * 0.16f;
    const int dy = (int) lroundf(F.amp * sinf(a) * (c + 2) / (F.fw + 2));
    const int shade = 150 + (int) lroundf(106 * cosf(a));
    const uint32_t col = mixc(0, ink, shade);
    const int x = F.pole_x + G.s + c;
    for (int r = 0; r < F.fh; r++)
      p.put(x, F.top + dy + r, rgb565(r == F.fh - 1 ? mixc(col, 0, 80) : col));
  }
}

// RACE_WIN: the car, smoke, the flag and confetti
int win_car_x(const Geo &G) { return (G.w - car_w(G)) / 2 - 2 * G.cs; }

constexpr uint32_t kBurnMs = 2600, kPuffEvery = 110, kPuffLife = 1000;
// Puff i at t: false while unborn or gone
bool puff_at(const Geo &G, uint32_t t, int i, int &x, int &y, int &r, int &fade) {
  const uint32_t born = (uint32_t) i * kPuffEvery;
  if (born >= kBurnMs || t < born || t >= born + kPuffLife)
    return false;
  const int cs = G.cs, age = (int) (t - born);
  const int wx = win_car_x(G) + 3 * cs;
  x = wx - age * 16 * cs / (int) kPuffLife - (i % 3) * cs;
  y = G.near - cs - age * 7 * cs / (int) kPuffLife - (i % 2) * cs;
  r = cs + age * 2 * cs / (int) kPuffLife;
  fade = age * 256 / (int) kPuffLife;
  return true;
}

PxBox smoke_box(const Geo &G, uint32_t t) {
  PxBox b{};
  for (int i = 0; i * kPuffEvery < kBurnMs; i++) {
    int x, y, r, f;
    if (puff_at(G, t, i, x, y, r, f))
      b = box_join(b, box_of(x - r, y - r, 2 * r + 1, 2 * r + 1));
  }
  return b;
}

void draw_smoke(Px565 &p, const Scene &sc, const Geo &G, uint32_t t) {
  for (int i = 0; i * kPuffEvery < kBurnMs; i++) {
    int cx, cy, r, f;
    if (!puff_at(G, t, i, cx, cy, r, f))
      continue;
    for (int y = cy - r; y <= cy + r; y++)
      for (int x = cx - r; x <= cx + r; x++) {
        const int dx = x - cx, dy = y - cy;
        if (dx * dx + dy * dy > r * r || x < p.clip.x || y < p.clip.y || x >= p.clip.x + p.clip.w ||
            y >= p.clip.y + p.clip.h)
          continue;
        const uint32_t was = bg_rgb(sc, G, x, y);
        p.put(x, y, rgb565(mixc(0xD0D0D4, was, 24 + f * 7 / 8)));
      }
  }
}

// The checkered flag on its pole, by the wall
int flag_pole(const Geo &G) {
  const int cw = car_w(G);
  const int a = G.w - 12 * G.cs, b = win_car_x(G) + cw + 10 * G.cs;
  return a < b ? a : b;
}

PxBox checker_box(const Geo &G) {
  const int cs = G.cs;
  return box_of(flag_pole(G) + cs, G.wall - 14 * cs - cs, 10 * cs, 8 * cs + 2 * cs);
}

void draw_checker(Px565 &p, const Geo &G, uint32_t t) {
  const int cs = G.cs, px = flag_pole(G), top = G.wall - 14 * cs;
  p.fill(px, top, cs, 14 * cs, rgb565(0xC8C8C8));
  for (int c = 0; c < 10 * cs; c++) {
    const float a = kTau * (float) (t % 700) / 700 - (float) c / cs * 0.7f;
    const int dy = (int) lroundf(cs * sinf(a) * (c + cs) / (10 * cs));
    for (int r = 0; r < 8 * cs; r++) {
      const bool white = (((c / (2 * cs)) + (r / (2 * cs))) & 1) == 0;
      p.put(px + cs + c, top + dy + r, rgb565(white ? 0xF0F0F0 : 0x181818));
    }
  }
}

constexpr uint32_t kConfettiMs = 2300, kDonutConfettiMs = 3000;
int clusters(const Geo &G) { return G.w >= 192 && G.open ? 6 : 4; }

// Cluster k's top left; false before it falls
bool cluster_at(const Geo &G, uint32_t t, int k, int &x, int &y) {
  const uint32_t start = (G.open ? kConfettiMs : kDonutConfettiMs) + (uint32_t) k * 150;
  if (t < start)
    return false;
  const int n = clusters(G);
  x = G.w * (2 * k + 1) / (2 * n) - 4 * G.cs;
  y = -4 * G.cs + (int) ((t - start) * (uint32_t) (G.h * 7 / 10) / 1700);
  return y < G.h;
}

PxBox cluster_box(const Geo &G, uint32_t t, int k) {
  int x, y;
  if (!cluster_at(G, t, k, x, y))
    return PxBox{};
  return box_of(x - G.cs, y - G.cs, 10 * G.cs, 8 * G.cs);
}

void draw_confetti(Px565 &p, const Geo &G, uint32_t t) {
  static const uint32_t kBits[] = {0xFFD000, 0xF0F0F0, 0xE03030, 0x3070F0, 0x30C050};
  const int cs = G.cs;
  for (int k = 0; k < clusters(G); k++) {
    int x0, y0;
    if (!cluster_at(G, t, k, x0, y0))
      continue;
    for (int j = 0; j < 5; j++) {
      const float sway = sinf(t / 160.0f + j * 1.7f + k) * cs;
      const int x = x0 + (int) ((hash((uint32_t) (k * 5 + j)) % 7) * cs) + (int) lroundf(sway);
      const int y = y0 + (int) ((hash((uint32_t) (k * 5 + j) + 40) % 5) * cs);
      const bool flat = ((t / 100 + (uint32_t) j) & 1) != 0;
      p.fill(x, y, flat ? 2 * cs : cs, flat ? cs : 2 * cs, rgb565(kBits[(k + j) % 5]));
    }
  }
}

// ---- NASCAR's winner: donuts, seen from above ----

constexpr uint32_t kInMs = 450, kSpinMs = 3150, kPuffMs = 45, kSmokeMs = 1000;
constexpr float kTurns = 2.5f;
constexpr int kPuffs = (int) ((kSpinMs - kInMs) / kPuffMs), kGroup = 5, kAlive = 24;
// Car, rubber, smoke groups and confetti: twelve boxes
static_assert(2 + (int) (kSmokeMs / kPuffMs + kGroup - 1) / kGroup + 1 + 4 <= kSceneBoxes, "the boxes fit");
static_assert((int) (kSmokeMs / kPuffMs) + 1 <= kAlive, "the puffs fit");
// The car in s units: forward u, rightward v
constexpr float kHalfL = 7.0f, kHalfW = 3.4f, kAxleF = 4.0f, kAxleR = -4.5f, kTireV = 3.0f;
// Tires from the pivot (front left): radius, angle
struct Ring {
  float r, a;
  uint8_t ink;  // mark strength at one pass
};
constexpr Ring kRings[3] = {{8.5f, 3.1415927f, 150}, {10.404f, 2.5272f, 150}, {6.0f, 1.5707963f, 90}};

int dn_top(const Geo &G) { return 17 * G.s; }
int dn_edge(const Geo &G) { return G.h - 8 * G.s; }
float dn_px(const Geo &G) { return G.w / 2.0f + (G.w < 128 ? 3 * G.s : 0); }
float dn_py(const Geo &G) { return (dn_top(G) + dn_edge(G)) / 2.0f; }
// The car's scale: a pixel is this many s units
float dn_s(const Geo &G) { return G.s > 1 ? 2.2f : G.w >= 128 ? 1.5f : 1.25f; }
// Smoke's drift left: farther on wide panels
float dn_drift(const Geo &G) { return G.s == 1 && G.w >= 128 ? 12.0f : 9.0f; }

// Spin's share done: eased in and out
float spin_q(uint32_t t) {
  const float q = phase(t, kInMs, kSpinMs), a = 0.18f, d = 0.24f, vm = 1 / (1 - a / 2 - d / 2);
  if (q < a)
    return vm * q * q / (2 * a);
  if (q < 1 - d)
    return vm * (a / 2 + q - a);
  return 1 - vm * (1 - q) * (1 - q) / (2 * d);
}

// Radians turned by t, left
float spun(uint32_t t) { return kTau * kTurns * spin_q(t); }

struct Pose {
  float cx, cy;  // the car's middle
  float fx, fy;  // its heading, a unit vector
};

Pose dn_pose(const Geo &G, uint32_t t) {
  const float s = dn_s(G), h = 3.1415927f - spun(t);
  // Drives in from the right, slowing to the pivot
  const float in = (G.w / 2.0f + 20 * s) * (1 - ease_out(phase(t, 0, kInMs)));
  Pose P{};
  P.fx = cosf(h);
  P.fy = sinf(h);
  const float qx = dn_px(G) + in, qy = dn_py(G);
  // The middle, back from the front left pivot
  P.cx = qx - kAxleF * s * P.fx - kTireV * s * P.fy;
  P.cy = qy - kAxleF * s * P.fy + kTireV * s * P.fx;
  return P;
}

PxBox dn_car_box(const Geo &G, const Pose &P) {
  const float s = dn_s(G), a = (kHalfL + 0.5f) * s, b = (kHalfW + 0.7f) * s;
  const float ex = fabsf(P.fx) * a + fabsf(P.fy) * b, ey = fabsf(P.fy) * a + fabsf(P.fx) * b;
  const int x0 = (int) floorf(P.cx - ex) - 1, y0 = (int) floorf(P.cy - ey) - 1;
  return box_of(x0, y0, (int) ceilf(P.cx + ex) + 2 - x0, (int) ceilf(P.cy + ey) + 2 - y0);
}

// Rubber laid since one resync gap back
PxBox marks_box(const Geo &G, uint32_t t) {
  if (t <= kInMs)
    return PxBox{};
  const float s = dn_s(G), a0 = spun(t > kInMs + kWinMs ? t - kWinMs : kInMs), a1 = spun(t);
  float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
  for (int i = 0; i <= 8; i++) {
    const float h = 3.1415927f - (a0 + (a1 - a0) * i / 8);
    for (const Ring &k : kRings) {
      const float x = dn_px(G) + k.r * s * cosf(h + k.a), y = dn_py(G) + k.r * s * sinf(h + k.a);
      x0 = fminf(x0, x);
      y0 = fminf(y0, y);
      x1 = fmaxf(x1, x);
      y1 = fmaxf(y1, y);
    }
  }
  const int px = (int) floorf(x0 - s) - 1, py = (int) floorf(y0 - s) - 1;
  return box_of(px, py, (int) ceilf(x1 + s) + 2 - px, (int) ceilf(y1 + s) + 2 - py);
}

// A puff of tire smoke at t
struct Puff {
  float x, y, r, a;
};

// The puffs alive at t: lo to hi
void puff_span(uint32_t t, int &lo, int &hi) {
  const int e = (int) t - (int) (kInMs + 40);
  hi = e < 0 ? -1 : std::min(kPuffs - 1, e / (int) kPuffMs);
  lo = e < (int) kSmokeMs ? 0 : (e - (int) kSmokeMs) / (int) kPuffMs + 1;
}

bool puff_of(const Geo &G, uint32_t t, int i, Puff &out) {
  const uint32_t born = kInMs + 40 + (uint32_t) i * kPuffMs;
  if (i < 0 || i >= kPuffs || t < born || t >= born + kSmokeMs)
    return false;
  // Doubled pixels: a tighter cloud, a smaller redraw
  const float s = dn_s(G), u = (float) (t - born) / kSmokeMs, m = G.s > 1 ? 0.7f * s : s;
  const Ring &k = kRings[i & 1];
  const float b = 3.1415927f - spun(born) + k.a;
  const uint32_t hv = hash((uint32_t) i * 977u + 5u);
  // Thrown along the tire's path, then blown away
  const float kick = 7.2f * m * u / (0.25f + u), jit = ((int) (hv % 5) - 2) * 0.5f * m;
  out.x = dn_px(G) + k.r * s * cosf(b) + kick * sinf(b) - dn_drift(G) * m * u + jit;
  out.y = dn_py(G) + k.r * s * sinf(b) - kick * cosf(b) + 1.5f * m * u + jit * 0.5f;
  out.r = (1.8f + 5.6f * u + (hv >> 8) % 3 * 0.4f) * m;
  out.a = 0.8f * (1 - u) * (1 - u) * (0.6f + 0.4f * fminf(1.0f, (float) (t - born) / 120));
  return true;
}

PxBox puff_box(const Puff &f) {
  const int x0 = (int) floorf(f.x - f.r), y0 = (int) floorf(f.y - f.r);
  return box_of(x0, y0, (int) ceilf(f.x + f.r) + 1 - x0, (int) ceilf(f.y + f.r) + 1 - y0);
}

// The puffs alive at t: kGroup together
int puff_groups(const Geo &G, uint32_t t, PxBox *out) {
  int n = 0, lo, hi;
  puff_span(t, lo, hi);
  for (int g = lo / kGroup; g <= hi / kGroup && hi >= 0; g++) {
    PxBox b{};
    for (int i = g * kGroup; i < (g + 1) * kGroup; i++) {
      Puff f;
      if (puff_of(G, t, i, f))
        b = box_join(b, puff_box(f));
    }
    if (!b.empty())
      out[n++] = b;
  }
  return n;
}

// The track from above: stands, wall, asphalt, grass
uint32_t donut_rgb(const Geo &G, int x, int y) {
  const int s = G.s, top = dn_top(G), edge = dn_edge(G);
  if (y < 14 * s) {
    // The stands, dim under the caption
    static const uint32_t kCrowd[] = {0x4A2020, 0x20304E, 0x564A28, 0x284228, 0x404040, 0x4A3420};
    if ((y / s) % 3 == 2)
      return 0x101016;
    const uint32_t hv = hash((uint32_t) (x / s) * 131u + (uint32_t) (y / s) * 7919u);
    return hv % 3 == 0 ? kCrowd[(hv >> 8) % 6] : 0x16161E;
  }
  if (y < 15 * s)
    return (x / s) % 6 == 0 ? 0x6A6A72 : 0x30303A;
  if (y < 16 * s)
    return 0xE0E0E0;
  if (y < top)
    return 0x8A8A90;
  if (y < edge) {
    // The start line's checks
    const int fx = (int) dn_px(G) - 23 * s;
    if (x >= fx && x < fx + 2 * s)
      return (((x - fx) / s + (y - top) / s) & 1) ? 0x141414 : 0xE8E8E8;
    const uint32_t hv = hash((uint32_t) x * 2654435761u + (uint32_t) y);
    return (hv & 15) == 0 ? 0x3C3C46 : (hv & 15) == 1 ? 0x2A2A32 : 0x32323A;
  }
  if (y < edge + s)
    return 0xC8C8C8;
  if (y < G.h - 4 * s)
    return 0x24242A;
  return (x / (6 * s)) & 1 ? 0x1C5426 : 0x226030;
}

// A quick atan2, near enough for rubber
float fast_atan2(float y, float x) {
  const float ax = fabsf(x), ay = fabsf(y);
  if (ax == 0 && ay == 0)
    return 0;
  const float a = std::min(ax, ay) / std::max(ax, ay), q = a * a;
  float r = ((-0.0464964749f * q + 0.15931422f) * q - 0.327622764f) * q * a + a;
  if (ay > ax)
    r = 1.5707963f - r;
  if (x < 0)
    r = 3.1415927f - r;
  return y < 0 ? -r : r;
}

// The rubber rings' fixed numbers, once a draw
struct Marks {
  float px, py, s, w, lo2, hi2, done;
  int top, edge;
  bool on;
  float band[3][2];  // each ring's squared reach
};

Marks marks_of(const Geo &G, uint32_t t) {
  const float s = dn_s(G);
  Marks M{dn_px(G), dn_py(G), s, 0.9f * s, 25 * s * s, 132.25f * s * s, spun(t), dn_top(G), dn_edge(G), t > kInMs, {}};
  for (int i = 0; i < 3; i++) {
    const float a = kRings[i].r * s - M.w, b = kRings[i].r * s + M.w;
    M.band[i][0] = a * a;
    M.band[i][1] = b * b;
  }
  return M;
}

// Rubber laid on the asphalt by t
uint32_t marks_rgb(const Marks &M, int x, int y, uint32_t c) {
  if (!M.on || y < M.top || y >= M.edge)
    return c;
  const float dx = x + 0.5f - M.px, dy = y + 0.5f - M.py, d2 = dx * dx + dy * dy;
  if (d2 > M.hi2 || d2 < M.lo2)
    return c;
  // Between the rings: no root needed
  bool near = false;
  for (const auto &b : M.band)
    near = near || (d2 > b[0] && d2 < b[1]);
  if (!near)
    return c;
  const float rho = sqrtf(d2), w = M.w;
  float al = 9;
  int ink = 0;
  for (const Ring &k : kRings) {
    const float off = fabsf(rho - k.r * M.s);
    if (off >= w)
      continue;
    if (al > 8)
      al = fast_atan2(dy, dx);
    // Passes over this angle so far
    float d = 3.1415927f + k.a - al;
    while (d < 0)
      d += kTau;
    while (d >= kTau)
      d -= kTau;
    if (d > M.done)
      continue;
    const int passes = 1 + (int) ((M.done - d) / kTau);
    const int a = k.ink + (passes - 1) * 40;
    ink = std::max(ink, (int) (std::min(a, 235) * (1 - off / w)));
  }
  return ink > 0 ? mixc(c, 0x0A0A0C, ink) : c;
}

uint32_t from565(uint16_t c) {
  const uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}

// A point's car color; 0 off the car
uint32_t car_at(float u, float v, const uint32_t ink[6]) {
  const float av = fabsf(v);
  // Tires peek out at the corners
  if (av >= 2.4f && av <= 3.9f && (fabsf(u - kAxleF) <= 1.4f || fabsf(u - kAxleR) <= 1.4f))
    return ink[5];
  if (u < -kHalfL || u > kHalfL || av > kHalfW)
    return 0;
  // A rounded nose
  if (u > 5.4f && av > kHalfW - (u - 5.4f) * 0.9f)
    return 0;
  if (u < -6.2f)
    return ink[4];  // the rear spoiler
  if (av <= 2.5f) {
    if (u >= -5.0f && u < -3.2f)
      return ink[3];
    if (u >= -3.2f && u < 0.6f)
      return ink[1];
    if (u >= 0.6f && u < 2.5f)
      return ink[3];
  }
  return av > 2.6f ? ink[2] : ink[0];
}

void draw_spin_car(Px565 &p, const Geo &G, const Pose &P, uint32_t body) {
  const uint32_t ink[6] = {body, mixc(body, 0xFFFFFF, 90), mixc(body, 0, 80), 0x18263A, 0x1A1A1E, 0x0C0C0C};
  const PxBox b = box_clip(dn_car_box(G, P), box_clip(p.clip, PxBox{0, 0, p.w, p.h}));
  const float is = 1.0f / dn_s(G);
  // Samples per pixel's side: big pixels need fewer
  const int q = G.s > 1 ? 2 : 3, all = q * q;
  // Pixels this far from the middle miss it
  const float reach = 0.71f * is;
  for (int y = b.y; y < b.y + b.h; y++)
    for (int x = b.x; x < b.x + b.w; x++) {
      const float cx = x + 0.5f - P.cx, cy = y + 0.5f - P.cy;
      if (fabsf((cx * P.fx + cy * P.fy) * is) > kHalfL + reach || fabsf((cy * P.fx - cx * P.fy) * is) > 3.9f + reach)
        continue;
      uint32_t r = 0, g = 0, bl = 0;
      int n = 0;
      for (int j = 0; j < q; j++)
        for (int i = 0; i < q; i++) {
          const float dx = x + (i + 0.5f) / q - P.cx, dy = y + (j + 0.5f) / q - P.cy;
          const uint32_t c = car_at((dx * P.fx + dy * P.fy) * is, (dy * P.fx - dx * P.fy) * is, ink);
          if (c == 0)
            continue;
          r += c >> 16;
          g += (c >> 8) & 255;
          bl += c & 255;
          n++;
        }
      if (n == 0)
        continue;
      uint16_t &px = p.px[y * p.stride + x];
      const uint32_t was = from565(px);
      const uint32_t m = (uint32_t) (all - n);
      r = (r + (was >> 16) * m) / all;
      g = (g + ((was >> 8) & 255) * m) / all;
      bl = (bl + (was & 255) * m) / all;
      px = rgb565(r << 16 | g << 8 | bl);
    }
}

void draw_donut(Px565 &p, const Scene &sc, const Geo &G, uint32_t t) {
  const Marks M = marks_of(G, t);
  Puff puffs[kAlive];
  int np = 0, lo, hi;
  puff_span(t, lo, hi);
  const PxBox c = box_clip(p.clip, PxBox{0, 0, p.w, p.h});
  for (int i = lo; i <= hi && np < kAlive; i++)
    if (puff_of(G, t, i, puffs[np]) && box_overlap(puff_box(puffs[np]), c))
      np++;
  // Smoke per s-wide cell, a chunk at a time
  constexpr int kChunk = 64;
  const int s = G.s, cx0 = c.x / s, cx1 = (c.x + c.w - 1) / s;
  float sm[kChunk];
  int16_t ai[kChunk];
  for (int y = c.y; y < c.y + c.h; y++) {
    const float my = (y / s) * s + s * 0.5f;
    // A cell's lower rows reuse its smoke
    const bool same = y > c.y && y % s != 0 && cx1 - cx0 < kChunk;
    for (int k0 = cx0; k0 <= cx1; k0 += kChunk) {
      const int k1 = std::min(cx1, k0 + kChunk - 1);
      if (!same)
        std::fill(sm, sm + (k1 - k0 + 1), 0.0f);
      for (int i = 0; i < np && !same; i++) {
        const Puff &f = puffs[i];
        const float dy = my - f.y, r2 = f.r * f.r, dd = dy * dy;
        if (dd >= r2)
          continue;
        const float half = sqrtf(r2 - dd), ir = 1 / r2;
        const int a = std::max(k0, (int) floorf((f.x - half) / s - 0.5f));
        const int b = std::min(k1, (int) ceilf((f.x + half) / s - 0.5f));
        for (int k = a; k <= b; k++) {
          const float dx = k * s + s * 0.5f - f.x, q = (dx * dx + dd) * ir;
          if (q < 1)
            sm[k - k0] += f.a * (1 - q);
        }
      }
      // Each cell's smoke as a whole mix
      for (int k = 0; k <= k1 - k0 && !same; k++)
        ai[k] = sm[k] > 0 ? (int16_t) (fminf(sm[k], 0.85f) * 256) : 0;
      const int xa = std::max<int>(c.x, k0 * s), xb = std::min<int>(c.x + c.w - 1, k1 * s + s - 1);
      for (int x = xa; x <= xb; x++) {
        uint32_t col = marks_rgb(M, x, y, donut_rgb(G, x, y));
        const int al = ai[x / s - k0];
        if (al > 0)
          col = mixc(col, 0xE4E4E8, al);
        p.px[y * p.stride + x] = rgb565(col);
      }
    }
  }
  draw_spin_car(p, G, dn_pose(G, t), lead_rgb(sc, kCarWin));
}

}  // namespace

uint32_t course_out_ms() { return kOutMs; }

uint32_t course_ms(AnimKind k) {
  switch (k) {
    case AnimKind::GOLF_LEAD:
      return kLeadMs;
    case AnimKind::GOLF_BIRDIE:
      return kBirdieMs;
    case AnimKind::GOLF_WIN:
      return kGolfWinMs;
    case AnimKind::RACE_PASS:
      return kPassMs;
    case AnimKind::RACE_WIN:
      return kRaceWinMs;
    case AnimKind::RACE_START:
      return kStartMs;
    case AnimKind::RACE_FLAG:
      return kFlagMs;
    default:
      return 0;
  }
}

int course_boxes(const Scene &sc, uint32_t t, PxBox *out) {
  const Geo G = geo(sc);
  const int s = G.s;
  int n = 0;
  switch (sc.args.kind) {
    case AnimKind::GOLF_LEAD: {
      out[n++] = flag_box(G, s);
      int x, y, px, py, hx, hy;
      bool air;
      if (lead_ball(G, t, x, y, air)) {
        PxBox b = box_of(x, y, 2 * s, 2 * s);
        // The trail and the shadow
        for (uint32_t back : {40u, 80u}) {
          int tx, ty;
          bool ta;
          if (t >= back && lead_ball(G, t - back, tx, ty, ta) && ta)
            b = box_join(b, box_of(tx, ty, 2 * s, 2 * s));
        }
        out[n++] = b;
        if (air)
          out[n++] = box_of(x, G.ground, 2 * s, s);
        if (t < 300)
          out[n++] = box_of(x, y + 2 * s, s, s);
      }
      if (club_at(G, t, px, py, hx, hy))
        out[n++] = box_join(span_box(px, py, hx, hy, s), box_of(hx - 2 * s, hy - s, 4 * s, 3 * s));
      break;
    }
    case AnimKind::GOLF_BIRDIE: {
      out[n++] = flag_box(G, 2 * s);
      int cx, cy, d;
      putt_ball(G, t, cx, cy, d);
      if (d > 0)
        out[n++] = box_of(cx - d / 2, cy - d / 2, d, d);
      if (t >= kPopMs && t < kPopEnd + 40)
        out[n++] = box_of(G.pin_x - 13 * s, G.cup_y - 8 * s, 27 * s, 14 * s);
      break;
    }
    case AnimKind::GOLF_WIN: {
      const Sprite &sp = kSprGolf[SPR_GOLF_TROPHY];
      int x, y;
      trophy_at(G, t, x, y);
      if (t < 1540 || (t >= 1700 && t < 2340))
        out[n++] = box_of(x, y, sp.w * G.cs, sp.h * G.cs);
      for (int k = 0; k < kSparks; k++) {
        int sx, sy;
        spark_at(G, t, k, sx, sy);
        if (t >= 1500)
          out[n++] = box_of(sx - 2 * s, sy - 2 * s, 4 * s + 1, 4 * s + 1);
      }
      break;
    }
    case AnimKind::RACE_PASS: {
      int xa, ya, xb, yb;
      pass_cars(G, t, xa, ya, xb, yb);
      out[n++] = box_join(car_box(G, xa, ya), streak_box(G, xa, ya));
      out[n++] = box_join(car_box(G, xb, yb), streak_box(G, xb, yb));
      break;
    }
    case AnimKind::RACE_WIN: {
      if (!G.open) {
        out[n++] = dn_car_box(G, dn_pose(G, t));
        if (t <= kSpinMs + kWinMs)
          out[n++] = marks_box(G, t);
        n += puff_groups(G, t, out + n);
        // Overlapping smoke joins, drawn once
        for (int i = 0; i < n; i++)
          for (int j = i + 1; j < n; j++)
            if (box_overlap(out[i], out[j])) {
              out[i] = box_join(out[i], out[j]);
              out[j] = out[--n];
              j = i;
            }
        for (int k = 0; k < clusters(G); k++)
          out[n++] = cluster_box(G, t, k);
        break;
      }
      out[n++] = checker_box(G);
      if (t < kBurnMs + 60)
        out[n++] = car_box(G, win_car_x(G), G.near);
      out[n++] = smoke_box(G, t);
      for (int k = 0; k < clusters(G) && n < kSceneBoxes; k++)
        out[n++] = cluster_box(G, t, k);
      break;
    }
    case AnimKind::RACE_START: {
      // A lamp change, then LIGHTS OUT's line, for 200 ms
      if (t < 34 || lamps_lit(t) != lamps_lit(t > kWinMs ? t - kWinMs : 0))
        out[n++] = lights_box(G);
      if (t >= kOutMs && t < kOutMs + kWinMs)
        out[n++] = box_of(G.w / 2 - 24 * s, 0, 48 * s, 7 * s);
      int xa, xb;
      start_cars(G, t, xa, xb);
      const bool trail = t > kGoMs + 100;
      out[n++] = trail ? box_join(car_box(G, xa, G.near), streak_box(G, xa, G.near)) : car_box(G, xa, G.near);
      out[n++] = trail ? box_join(car_box(G, xb, G.far), streak_box(G, xb, G.far)) : car_box(G, xb, G.far);
      break;
    }
    case AnimKind::RACE_FLAG:
      out[n++] = wave_box(G);
      break;
    default:
      break;
  }
  int m = 0;
  const PxBox all{0, 0, (int16_t) G.w, (int16_t) G.h};
  for (int i = 0; i < n; i++) {
    const PxBox b = box_clip(out[i], all);
    if (!b.empty())
      out[m++] = b;
  }
  return m;
}

void course_draw(Px565 &p, const Scene &sc, uint32_t t) {
  const Geo G = geo(sc);
  const int s = G.s;
  p.mirror = false;
  if (sc.args.kind == AnimKind::RACE_WIN && !G.open) {
    draw_donut(p, sc, G, t);
    draw_confetti(p, G, t);
    return;
  }
  const PxBox c = box_clip(p.clip, PxBox{0, 0, p.w, p.h});
  for (int y = c.y; y < c.y + c.h; y++)
    for (int x = c.x; x < c.x + c.w; x++)
      p.px[y * p.stride + x] = rgb565(bg_rgb(sc, G, x, y));
  switch (sc.args.kind) {
    case AnimKind::GOLF_LEAD: {
      draw_flag(p, G, t, s, 900);
      int px, py, hx, hy, x, y;
      bool air;
      if (lead_ball(G, t, x, y, air)) {
        if (t < 300)
          p.fill(x, y + 2 * s, s, s, rgb565(0xD8D8D8));  // the tee peg
        if (air) {
          p.fill(x, G.ground, 2 * s, s, rgb565(0x184A22));
          for (uint32_t back : {80u, 40u}) {
            int tx, ty;
            bool ta;
            if (t >= back && lead_ball(G, t - back, tx, ty, ta) && ta)
              p.fill(tx + s / 2, ty + s / 2, s, s, rgb565(back == 80 ? 0x4A4A4A : 0x8A8A8A));
          }
        }
        draw_ball(p, x, y, 2 * s);
      }
      if (club_at(G, t, px, py, hx, hy)) {
        draw_line(p, px, py, hx, hy, s, rgb565(0xB4B4B4));
        p.fill(hx - 2 * s, hy - s, 4 * s, 2 * s, rgb565(0x5A5A62));
      }
      break;
    }
    case AnimKind::GOLF_BIRDIE: {
      const bool shake = t >= kPopMs && t < kPopMs + 700;
      draw_flag(p, G, t, shake ? 2 * s : s, shake ? 240 : 1000);
      int cx, cy, d;
      putt_ball(G, t, cx, cy, d);
      if (d > 0)
        draw_ball(p, cx - d / 2, cy - d / 2, d);
      if (t >= kPopMs && t < kPopEnd)
        for (int k = 0; k < 6; k++) {
          int x, y;
          pop_at(G, t, k, x, y);
          p.fill(x, y, s, s, rgb565(mixc(kSpark, 0x3EA84C, (int) (256 * phase(t, kPopMs, kPopEnd)))));
        }
      break;
    }
    case AnimKind::GOLF_WIN: {
      draw_trophy(p, G, t);
      for (int k = 0; k < kSparks; k++) {
        int x, y;
        const int r = spark_at(G, t, k, x, y);
        if (r > 0)
          draw_spark(p, x, y, r, s);
      }
      break;
    }
    case AnimKind::RACE_PASS: {
      int xa, ya, xb, yb;
      pass_cars(G, t, xa, ya, xb, yb);
      const int frame = (int) (t / 60);
      // The far lane first
      const bool b_far = yb < ya;
      for (int k = 0; k < 2; k++) {
        const bool b = (k == 0) == b_far;
        draw_streaks(p, G, b ? xb : xa, b ? yb : ya, t, b ? 7 : 3);
        draw_car(p, G, b ? xb : xa, b ? yb : ya, b ? lead_rgb(sc, kCarB) : other_rgb(sc, kCarA), frame + k);
      }
      break;
    }
    case AnimKind::RACE_WIN: {
      draw_checker(p, G, t);
      draw_smoke(p, sc, G, t);
      draw_car(p, G, win_car_x(G), G.near, lead_rgb(sc, kCarWin), t < kBurnMs ? (int) (t / 50) : 0);
      draw_confetti(p, G, t);
      break;
    }
    case AnimKind::RACE_START: {
      draw_lights(p, G, t);
      int xa, xb;
      start_cars(G, t, xa, xb);
      const int frame = t > kGoMs ? (int) (t / 50) : 0;
      if (t > kGoMs + 150) {
        draw_streaks(p, G, xb, G.far, t, 7);
        draw_streaks(p, G, xa, G.near, t, 3);
      }
      draw_car(p, G, xb, G.far, other_rgb(sc, kCarA), frame);
      draw_car(p, G, xa, G.near, lead_rgb(sc, kCarB), frame + 1);
      break;
    }
    case AnimKind::RACE_FLAG:
      draw_wave(p, sc, G, t);
      break;
    default:
      break;
  }
}

CoursePose course_pose(const Scene &sc, uint32_t t) {
  const Geo G = geo(sc);
  CoursePose r;
  switch (sc.args.kind) {
    case AnimKind::GOLF_LEAD: {
      int x, y;
      bool air;
      r.shown = lead_ball(G, t, x, y, air);
      r.x = (int16_t) x;
      r.y = (int16_t) y;
      r.x2 = (int16_t) G.pin_x;
      break;
    }
    case AnimKind::GOLF_BIRDIE: {
      int x, y, d;
      putt_ball(G, t, x, y, d);
      r.shown = d > 0;
      r.x = (int16_t) x;
      r.y = (int16_t) y;
      r.x2 = (int16_t) G.pin_x;
      break;
    }
    case AnimKind::GOLF_WIN: {
      int x, y;
      trophy_at(G, t, x, y);
      r.shown = y < G.h;
      r.x = (int16_t) x;
      r.y = (int16_t) y;
      break;
    }
    case AnimKind::RACE_PASS: {
      int xa, ya, xb, yb;
      pass_cars(G, t, xa, ya, xb, yb);
      r.shown = true;
      r.x = (int16_t) xb;
      r.y = (int16_t) yb;
      r.x2 = (int16_t) xa;
      break;
    }
    case AnimKind::RACE_WIN:
      r.shown = true;
      r.x = (int16_t) win_car_x(G);
      r.y = (int16_t) G.near;
      if (!G.open) {
        const Pose P = dn_pose(G, t);
        r.x = (int16_t) lroundf(P.cx);
        r.y = (int16_t) lroundf(P.cy);
        r.deg = (int16_t) lroundf(spun(t) * 360 / kTau);
      }
      break;
    case AnimKind::RACE_START: {
      int xa, xb;
      start_cars(G, t, xa, xb);
      r.shown = lamps_lit(t) > 0;
      r.x = (int16_t) xa;
      r.y = (int16_t) G.near;
      r.x2 = (int16_t) xb;
      break;
    }
    case AnimKind::RACE_FLAG: {
      const PxBox b = wave_box(G);
      r.shown = true;
      r.x = b.x;
      r.y = b.y;
      r.x2 = (int16_t) (b.x + b.w);
      break;
    }
    default:
      break;
  }
  return r;
}

}  // namespace espn
