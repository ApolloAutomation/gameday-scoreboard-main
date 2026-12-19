// The Flight Tracker's moving sky (sky.h): drawn for this project.
#include "sky.h"

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif

#include <cmath>
#include <cstring>

#include "flights.h"

namespace espn {

namespace {

using flights::PlaneKind;
using flights::PlaneMotion;
using flights::PlaneSprite;

// The seed and slot k stirred into 32 bits
uint32_t stir(uint32_t seed, uint32_t k) {
  uint32_t x = seed ^ (k * 0x9E3779B9u);
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

// From the seed for slot k: 0 to n - 1.
uint32_t pick(uint32_t seed, uint32_t k, uint32_t n) { return n > 1 ? stir(seed, k) % n : 0; }

// The tail's row: the leftmost ink below the fin's top third.
int tail_row(const PlaneSprite &sp) {
  int row = 0, left = sp.w;
  for (int y = sp.h / 3; y < sp.h; y++)
    for (int x = 0; x < left; x++)
      if (flights::sprite_px(sp, x, y) != 0) {
        left = x;
        row = y;
        break;
      }
  return row;
}

// A propeller pixel's turn: all, the middle, the tips, the middle.
bool prop_on(const PlaneSprite &sp, const flights::PropSpot &ps, int y, uint32_t frame) {
  int n = 0, j = 0;
  for (int r = ps.y0; r <= ps.y1; r++)
    if (flights::sprite_px(sp, ps.x, r) == flights::kArtDetail) {
      if (r < y)
        j++;
      n++;
    }
  if (frame == 0)
    return true;
  if (frame == 2)
    return j == 0 || j == n - 1;
  return n % 2 ? j == n / 2 : j == n / 2 - 1 || j == n / 2;
}

const uint8_t kRotorHalfs[4] = {9, 6, 3, 6};
// Birds glide a pixel this often
const uint32_t kBirdMs = 250;

// The sun's elevations the sky's colors are keyed at
const int8_t kElev[7] = {-18, -9, -3, 0, 6, 15, 45};
// Zenith, mid, low and horizon at each, evening side
const uint8_t kEve[7][4][3] = {
    {{2, 4, 24}, {4, 8, 36}, {6, 14, 52}, {12, 24, 72}},
    {{4, 6, 32}, {16, 12, 56}, {56, 20, 72}, {120, 40, 60}},
    {{6, 12, 52}, {48, 22, 88}, {164, 44, 64}, {236, 104, 32}},
    {{10, 24, 84}, {88, 40, 104}, {224, 76, 44}, {255, 160, 36}},
    {{8, 48, 124}, {36, 84, 156}, {204, 128, 72}, {255, 190, 64}},
    {{6, 58, 148}, {16, 88, 168}, {44, 122, 184}, {96, 158, 200}},
    {{2, 54, 158}, {8, 82, 178}, {26, 114, 194}, {66, 148, 210}},
};
// Morning's low and horizon, keys 1 to 4
const uint8_t kMorn[4][2][3] = {
    {{48, 20, 80}, {112, 44, 84}},
    {{150, 52, 96}, {232, 112, 96}},
    {{214, 92, 96}, {255, 170, 110}},
    {{190, 130, 110}, {255, 200, 120}},
};
// Under cloud the sky leans to these
const int8_t kSlateElev[4] = {-18, -9, 6, 15};
const uint32_t kSlate[4] = {0x0A0E22, 0x383254, 0x383254, 0x34507E};
// Each scenery's land and its lit top by day
const uint32_t kLandDay[5][2] = {
    {0x0A4014, 0x247424}, {0x1E2C54, 0x46608C}, {0x283048, 0x404C68}, {0x0A4014, 0x247424}, {0x0E3C10, 0x3C8228}};
const uint32_t kLandDusk = 0x1A0A28, kRimDusk = 0x3C1838, kRimNight = 0x0A0E28, kFarNight = 0x080A1E;
const uint32_t kLamp = 0xFF9628, kWindow = 0xFFAA28, kMast = 0xDC1E14;
const uint8_t kBayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
// Scenery columns start here, clear of zero
const uint32_t kWorld = 0x40000000u;

int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// a toward b by t of 256, each channel
uint32_t mix(uint32_t a, uint32_t b, int t) {
  const uint32_t u = (uint32_t) (256 - t), v = (uint32_t) t;
  return ((((a & 0xFF00FF) * u + (b & 0xFF00FF) * v) >> 8) & 0xFF00FF) |
         ((((a & 0x00FF00) * u + (b & 0x00FF00) * v) >> 8) & 0x00FF00);
}

uint32_t rgb_of(const uint8_t c[3]) { return ((uint32_t) c[0] << 16) | ((uint32_t) c[1] << 8) | c[2]; }

// RGB565 an LED lights: channels off or 8 up.
// d the dither step, 0 to 15; 8 rounds.
uint16_t enc(uint32_t c, int d) {
  const int r = (int) ((c >> 16) & 255), g = (int) ((c >> 8) & 255), b = (int) (c & 255);
  int r5 = r < 8 ? 0 : ((r * 498 >> 8) + d) >> 4, g6 = g < 8 ? 0 : ((g * 1012 >> 8) + d) >> 4;
  int b5 = b < 8 ? 0 : ((b * 498 >> 8) + d) >> 4;
  if (r >= 8 && r5 < 1)
    r5 = 1;
  if (g >= 8 && g6 < 2)
    g6 = 2;
  if (b >= 8 && b5 < 1)
    b5 = 1;
  return (uint16_t) ((r5 > 31 ? 31 : r5) << 11 | (g6 > 63 ? 63 : g6) << 5 | (b5 > 31 ? 31 : b5));
}

uint32_t dec(uint16_t c) {
  const uint32_t r = c >> 11, gr = (c >> 5) & 63, b = c & 31;
  return ((r << 3 | r >> 2) << 16) | ((gr << 2 | gr >> 4) << 8) | (b << 3 | b >> 2);
}

// One paint's scene; the loop alone paints
struct Scene {
  uint32_t stop[4];  // zenith, mid, low, horizon
  uint32_t near, rim, home;
  uint16_t *px;
  int16_t w, h, stride, hy, amp, gx;
  int16_t bx0, by0, bx1, by1;  // the plane's box, 2 px round
  int32_t fade;  // the glow's falloff a column, of 65536
  int8_t elev;
  uint8_t land, floor;
  bool glow, fog;
};
Scene g;

uint16_t &at(int x, int y) { return g.px[y * g.stride + x]; }
bool inside(int x, int y) { return x >= 0 && y >= 0 && x < g.w && y < g.h; }
// The pixel toward c by t of 256
void blend(int x, int y, uint32_t c, int t) {
  if (inside(x, y))
    at(x, y) = enc(mix(dec(at(x, y)), c, t), 8);
}

// b's keys at elev into out, n of them
int key_at(const int8_t *keys, int n, int elev, int &t) {
  int i = 0;
  while (i < n - 2 && elev >= keys[i + 1])
    i++;
  t = clampi((elev - keys[i]) * 256 / (keys[i + 1] - keys[i]), 0, 256);
  return i;
}

uint32_t sky_key(int i, int j, bool am) {
  return rgb_of(am && j >= 2 && i >= 1 && i <= 4 ? kMorn[i - 1][j - 2] : kEve[i][j]);
}

// Smoothstepped value noise, 0 to 255, wl columns a wave
int vnoise(uint32_t k, uint32_t wx, int wl) {
  const uint32_t i = wx / (uint32_t) wl;
  const int a = (int) pick(g.home, k * 4099u + i, 256), b = (int) pick(g.home, k * 4099u + i + 1, 256);
  int u = (int) (wx % (uint32_t) wl) * 256 / wl;
  u = u * u * (768 - 2 * u) >> 16;
  return a + (b - a) * u / 256;
}

// A length at 21 rows, grown with the box
int grown(int n) { return g.h > 21 ? n * g.h / 21 : n; }

// Rows the near land rises over its base at wx
int near_h(uint32_t wx) {
  const int amp = g.amp;
  switch (g.land) {
    case 1: {
      const int n = vnoise(3, wx, grown(16)), ridged = 255 - (2 * n > 255 ? 2 * n - 255 : 255 - 2 * n);
      return (amp * (200 * ridged + 56 * vnoise(4, wx, grown(5))) + 32768) >> 16;
    }
    case 2: {
      // Blocks 3 to 6 wide, taller downtown
      const int k = grown(1), cw = 6 * k;
      const uint32_t c = wx / (uint32_t) cw;
      if ((int) (wx % (uint32_t) cw) >= (3 + (int) pick(g.home, 9000 + c, 4)) * k)
        return 1;
      const int e = vnoise(5, c * (uint32_t) cw, grown(44));
      return 2 + (amp * 5 / 4 - 2) * (96 + e * 200 / 256) * (130 + (int) pick(g.home, 9100 + c, 127)) / (296 * 256);
    }
    case 3: {
      // A headland over two fifths of the shore
      const int n = vnoise(6, wx, grown(48));
      return n <= 150 ? 0 : 1 + (amp * (n - 150) * (160 + vnoise(7, wx, grown(7))) >> 15);
    }
    case 4: {
      // Flat, a tree every 30 to 50 columns
      const int k = grown(1), cw = 40 * k;
      const int f = (int) (wx % (uint32_t) cw) - (int) pick(g.home, 9900 + wx / (uint32_t) cw, (uint32_t) (20 * k));
      const int tree = f < 0 || f >= 3 * k ? 0 : f / k == 1 ? 3 * k : 2 * k;
      return (vnoise(8, wx, grown(37)) > 150) + tree;
    }
    default: {
      const int n = (166 * vnoise(1, wx, grown(9)) + 90 * vnoise(2, wx, grown(4))) >> 8;
      return (amp * clampi((n - 56) * 2, 0, 255) + 128) >> 8;
    }
  }
}

// The far ridge's rows, hazed behind the near land
int far_h(uint32_t wx) {
  if (g.h < 21)
    return 0;
  const int n = (166 * vnoise(11, wx, grown(20)) + 90 * vnoise(12, wx, grown(9))) >> 8;
  const int amp = g.land == 1 ? g.amp * 3 / 2 : g.amp;
  return amp / 3 + (amp * n >> 8);
}

// A sky row's color by the sun, and far off
void sky_row(int y, uint32_t &sun, uint32_t &far) {
  const int span = g.hy > 1 ? g.hy - 1 : 1, f = y >= span ? 256 : y * 256 / span;
  const int i = f < 115 ? 0 : f < 200 ? 1 : 2;
  static const int16_t kAt[4] = {0, 115, 200, 256};
  sun = mix(g.stop[i], g.stop[i + 1], (f - kAt[i]) * 256 / (kAt[i + 1] - kAt[i]));
  // Away from the sun the warm rows cool
  far = g.glow && i > 0 ? g.stop[1] : sun;
  // Never past the plane's white, up high
  const int cap = f < 200 ? 200 : 255;
  for (uint32_t *c : {&sun, &far}) {
    if (g.fog && y >= g.h / 2)
      *c = mix(*c, g.stop[3], 128);
    int r = (int) (*c >> 16), gr = (int) ((*c >> 8) & 255), b = (int) (*c & 255);
    r = r > cap ? cap : r;
    gr = gr > cap ? cap : gr;
    b = b > cap ? cap : b < g.floor ? g.floor : b;
    *c = ((uint32_t) r << 16) | ((uint32_t) gr << 8) | (uint32_t) b;
  }
}

// The row's color at a column, the glow fading
uint32_t sky_col(uint32_t sun, uint32_t far, int x) {
  if (sun == far)
    return sun;
  const int d = x > g.gx ? x - g.gx : g.gx - x;
  return mix(sun, far, clampi((d - g.w / 4) * g.fade >> 8, 0, 256));
}

// The sky's color at a pixel, weather and glow in
uint32_t sky_at(int x, int y) {
  uint32_t sun, far;
  sky_row(y, sun, far);
  return sky_col(sun, far, x);
}

// Stops, land colors and sizes for this box
void scene_setup(const AppSky &s, uint16_t *px, int w, int h, int stride) {
  const bool grey = s.cover >= 3 || s.fall != 0, am = (s.flags & kSkyAm) != 0;
  const int elev = s.elev;
  g.px = px;
  g.w = (int16_t) w;
  g.h = (int16_t) h;
  g.stride = (int16_t) stride;
  g.home = s.home;
  g.elev = s.elev;
  g.land = (uint8_t) ((s.flags >> kSkyLandShift) % 5);
  g.amp = (int16_t) ((3 * h + 8) / 16);
  g.hy = (int16_t) (h - (h / 8 < 2 ? 2 : h / 8));
  g.gx = (int16_t) (am ? w / 5 : w * 4 / 5);
  g.glow = !grey && elev < 20;
  g.fade = 512 * 256 / w;
  g.fog = s.fog != 0;
  // Dithered down, still 24 and 26 on the panel
  g.floor = grey ? 28 : 26;
  int t;
  const int i = key_at(kElev, 7, elev, t);
  int ts;
  const int k = key_at(kSlateElev, 4, elev, ts);
  const uint32_t slate = mix(kSlate[k], kSlate[k + 1], ts);
  for (int j = 0; j < 4; j++) {
    uint32_t c = mix(sky_key(i, j, am), sky_key(i + 1, j, am), t);
    if (grey)
      c = mix(mix(c, slate, s.fall != 0 ? 192 : 160), 0, s.fall != 0 ? 32 : 0);
    g.stop[j] = c;
  }
  // Day to dusk to night over 10 degrees each way
  const int lit = clampi(elev * 256 / 10, 0, 256), dark = clampi(-elev * 256 / 10, 0, 256);
  g.near = mix(mix(kLandDusk, kLandDay[g.land][0], lit), 0, dark);
  g.rim = mix(mix(kRimDusk, kLandDay[g.land][1], lit), kRimNight, dark);
  if (grey) {
    g.near = mix(g.near, slate, 96);
    g.rim = mix(g.rim, slate, 96);
  }
}

}  // namespace

uint32_t sky_seed(const char *hex, int64_t now) {
  return logo_key(hex, hex != nullptr ? strlen(hex) : 0) ^ (uint32_t) (now / 600);
}

namespace {

// The sine of the sun's elevation; ha its hour angle
float sun_sine(int32_t lat_e4, int32_t lon_e4, int64_t epoch, float &ha) {
  constexpr float kRad = 0.017453293f;
  // Days from J2000 in float: whole days, then the fraction
  const int64_t s = epoch - 946728000;
  const int64_t d = s / 86400 - (s % 86400 < 0 ? 1 : 0);
  const float f = (float) (s - d * 86400) / 86400.0f, n = (float) d + f;
  const float gm = fmodf(357.528f + 0.9856003f * n, 360.0f) * kRad;
  const float lam = (fmodf(280.460f + 0.9856474f * n, 360.0f) + 1.915f * sinf(gm) + 0.020f * sinf(2 * gm)) * kRad;
  const float eps = 23.439f * kRad;
  const float sd = sinf(eps) * sinf(lam), cd = sqrtf(1.0f - sd * sd);
  const float ra = atan2f(cosf(eps) * sinf(lam), cosf(lam));
  const float gmst = fmodf(280.46062f + 360.0f * f + 0.98564737f * n, 360.0f) * kRad;
  const float lat = (float) lat_e4 * 1e-4f * kRad;
  ha = gmst + (float) lon_e4 * 1e-4f * kRad - ra;
  return sinf(lat) * sd + cosf(lat) * cd * cosf(ha);
}

}  // namespace

bool sun_up(int32_t lat_e4, int32_t lon_e4, int64_t epoch) {
  float ha;
  // Above -0.833 degrees: its sine
  return sun_sine(lat_e4, lon_e4, epoch, ha) > -0.014538f;
}

int sun_elev(int32_t lat_e4, int32_t lon_e4, int64_t epoch, bool &rising) {
  float ha;
  const float sine = sun_sine(lat_e4, lon_e4, epoch, ha);
  rising = sinf(ha) < 0;
  return (int) lroundf(asinf(sine < -1 ? -1 : sine > 1 ? 1 : sine) * 57.29578f);
}

uint32_t sky_home(int32_t lat_e4, int32_t lon_e4) {
  if (lat_e4 == INT32_MIN)
    return 0;
  // A tenth of a degree: one view a home
  const int32_t la = (lat_e4 + 900500) / 1000, lo = (lon_e4 + 1800500) / 1000;
  return stir((uint32_t) la * 4001u + (uint32_t) lo, 77) | 1u;
}

uint8_t moon_phase(int64_t epoch) {
  // A new moon (2000-01-06 18:14 UTC), a month in seconds
  constexpr int64_t kNew = 947182440, kMonth = 2551443;
  int64_t age = (epoch - kNew) % kMonth;
  if (age < 0)
    age += kMonth;
  return (uint8_t) ((age * 8 + kMonth / 2) / kMonth % 8);
}

namespace {

// Sun, moon, scenery and n's weather into s
void sky_set(AppSky &s, const SkyNow &n, int32_t lat_e4, int32_t lon_e4, int64_t now) {
  bool rising;
  int elev;
  if (lat_e4 != INT32_MIN) {
    elev = sun_elev(lat_e4, lon_e4, now, rising);
  } else {
    // No home: the clock's hours, noon highest
    const struct tm tm = app_local(now);
    const int m = tm.tm_hour * 60 + tm.tm_min;
    rising = m < 720;
    elev = 50 - (m < 720 ? 720 - m : m - 720) * 50 / 360;
  }
  s.elev = (int8_t) clampi(elev, -30, 60);
  if (elev > 0)
    s.flags |= kSkyDay;
  if (rising)
    s.flags |= kSkyAm;
  s.home = sky_home(lat_e4, lon_e4);
  s.flags |= (uint8_t) ((s.home % 5) << kSkyLandShift);
  s.cover = n.cover;
  s.fall = n.fall;
  s.fog = n.fog;
  s.wind = n.wind;
  s.storm = n.storm;
  s.rate = n.rate;
  s.ground = (uint8_t) ((n.ground & 3) | sky_season(lat_e4, app_local(now).tm_mon) << 6);
  s.moon = moon_phase(now);
}

}  // namespace

uint8_t sky_season(int32_t lat_e4, int month) {
  // Near the equator: always summer
  if (lat_e4 == INT32_MIN || (lat_e4 > -230000 && lat_e4 < 230000))
    return 1;
  const int m = lat_e4 < 0 ? (month + 6) % 12 : month;
  return (uint8_t) (m < 2 || m == 11 ? 3 : (m - 2) / 3);
}

void sky_fill(AppSky &s, const char *hex, int32_t lat_e4, int32_t lon_e4, int64_t now) {
  s.seed = sky_seed(hex, now);
  s.flags = app_env().still ? kSkyStill : 0;
  SkyNow n;
  const App *wx = app_slots().get(Display::WEATHER);
  if (wx != nullptr && wx->sky(now, n)) {
    s.flags |= kSkyWx;
  } else {
    n.cover = (uint8_t) pick(s.seed, 200, 3);
    n.wind = pick(s.seed, 201, 4) == 0;
  }
  sky_set(s, n, lat_e4, lon_e4, now);
}

void sky_weather(AppSky &s, const SkyNow &n, int32_t lat_e4, int32_t lon_e4, int64_t now) {
  s.flags = (uint8_t) ((app_env().still ? kSkyStill : 0) | kSkyWx);
  sky_set(s, n, lat_e4, lon_e4, now);
  // Steady clouds and stars: the home's
  s.seed = stir(s.home, 0x57A7);
  s.scene = kSkyWeather;
}

void sky_plane_at(const AppSky &s, const PlaneSprite &sp, uint32_t t, int &x, int &y) {
  const int sc = s.scale < 1 ? 1 : s.scale;
  x = (s.w / sc - sp.w) / 2;
  y = (s.h / sc - sp.h) / 2;
  // A slow wave up and down, given room
  const PlaneMotion m = flights::plane_motion((PlaneKind) s.kind);
  const int room = s.h / sc - sp.h - 2;
  const int amp = m == PlaneMotion::STILL || room < 2 ? 0 : room < 6 ? 1 : 2;
  // Up a quarter of the land, clear of the ridge
  const int lift = ((s.h / 8 < 2 ? 2 : s.h / 8) + (3 * s.h + 8) / 16) / 4 / sc;
  y -= lift < y - amp ? lift : y - amp > 0 ? y - amp : 0;
  if (amp == 0)
    return;
  const uint32_t per = m == PlaneMotion::JET ? 8000 : m == PlaneMotion::PROP ? 7000 : 6000;
  const float a = 6.2831853f * (float) (t % per) / (float) per;
  y += (int) lroundf(amp * sinf(a));
}

namespace {

// The gradient, then sun or moon, stars and clouds
void paint_sky(const AppSky &s, uint32_t t) {
  const int W = g.w, H = g.h, hy = g.hy, elev = g.elev;
  const uint32_t seed = s.seed;
  const bool grey = s.cover >= 3 || s.fall != 0;
  for (int y = 0; y < H; y++) {
    uint32_t sun, far;
    sky_row(y, sun, far);
    // One color across: its four dither steps, once
    uint16_t flat[4];
    for (int k = 0; k < 4 && sun == far; k++)
      flat[k] = enc(sun, kBayer[(y & 3) * 4 + k]);
    for (int x = 0; x < W; x++)
      at(x, y) = sun == far ? flat[x & 3] : enc(sky_col(sun, far, x), kBayer[(y & 3) * 4 + (x & 3)]);
  }
  const int tall = H >= 40;
  if (grey) {
    // A scalloped deck, a step lighter
    const int deep = tall ? H / 8 : 2;
    for (int x = 0; x < W; x++)
      for (int y = 0, n = 1 + (vnoise(20, kWorld + (uint32_t) x + t / 1600, grown(7)) * deep >> 8); y < n; y++)
        blend(x, y, 0x98A4BC, 56);
    return;
  }
  // The sun's disc, where the box is tall
  if (tall && elev > -2) {
    // At the top by 25 degrees
    const int r = 4;
    int sx = g.gx, sy = hy - 1 - (elev < 25 ? elev : 25) * (hy - 2 - r) / 25;
    auto hits = [&]() { return sx + r >= g.bx0 && sx - r <= g.bx1 && sy + r >= g.by0 && sy - r <= g.by1; };
    // Clear of the plane: edge, then below or above
    if (hits())
      sx = g.gx < W / 2 ? r + 1 : W - 2 - r;
    if (hits())
      sy = g.by1 + 1 + r <= hy - 1 ? g.by1 + 1 + r : g.by0 - 1 - r;
    if (!hits() && sy >= r)
      for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
          if (x * x + y * y <= r * r + 1 && inside(sx + x, sy + y))
            at(sx + x, sy + y) = enc(elev < 8 ? 0xFFD66E : 0xFFECAA, 8);
  }
  // Stars and the moon come in below the horizon
  const int night = clampi((-elev - 3) * 32, 0, 256);
  if (night > 0) {
    const int n = clampi(W * hy / 60, 4, 40);
    for (int k = 0; k < n; k++) {
      const int x = (int) pick(seed, 100 + k, (uint32_t) W), y = (int) pick(seed, 200 + k, (uint32_t) (hy * 3 / 4));
      const uint32_t per = 5000 + pick(seed, 300 + k, 2001);
      int v = (70 + (int) pick(seed, 500 + k, 110)) * night >> 8;
      v = v * (256 - 160 * y / hy) >> 8;
      // A short dip, a step down
      if (t != 0 && (t + pick(seed, 400 + k, per)) % per < 400)
        v = v * 3 / 4;
      if (s.cover >= 2)
        v = v * 5 / 8;
      const uint32_t was = dec(at(x, y));
      if (v >= 40 && v > (int) (was & 255))
        at(x, y) = enc(((uint32_t) v << 16) | ((uint32_t) v << 8) | (uint32_t) (v > 200 ? 255 : v + 24), 8);
    }
    const uint8_t ph = s.moon & 7;
    if (ph != 0) {
      Px565 p;
      p.px = g.px;
      p.w = g.w;
      p.h = g.h;
      p.stride = g.stride;
      p.clip = PxBox{0, 0, g.w, g.h};
      // Away from the tail, or from the glow
      const int mx = s.kind != 0 ? (s.flip ? 2 : W - 7) : g.gx > W / 2 ? 2 : W - 7;
      uint16_t pal[16] = {};
      pal[5] = enc(mix(sky_at(mx, 2), 0xD8D4B0, night), 8);
      px_sprite(p, kSprSky[ph == 1 || ph == 7 ? SPR_SKY_CRESCENT : ph == 2 || ph == 6 ? SPR_SKY_HALF : SPR_SKY_FULL], mx,
                1, pal, 1, ph > 4);
    }
  }
  // Thin streaks of cloud, lit from the horizon when low
  const uint32_t tint = elev < -6 ? 0x282C48 : elev < 8 ? g.stop[3] : 0xE8ECF0;
  const int th = tall ? 2 : 1;
  for (int i = 0, n = s.cover == 0 ? 0 : s.cover == 1 ? 2 : 3 + (int) pick(seed, 3, 2); i < n; i++) {
    const int len = clampi(W * (40 + (int) pick(seed, 50 + i, 50)) >> 9, 3, 40), span = W + 2 * len;
    const int drift = (int) (t / (uint32_t) (H > 21 ? 1600 * 21 / H : 1600));
    const int slot = i * span / n + (int) pick(seed, 55 + i, (uint32_t) (span / n));
    const int cx = ((slot + (s.flip ? drift : -drift)) % span + span) % span - len;
    const int cy = 1 + (int) pick(seed, 60 + i, (uint32_t) (hy * 2 / 5 > th ? hy * 2 / 5 - th : 1));
    for (int j = 0; j < th; j++) {
      const int lj = j == th - 1 ? len : len / 2;
      for (int x = -lj; x <= lj; x++)
        blend(cx + x, cy + j, tint, 128 - 96 * x * x / (lj * lj));
    }
  }
}

// Ridges, water, buildings and their lights
void paint_land(const AppSky &s, uint32_t t) {
  const int W = g.w, H = g.h, hy = g.hy;
  const int step = H > 21 ? H : 21;
  const uint32_t sn = t * (uint32_t) step / (800 * 21), sf = t * (uint32_t) step / (2400 * 21);
  const bool grey = s.cover >= 3 || s.fall != 0;
  const int lamp = clampi((2 - g.elev) * 256 / 6, 0, 256), dark = clampi(-g.elev * 256 / 10, 0, 256);
  // Windows a fifth of the box apart, or a third
  const uint32_t gap = (uint32_t) (H < 21 ? W / 3 : W / 5), mw = 2 * (uint32_t) W;
  for (int x = 0; x < W; x++) {
    const uint32_t wn = kWorld + (uint32_t) x + (s.flip ? 0u - sn : sn), wf = kWorld + (uint32_t) x + (s.flip ? 0u - sf : sf);
    const int hn = near_h(wn), top = hy - hn, ftop = hy - far_h(wf);
    const bool water = g.land == 3 && hn == 0;
    const uint32_t hz = sky_at(x, hy - 1);
    const uint32_t far = mix(mix(g.near, hz, 128), kFarNight, dark);
    for (int y = ftop < top ? ftop : top; y < H; y++) {
      if (y < 0)
        continue;
      uint32_t c;
      if (water && y >= hy) {
        // The sky above, upside down and darker
        c = mix(dec(at(x, hy - 1 - (y - hy) < 0 ? 0 : hy - 1 - (y - hy))), 0, 64);
        // Low sun's glitter, sliding with the land
        const int d = x > g.gx ? x - g.gx : g.gx - x;
        if (!grey && g.elev > -6 && g.elev < 15 && ((y - hy) & 1) == 0 && d < W / 6 &&
            pick(s.home, wn * 131u + (uint32_t) y + 7000, 4) == 0)
          c = mix(c, hz, 160);
        if ((c & 255) < 16)
          c |= 16;
      } else if (y >= top) {
        c = y == top ? g.rim : g.near;
      } else {
        c = far;
      }
      if (g.fog && y >= H / 2)
        c = mix(c, g.stop[3], 128);
      at(x, y) = enc(c, kBayer[(y & 3) * 4 + (x & 3)]);
    }
    if (lamp == 0 || water || hn + (H - hy) < 2)
      continue;
    const int rows = hn + (H - hy) - 1;
    if (g.land == 2) {
      // Lit windows; few where the box is small
      if (H >= 40) {
        // On a two-pixel grid, buildings only
        const uint32_t o = wn % (6 * (uint32_t) grown(1));
        if (hn >= 3 && (o & 1) == 1 && near_h(wn + 1) >= 3)
          for (int y = top + 2; y < hy; y += 2)
            if (pick(g.home, 8000 + wn * 57 + (uint32_t) (y - top), 3) == 0)
              blend(x, y, kWindow, lamp);
      } else if (wn % gap == pick(g.home, 8100 + wn / gap, gap / 2)) {
        blend(x, top + 1 + (int) pick(g.home, 8150 + wn, (uint32_t) rows), kWindow, lamp);
      }
      // One red mast light, a second on and off
      if (hn >= 2 && wn % mw == pick(g.home, 8400 + wn / mw, mw / 2) && (t / 1000 & 1) == 0)
        blend(x, top, kMast, lamp);
    } else if (wn % 24 == pick(g.home, 8200 + wn / 24, 8)) {
      blend(x, top + 1 + (int) pick(g.home, 8300 + wn, (uint32_t) rows), kLamp, lamp);
    }
  }
}

// A fairway, a green, its flag; balls now and then
void paint_green(const AppSky &s, uint32_t t) {
  const int W = g.w, H = g.h, hy = g.hy;
  const int lit = clampi(g.elev * 256 / 10, 0, 256), dark = clampi(-g.elev * 256 / 10, 0, 256);
  // Night keeps each colour's hue, moonlit
  auto shade = [&](uint32_t day) { return mix(mix(mix(day, 0x1A0A28, 160), day, lit), mix(day, 0x000814, 150), dark); };
  const uint32_t trees = shade(0x0E3A1C), fair_a = shade(0x2C8A3C), fair_b = shade(0x257836), green = shade(0x4CC45A);
  const int gx = W * 3 / 4, gy = H - (H / 8 < 2 ? 2 : H / 8), rx = W / 6 < 4 ? 4 : W / 6, ry = H / 10 < 2 ? 2 : H / 10;
  const int k = H >= 32 ? 2 : 1;
  for (int x = 0; x < W; x++) {
    const int th = k * (1 + (int) pick(g.home, 9500 + (uint32_t) (x / (2 * k)), 3));
    for (int y = hy - th; y < H; y++) {
      if (y < 0)
        continue;
      uint32_t c;
      if (y < hy) {
        c = trees;
      } else {
        const int dx = x - gx, dy = y - gy;
        const bool on = dx * dx * ry * ry + dy * dy * rx * rx <= rx * rx * ry * ry;
        c = on ? green : (x / (6 * k)) & 1 ? fair_a : fair_b;
        c = mix(c, trees, clampi((hy + 4 * k - y) * 256 / (4 * k), 0, 200));
      }
      at(x, y) = enc(c, kBayer[(y & 3) * 4 + (x & 3)]);
    }
  }
  // The pin, its cup and its pennant
  const int ph = clampi(H * 2 / 5, 6, 22), top = gy - ph;
  for (int y = top; y < gy; y++)
    blend(gx, y, 0xE8E8E8, 256);
  blend(gx - 1, gy, 0x080808, 256);
  blend(gx, gy, 0x080808, 256);
  const int fw = clampi(H / 7, 3, 7), fh = fw * 2 / 3 < 2 ? 2 : fw * 2 / 3;
  for (int c = 0; c < fw; c++) {
    const int amp = 1 + H / 32;
    const int dy = (int) lroundf(sinf(6.2831853f * (float) (t % 1200) / 1200 - c * 0.9f) * amp * (c + 1) / fw);
    for (int r = 0; r < fh - c * fh / (2 * fw); r++)
      blend(gx + 1 + c, top + dy + r, r == fh - 1 ? 0xA01818 : 0xE02424, 256);
  }
  // Every 12 s a ball flies in and rolls
  const uint32_t q = (t + 6000) % 12000, n = (t + 6000) / 12000;
  const int land = gx - rx + (int) pick(s.seed, 300 + n, (uint32_t) rx);
  const int stop = gx - 2 - (int) pick(s.seed, 400 + n, 3);
  int bx, by = gy;
  if (q < 1400) {
    const float u = (float) q / 1400;
    bx = -2 + (int) lroundf((land + 2) * u);
    by = gy - (int) lroundf((gy - hy / 2) * 4 * u * (1 - u));
  } else if (q < 1800) {
    const float u = (float) (q - 1400) / 400;
    bx = land + (int) lroundf((stop - land) / 2.0f * u);
    by = gy - (int) lroundf(ry * 2 * 4 * u * (1 - u));
  } else {
    const float u = q < 2800 ? (float) (q - 1800) / 1000 : 1;
    bx = land + (stop - land) / 2 + (int) lroundf((stop - land - (stop - land) / 2) * (1 - (1 - u) * (1 - u)));
  }
  for (int j = 0; j < k; j++)
    for (int i = 0; i < k; i++)
      blend(bx + i, by - k + j, 0xF4F4F4, 256);
}

}  // namespace

// A stadium-shaped track, its cars drafting round
void oval_paint(Px565 &out, const AppSky &s, uint32_t t) {
  const int W = out.w, H = out.h;
  const bool day = (s.flags & kSkyDay) != 0;
  const int b = (W < H ? W : H) / 2 - 1, cx = W / 2, cy = H / 2, half = W / 2 - 1 - b > 0 ? W / 2 - 1 - b : 0;
  const int tw = clampi(b / 3, 3, 8);
  const int start = cx + half / 3;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      // Distance from the track's middle line
      const int sx = x < cx - half ? cx - half : x > cx + half ? cx + half : x;
      const float d = sqrtf((float) ((x - sx) * (x - sx) + (y - cy) * (y - cy)));
      uint32_t c;
      if (d > b + 0.5f)
        c = day ? 0x0C2A12 : 0x06160A;
      else if (d > b - 0.5f)
        c = 0xC8C8C8;
      else if (d > b - tw)
        c = x >= start && x < start + 2 && y > cy && ((y + x) & 1) ? 0xF0F0F0 : 0x3A3A40;
      else if (d > b - tw - 1)
        c = 0x7A7A7A;
      else
        c = day ? 0x1E6A2A : 0x14481C;
      out.px[y * out.stride + x] = rgb565(c);
    }
  // Six cars, a lap each 6 s, drafting
  static const uint32_t kCars[6] = {0xF0B020, 0x2F6FD0, 0xE04A20, 0xF0F0F0, 0x30B050, 0xA040C0};
  const float rc = b - tw / 2.0f, per = 4.0f * half + 6.2831853f * rc;
  const int cs = H >= 28 ? 2 : 1;
  for (int k = 5; k >= 0; k--) {
    const float lap = (float) (t % 6000) / 6000 - k * 0.055f + 0.012f * sinf(t / 900.0f + k * 1.3f);
    float u = (lap - floorf(lap)) * per, x, y;
    if (u < 2 * half) {
      x = cx - half + u;
      y = cy + rc;
    } else if ((u -= 2 * half) < 3.1415926f * rc) {
      const float a = u / rc;
      x = cx + half + rc * sinf(a);
      y = cy + rc * cosf(a);
    } else if ((u -= 3.1415926f * rc) < 2 * half) {
      x = cx + half - u;
      y = cy - rc;
    } else {
      const float a = (u - 2 * half) / rc;
      x = cx - half - rc * sinf(a);
      y = cy - rc * cosf(a);
    }
    out.fill((int) lroundf(x) - cs / 2, (int) lroundf(y) - cs / 2, cs, cs, rgb565(kCars[k]));
  }
}

namespace {

// Weather's sky keyed at these elevations
const int8_t kWxElev[4] = {-12, -6, 0, 12};
const uint32_t kWxTop[4] = {0x020416, 0x060822, 0x2C2878, 0x083AAA};
const uint32_t kWxHor[4] = {0x0E1A46, 0x281E46, 0xFF8C28, 0x60ACEC};
// Grass by season, spring to winter; plains drier
const uint32_t kGrass[2][4] = {{0x3CBE3C, 0x28AA30, 0x8E9A2E, 0x6E6A4A}, {0x96BE3C, 0xA8B040, 0xB09A38, 0x847A54}};
const uint8_t kCloudMix[4] = {0, 31, 115, 236};
const uint8_t kPuffs[4] = {0, 2, 4, 3};

uint32_t dimc(uint32_t c, int k) { return mix(0, c, clampi(k, 0, 256)); }
int peak(uint32_t c) {
  const int r = (int) (c >> 16), gr = (int) ((c >> 8) & 255), b = (int) (c & 255);
  return r > gr ? (r > b ? r : b) : (gr > b ? gr : b);
}
// Dithered, unclipped; and clipped, plain
void wput(int x, int y, uint32_t c) { at(x, y) = enc(c, kBayer[(y & 3) * 4 + (x & 3)]); }
void wset(int x, int y, uint32_t c) {
  if (inside(x, y))
    at(x, y) = enc(c, 8);
}
// The pixel times k of 256, dithered
void wdim(int x, int y, int k) { wput(x, y, dimc(dec(at(x, y)), k)); }
// Floor of a over b, b above zero
int fdiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
// Rows a noise of 256 rises, amp hundredths of H
int rise(uint32_t k, int x, int wl, int amp) { return vnoise(k, kWorld + (uint32_t) x, wl) * g.h * amp / 25600; }

}  // namespace

// Sky by the sun, land by the home, then weather
void wx_paint(Px565 &out, const AppSky &s, uint32_t t) {
  const int W = out.w, H = out.h;
  g.px = out.px;
  g.w = (int16_t) W;
  g.h = (int16_t) H;
  g.stride = out.stride;
  g.home = s.home;
  const int elev = s.elev, land = (s.flags >> kSkyLandShift) % 5, season = s.ground >> 6, ground = s.ground & 3;
  const bool storm = s.storm != 0, fog = s.fog != 0, wind = s.wind != 0, night = elev < -6;
  const int fall = s.fall, rate = s.rate > 2 ? 2 : s.rate, cover = storm || fall != 0 ? 3 : s.cover > 3 ? 3 : s.cover;
  const uint32_t seed = s.seed;
  const int cx = (int) (s.tail & 255), cy = (int) (s.tail >> 8 & 255), cw = (int) (s.tail >> 16 & 255),
            ch = (int) (s.tail >> 24);
  // The first column right of the calm box
  const int cr = cw > 0 ? cx + cw : 0;
  const int hy = H * 2 / 3;
  // Daylight on the land and clouds, of 256
  const int lit = clampi(77 + (elev + 8) * 179 / 12, 77, 256);
  int k;
  const int ki = key_at(kWxElev, 4, elev, k);
  uint32_t top = mix(kWxTop[ki], kWxTop[ki + 1], k), hor = mix(kWxHor[ki], kWxHor[ki + 1], k);
  // Under cloud the sky greys toward its deck
  uint32_t gt = 0x3A4A70, gh = 0x96A8C4;
  int ck = kCloudMix[cover];
  if (storm) {
    gt = 0x16142E, gh = 0x4A4666, ck = 244;
  } else if (fall == 2) {
    gt = night ? 0x080A1A : 0x4A5470, gh = night ? 0x1A2440 : 0x8C98B0, ck = 236;
  } else if (fall != 0) {
    gt = 0x283246, gh = 0x5A6680, ck = 236;
  }
  if (fog) {
    gt = 0x70787E, gh = 0xA4AAB0, ck = ck > 220 ? ck : 220;
  }
  if (!(fall == 2 && night)) {
    const int gl = clampi(lit + 26, 90, 256);
    gt = dimc(gt, gl);
    gh = dimc(gh, gl);
  }
  top = mix(top, gt, ck);
  hor = mix(hor, gh, ck);
  // Each row's sky, the city's glow at night
  uint32_t row[kAppSkyMaxH];
  for (int y = 0; y < H && y < kAppSkyMaxH; y++) {
    const float f = y >= hy - 1 ? 1.0f : (float) y / (float) (hy - 1);
    uint32_t c = mix(top, hor, (int) (powf(f, 1.3f) * 256));
    if (land == 2 && night) {
      if (y >= hy - 8)
        c = mix(c, 0x463C78, clampi(128 * (y - hy + 8) / 9, 0, 128));
      c = mix(c, 0x28326E, (int) (141 * powf((float) y / (float) (hy + 2), 1.5f)));
    }
    row[y] = c;
    uint16_t flat[4];
    for (int i = 0; i < 4; i++)
      flat[i] = enc(c, kBayer[(y & 3) * 4 + i]);
    for (int x = 0; x < W; x++)
      at(x, y) = flat[x & 3];
  }
  const bool calm_at = cw > 0;
  auto in_calm = [&](int x, int y) { return calm_at && x < cr + 1 && y >= cy - 1 && y <= cy + ch; };
  // Stars on a clear night; one in three twinkles
  if (elev < -2 && cover < 2 && !fog) {
    const int fade = clampi((-elev - 2) * 40, 0, 256);
    for (int i = 0, n = W * hy / 70; i < n; i++) {
      const int x = (int) pick(seed, 100 + i, (uint32_t) W), y = (int) pick(seed, 200 + i, (uint32_t) (hy - 3));
      if (in_calm(x, y))
        continue;
      int v = (120 + (int) pick(seed, 300 + i, 120)) * fade >> 8;
      if (i % 3 == 0)
        v = v * (141 + (int) (115 * sinf((float) t / 700.0f + (float) i * 1.7f))) >> 8;
      wset(x, y, (uint32_t) v << 16 | (uint32_t) v << 8 | (uint32_t) (v + 20 > 255 ? 255 : v + 20));
    }
  }
  // The sun or moon, clear of the calm box
  const int R = H >= 40 ? 5 : H >= 28 ? 4 : 3;
  int sx = W * 4 / 5;
  if (sx - R - 3 < cr + 1)
    sx = cr + R + 4;
  if (sx + R + 2 > W)
    sx = W - R - 2;
  const bool disc = sx - R - 1 > cr && cover < 3 && !storm;
  if (disc && elev > -4) {
    const int sy = clampi(hy - 1 - clampi(elev, -4, 55) * (hy - R - 3) / 55, R + 1, hy + R);
    uint32_t core = elev > 10 ? 0xFFE860 : 0xFFBE46;
    if (fog)
      core = mix(core, row[0], 128);
    const int glow = fog ? 1 : 3;
    for (int y = sy - R - glow; y <= sy + R + glow; y++)
      for (int x = sx - R - glow; x <= sx + R + glow; x++) {
        if (!inside(x, y) || y >= hy)
          continue;
        const int d2 = (x - sx) * (x - sx) + (y - sy) * (y - sy);
        if (d2 <= R * R + 1) {
          wput(x, y, core);
        } else {
          const float d = sqrtf((float) d2) - (float) R;
          if (d < (float) glow)
            wput(x, y, mix(dec(at(x, y)), core, (int) (102 * (1.0f - d / (float) glow))));
        }
      }
    // Slow-turning rays on a clear day
    if (elev > 10 && cover == 0 && !fog)
      for (int i = 0; i < 8; i++) {
        const float a = (float) i * 0.7853982f + (float) (t / 800) * 0.3926991f;
        for (int rr = R + 2; rr <= R + 3; rr++) {
          const int x = sx + (int) lroundf(cosf(a) * (float) rr), y = sy + (int) lroundf(sinf(a) * (float) rr);
          if (inside(x, y) && y < hy)
            wput(x, y, mix(dec(at(x, y)), core, 205));
        }
      }
  } else if (disc && elev <= -4 && (s.moon & 7) != 0) {
    const int my = R + 2;
    // The shadow's disc: off the lit side by phase
    const int ph = s.moon & 7;
    const float off = (float) (ph < 4 ? -ph : 8 - ph) * (float) R / 2.0f;
    for (int y = my - R; y <= my + R; y++)
      for (int x = sx - R; x <= sx + R; x++) {
        const float dx = (float) (x - sx), dy = (float) (y - my), rr = (float) R + 0.2f;
        if (!inside(x, y) || dx * dx + dy * dy > rr * rr)
          continue;
        const bool shade = ph != 4 && (dx - off) * (dx - off) + dy * dy <= rr * rr;
        wput(x, y, shade ? mix(row[y], 0x28304A, 160) : 0xECEACE);
      }
  }
  // Cloud colours by the light
  uint32_t clit = 0xFAFCFF, cshade = 0xA8BCDC;
  if (storm)
    clit = 0x5C5A76, cshade = 0x2E2C46;
  else if (fall == 2 && night)
    clit = 0x262C44, cshade = 0x10141F;
  else if (fall != 0)
    clit = 0x6E7A92, cshade = 0x3A4256;
  else if (night)
    clit = 0x3A4260, cshade = 0x1E243C;
  else if (cover >= 3)
    clit = dimc(0xBEC6D4, lit), cshade = dimc(0x76829A, lit);
  else if (elev <= 10)
    clit = 0xFFBA8C, cshade = 0x966078;
  const int per = wind ? 87 : 260;
  // An overcast deck, its underside rolling
  if (cover >= 3) {
    const int base = H * 26 / 100;
    const uint32_t drift = t / (uint32_t) per, deck = mix(cshade, clit, 140);
    for (int x = 0; x < W; x++) {
      const uint32_t wx = kWorld + (uint32_t) x + drift;
      const int yb = base + vnoise(21, wx, 7) * 5 / 256 + vnoise(22, wx, 3) * 2 / 256;
      for (int y = 0; y < yb && y < hy; y++)
        wput(x, y, mix(deck, cshade, y * y * 256 / (yb * yb)));
      if (yb - 1 < hy)
        wput(x, yb - 1, dimc(cshade, 205));
    }
  }
  // Puffs in two layers, the near one faster
  int np = storm || fog ? 0 : kPuffs[cover];
  if (W < 100)
    np = (np + 1) / 2;
  for (int i = 0; i < np; i++) {
    const int layer = i & 1;
    int pw = layer ? 16 + (int) pick(seed, 400 + i, 10) : 11 + (int) pick(seed, 410 + i, 7);
    if (H < 34)
      pw = pw * 3 / 4;
    const int span = W + pw + 20, step = (layer ? 400 : 667) / (wind ? 3 : 1);
    const int x0 = (int) (((uint32_t) (i * span / np) + pick(seed, 420 + i, 12) + t / (uint32_t) step) % (uint32_t) span) -
                   pw - 6;
    const int yb = clampi(5 + (int) pick(seed, 430 + i, (uint32_t) (hy / 3 > 1 ? hy / 3 : 1)) + (layer ? 4 : 2), 4,
                          hy - 6);
    const float lx[3] = {pw * 0.22f, pw * 0.5f, pw * 0.78f}, lr[3] = {pw * 0.17f, pw * 0.27f, pw * 0.19f};
    for (int y = yb - pw * 32 / 100; y <= yb; y++)
      for (int x = x0; x <= x0 + pw; x++) {
        if (!inside(x, y) || y >= hy)
          continue;
        bool in = false;
        for (int j = 0; j < 3 && !in; j++) {
          const float dx = (float) (x - x0) - lx[j], dy = (float) (y - yb) * 1.25f + lr[j] * 0.25f;
          in = dx * dx + dy * dy <= lr[j] * lr[j];
        }
        if (in)
          wput(x, y, y >= yb - 1 ? cshade : y < yb - 2 ? clit : mix(clit, cshade, 128));
      }
  }
  // Seeded strikes 6 to 14 s apart, none at 0
  int flash = 0, bolt = 0;
  uint32_t strike = 0;
  if (storm && t > 0) {
    strike = t / 10000;
    const uint32_t at0 = strike * 10000 + 2000 + pick(seed, 900 + strike, 4001);
    if (t >= at0 && t < at0 + 500) {
      const uint32_t q = t - at0;
      flash = q < 100 ? 90 : q < 200 ? 31 : q < 300 ? 64 : 18;
      bolt = q < 100 ? 2 : q >= 200 && q < 300 ? 1 : 0;
    }
  }
  if (flash > 0)
    for (int y = 0; y < hy; y++)
      for (int x = 0; x < W; x++)
        wput(x, y, mix(dec(at(x, y)), 0xD2CDFF, flash));
  // The land: far ridge, then the home's scenery
  const bool snow = ground == 2;
  // Rain and storms darken the land more than cloud
  const int dl = lit * (storm || (fall != 0 && fall != 2) ? 154 : cover >= 3 ? 205 : 256) / 256;
  const uint32_t white = night ? 0x96ACE0 : elev <= 4 ? 0xDCC8D2 : 0xECF4FF;
  const uint32_t grass = kGrass[land == 4][season & 3];
  const uint32_t near = snow ? white : night ? mix(dimc(grass, 51), 0x060E1E, 77) : dimc(grass, dl);
  const uint32_t mid = mix(dimc(near, 159), hor, 46);
  const uint32_t bld = storm ? 0x0C0C1A : night ? 0x03040C : 0x1A1E38;
  const uint32_t rock = night ? (snow ? 0x2C3660 : 0x34406C) : 0x4E5878;
  const uint32_t far = land == 1 ? mix(hor, rock, 218) : mix(hor, land == 2 ? bld : near, land == 2 ? 120 : 90);
  const bool warm = night || storm || elev < 6;
  for (int x = 0; x < W; x++) {
    int fr = hy - 1 - rise(30, x, 14, 12);
    if (land == 1) {
      // Ridged noise: sharp peaks
      const int v = vnoise(33, kWorld + (uint32_t) x, 13), r = 255 - (2 * v > 255 ? 2 * v - 255 : 255 - 2 * v);
      fr = hy - 1 - (r * 3 + vnoise(34, kWorld + (uint32_t) x, 4)) * H * 38 / (1024 * 100);
    }
    const int cap = land == 1 && fr < hy - H * 20 / 100 ? fr + 2 + (x & 1) : fr;
    for (int y = fr < 0 ? 0 : fr; y < H; y++)
      wput(x, y, y < cap ? mix(far, white, 230) : far);
    if (land == 3) {
      // The sea mirrors the sky; glints and the sun's path
      for (int y = hy + 2; y < H; y++) {
        const int d = (y - hy - 2) * 256 / (H - hy - 2 > 0 ? H - hy - 2 : 1);
        uint32_t c = mix(mix(hor, top, d), 0x082460, 102);
        if (pick(seed, (uint32_t) (x / 2) + (t / 400) * 7 + (uint32_t) y * 4099u, 7) == 0)
          c = mix(c, 0xFFFFFF, 77);
        const int ax = x > sx ? x - sx : sx - x;
        if (disc && elev > -4 && ax < 3 + (y - hy) / 2 && pick(seed, (uint32_t) x + t / 300 + (uint32_t) y * 131u, 2))
          c = mix(c, 0xFFDC78, 141);
        wput(x, y, c);
      }
      continue;
    }
    if (land == 2) {
      // Buildings on a 7 px pitch, none by the number
      const int b = x / 7, street = hy + 2;
      const int bh = 3 + (int) pick(seed, 600 + (uint32_t) b, (uint32_t) (H * 30 / 100 > 2 ? H * 30 / 100 : 2));
      const int ny = x % 7 == 6 || x < cr + 3 ? street : street - bh;
      for (int y = ny; y < H; y++)
        wput(x, y, y >= H - 2 ? (snow ? white : mix(bld, 0x32323C, 154)) : snow && y == ny && ny < street ? white : bld);
      if (ny < street && (x % 7 == 1 || x % 7 == 3))
        for (int y = ny + 2; y < H - 2; y += 3) {
          const uint32_t flick = pick(seed, 610 + (uint32_t) (x * 61 + y), 9) == 0 ? t / 4000 : 0;
          if (pick(seed, 620 + (uint32_t) (b * 8 + x % 7 + y * 977) + flick * 7919u, 5) < 2)
            wput(x, y, warm ? 0xFFC450 : 0x5A6E96);
        }
      continue;
    }
    // Mid hills, then the near ground with a lit rim
    const int my = hy + 1 - rise(31, x, 15, 14), ny = hy + 6 - rise(32, x, 21, 12);
    for (int y = my < 0 ? 0 : my; y < H; y++) {
      if (y < ny)
        wput(x, y, mid);
      else if (y == ny)
        wput(x, y, mix(near, 0xFFFFFF, 64));
      else
        wput(x, y, mix(near, dimc(near, 179), (y - ny) * 256 / (H - ny)));
    }
    if (ground == 1 && H - 2 > ny && pick(seed, 640 + (uint32_t) (x / 3), 4) == 0)
      wput(x, H - 2, mix(near, hor, 154));
  }
  // Pines on the hills, right of the number
  if (land != 2 && land != 3) {
    const int k0 = cr > 0 ? cr + 3 : 0, nt = (W - k0) / 14 > 2 ? (W - k0) / 14 : 2;
    const uint32_t trunk = dimc(0x5A381E, dl > 102 ? dl : 102);
    for (int i = 0; i < nt && W - k0 > 6; i++) {
      int tx = k0 + 2 + (int) pick(seed, 700 + i, (uint32_t) (W - k0 - 4));
      // No pine right under the sun or moon
      if (disc && tx > sx - R - 3 && tx < sx + R + 3) {
        if (sx + R + 3 <= W - 2)
          tx = sx + R + 3;
        else if (sx - R - 3 >= k0 + 2)
          tx = sx - R - 3;
        else
          continue;
      }
      const int ty = hy + 2 - rise(31, tx, 15, 14);
      const int th = H >= 34 ? 4 + (int) pick(seed, 710 + i, 3) : 4;
      const int sway = wind && ((t / 300 + (uint32_t) i) % 3) == 0 && t != 0 ? 1 : 0;
      uint32_t leaf = night ? 0x081E1E : dimc(0x0E602C, dl);
      if (season == 2 && (i & 1))
        leaf = night ? 0x2A1608 : dimc(0xE66E18, dl);
      for (int r = 0; r < th; r++)
        for (int xx = tx - (r + 1) / 2; xx <= tx + (r + 1) / 2; xx++)
          wset(xx + (r < th / 2 ? sway : 0), ty - th + r, snow && (r == 0 || (r % 2 == 0 && xx < tx)) ? white : leaf);
      wset(tx, ty, trunk);
    }
  }
  // Fog: the whole box greyed, then drifting bands
  if (fog) {
    const uint32_t fc = dimc(0xB0B8BE, dl > 90 ? dl : 90), fb = dimc(0xD6DCE2, dl > 102 ? dl : 102);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++)
        wput(x, y, mix(dec(at(x, y)), fc, 77));
    static const int8_t kBand[3][3] = {{-9, 4, 1}, {-2, 5, -1}, {7, 4, 1}};
    for (int b = 0; b < 3; b++) {
      const int by = hy + kBand[b][0], bh = kBand[b][1];
      const uint32_t drift = t / 350;
      for (int x = 0; x < W; x++) {
        const uint32_t wx = kWorld + (uint32_t) x + (kBand[b][2] > 0 ? drift : 0u - drift);
        const int a = clampi((vnoise(40 + b, wx, 9) - 72) * 8 / 5, 0, 256);
        for (int y = by; y < by + bh; y++)
          if (y >= 0 && y < H)
            wput(x, y, mix(dec(at(x, y)), fb, clampi(a * (y > by && y < by + bh - 1 ? 256 : 141) >> 8, 0, 218)));
      }
    }
  }
  // The bolt, jagged, right of the calm box
  if (bolt != 0) {
    const int lo = cr + 5 > W / 2 ? cr + 5 : W / 2, hi = W - 6;
    if (hi > lo) {
      const uint32_t c = bolt == 2 ? 0xFFFFEB : 0xC8BEFF;
      int x = lo + (int) pick(seed, 950 + strike, (uint32_t) (hi - lo));
      for (int y = H * 12 / 100, n = 1; y < hy + 2; y++, n++) {
        wset(x, y, c);
        if (bolt == 2) {
          wset(x + 1, y, c);
          for (int gx : {x - 1, x + 2})
            if (inside(gx, y))
              blend(gx, y, 0xA89CF0, 110);
        }
        if (n % 3 == 0) {
          static const int8_t kJag[4] = {-2, 2, -1, 1};
          x = clampi(x + kJag[pick(seed, 960 + strike * 31 + (uint32_t) n, 4)], cr + 4, W - 2);
        }
        if (n == 6 && bolt == 2)
          for (int j = 1; j < 6; j++)
            if (y + j / 2 + 1 < hy)
              wset(x + j, y + j / 2 + 1, c);
      }
    }
  }
  // Rain streaks lean with the wind; sleet's ice dots
  if (fall == 1 || fall == 3) {
    const int n = rate == 0 ? W / 6 : rate == 1 ? W / 3 : W * 2 / 3, slant = wind ? 2 : 4, len = rate == 2 ? 5 : 2 + rate, fh = H + 6;
    for (int i = 0; i < n; i++) {
      const uint32_t v = 45 + 12 * (uint32_t) (i % 3) + (rate == 2 ? 20 : 0);
      const uint32_t pos = pick(seed, 1000 + i, (uint32_t) fh) + (uint32_t) ((uint64_t) t * v / 1000);
      const int y0 = (int) (pos % (uint32_t) fh) - 4;
      const int x0 = (int) pick(seed, 1100 + i + (pos / (uint32_t) fh) * 977u, (uint32_t) (W + 12));
      const bool ice = fall == 3 && i % 3 == 0;
      for (int j = 0; j < (ice ? 1 : len); j++) {
        const int yy = y0 - j, xx = x0 - fdiv(yy, slant);
        if (inside(xx, yy))
          blend(xx, yy, ice ? 0xFFFFFF : j == 0 ? 0xD2E8FF : 0x8CB4FF, j < 3 ? 243 : 154);
      }
      if (rate > 0) {
        const int gy = hy + 7 + (int) pick(seed, 1200 + i, (uint32_t) (H - hy - 8 > 1 ? H - hy - 8 : 1));
        if (y0 - gy <= 1 && gy - y0 <= 1)
          for (int dx = -1; dx <= 1; dx += 2)
            if (inside(x0 - fdiv(gy, slant) + dx, gy - 1))
              blend(x0 - fdiv(gy, slant) + dx, gy - 1, 0xC8E1FF, 205);
      }
    }
  }
  // Snow: near flakes bigger and faster, all swaying
  if (fall == 2) {
    const int n = rate == 0 ? W / 5 : rate == 1 ? W / 3 : W / 2, fh = H + 4;
    for (int i = 0; i < n; i++) {
      const bool front = i % 3 == 0;
      const uint32_t v = (front ? 16u : 10u) * (wind ? 3u : 2u) / 2;
      const uint32_t pos = pick(seed, 1300 + i, (uint32_t) fh) + (uint32_t) ((uint64_t) t * v / 1000);
      const int y = (int) (pos % (uint32_t) fh) - 2;
      int x = (int) pick(seed, 1400 + i + (pos / (uint32_t) fh) * 977u, (uint32_t) W) +
              (int) lroundf(1.6f * sinf((float) t / 600.0f + (float) i)) -
              (wind ? (int) ((uint64_t) t * 20 / 1000 % (uint32_t) W) : 0);
      x = (x % W + W) % W;
      const uint32_t c = front ? 0xFFFFFF : night ? 0xC8D4EA : 0xBECCE2;
      wset(x, y, c);
      if (front && H >= 34 && i % 2 == 0)
        wset(x + 1 < W ? x + 1 : 0, y, c);
    }
  }
  // Dry wind: a few fast streaks
  if (wind && fall == 0)
    for (int i = 0; i < 3; i++) {
      const int ln = 8 + (int) pick(seed, 1500 + i, 6), span = W + ln + 20;
      const int x0 = (int) ((pick(seed, 1510 + i, (uint32_t) span) + (uint32_t) ((uint64_t) t * 60 / 1000)) %
                            (uint32_t) span) -
                     ln;
      const int y = 4 + (int) pick(seed, 1520 + i, (uint32_t) (H - 8 > 1 ? H - 8 : 1));
      for (int j = 0; j < ln; j++)
        if (inside(x0 + j, y))
          blend(x0 + j, y, 0xE6EEFA, 64 + 128 * j / ln);
    }
  // The calm box: brighter pixels dim more; edges ramp
  if (calm_at)
    for (int y = cy; y < cy + ch && y < H; y++)
      for (int x = cx; x < cr + 5 && x < W; x++) {
        // Full past the degree sign, fading over 10 px
        int e = clampi((cr + 5 - x) * 256 / 10, 0, 256);
        if (cy > 0)
          e = e < (y - cy + 1) * 64 ? e : (y - cy + 1) * 64;
        if (cy + ch < H)
          e = e < (cy + ch - y) * 64 ? e : (cy + ch - y) * 64;
        const uint32_t p = dec(at(x, y));
        wput(x, y, dimc(p, 256 - (56 + 170 * peak(p) / 255) * e / 256));
      }
  // A wide panel: the last columns fade to black
  if (s.flags & kSkyFade)
    for (int x = W - 8 > 0 ? W - 8 : 0; x < W; x++)
      for (int y = 0; y < H; y++)
        wdim(x, y, (W - x) * 256 / 9);
}

void sky_paint(Px565 &out, const AppSky &s, uint32_t t) {
  const int sc = s.scale < 1 ? 1 : s.scale;
  const int W = out.w, H = out.h;
  const PlaneKind kind = (PlaneKind) s.kind;
  const PlaneSprite *sp = flights::plane_sprite(kind);
  const PlaneMotion m = flights::plane_motion(kind);
  const bool still = (s.flags & kSkyStill) != 0 || (sp != nullptr && m == PlaneMotion::STILL);
  if (still)
    t = 0;
  // Too small for a scene: dark
  if (W < 8 || H < 8) {
    out.fill(0, 0, W, H, 0);
    return;
  }
  if (s.scene == kSkyOval) {
    oval_paint(out, s, t);
    return;
  }
  if (s.scene == kSkyWeather) {
    wx_paint(out, s, t);
    return;
  }
  scene_setup(s, out.px, W, H, out.stride);
  if (s.scene == kSkyGreen)
    g.hy = (int16_t) (H * 2 / 5);
  // The plane's box over its whole wave
  g.bx0 = g.by0 = INT16_MAX;
  g.bx1 = g.by1 = INT16_MIN;
  if (sp != nullptr) {
    int bx, by;
    sky_plane_at(s, *sp, 0, bx, by);
    const int x0 = bx * sc, x1 = (bx + sp->w) * sc - 1;
    g.bx0 = (int16_t) ((s.flip ? W - 1 - x1 : x0) - 2);
    g.bx1 = (int16_t) ((s.flip ? W - 1 - x0 : x1) + 2);
    g.by0 = (int16_t) ((by - 2) * sc - 2);
    g.by1 = (int16_t) ((by + sp->h + 2) * sc + 1);
  }
  paint_sky(s, t);
  if (s.scene == kSkyGreen)
    paint_green(s, t);
  else
    paint_land(s, t);
  const uint32_t seed = s.seed;
  auto r = [seed](uint32_t k, uint32_t n) { return (int) pick(seed, k, n); };
  Px565 p = out;
  p.clip = PxBox{0, 0, (int16_t) W, (int16_t) H};
  p.mirror = false;
  if (s.wind)
    for (int i = 0, n = 1 + r(5, 2); i < n; i++) {
      const int len = 4 + r(65 + i, 4), wspan = W + len + 24;
      const int x = (i * wspan / 2 + r(70 + i, wspan / 4) + wspan - (int) ((t / 200) % wspan)) % wspan - len;
      for (int k = 0, y = 2 + r(75 + i, H > 4 ? H - 4 : 1); k < len; k++)
        blend(s.flip ? W - 1 - x - k : x + k, y, 0xC8D2E1, 64);
    }
  // Now and then a few birds cross the top, by day
  if (g.elev > 0 && !still) {
    const uint32_t per = 45000 + r(6, 45001), at_ms = (t + r(7, per)) % per;
    const int nb = 2 + r(8, 2);
    uint16_t pal[16] = {};
    pal[3] = enc(0x1C1C28, 8);
    if (at_ms < (uint32_t) (W + 8 * nb) * kBirdMs)
      for (int k = 0; k < nb; k++) {
        const int x = W - (int) (at_ms / kBirdMs) + 8 * k;
        px_sprite(p, kSprSky[((at_ms / 2000 + k) & 1) ? SPR_SKY_UP : SPR_SKY_DOWN], x, 1 + (k & 1) * 2, pal, 1, false);
      }
  }
  if (s.fall != 0)
    for (int k = 0, n = 3 + r(9, 4) + W * H / 400; k < n; k++) {
      const int x = k * W / n + r(80 + k, W / n > 0 ? W / n : 1);
      if (s.fall != 2)
        p.vline(x, (int) ((r(90 + k, H + 2) + t / 150) % (H + 2)) - 2, 2, enc(0x466096, 8));
      else
        p.put(x + (int) ((t / 1200 + k) & 1), (int) ((r(90 + k, H) + t / 400) % H), enc(0xB8C0D0, 8));
    }
  if (sp == nullptr)
    return;
  int px, py;
  sky_plane_at(s, *sp, t, px, py);
  px *= sc;
  py *= sc;
  // Off the sky's steps; short blades as it bobs
  const uint32_t frame = (t + kSkySpinMs * 5 / 2) / kSkySpinMs % 4;
  const flights::PropSpot *ps = flights::prop_spot(kind);
  const bool rotor = m == PlaneMotion::ROTOR;
  const int half = kRotorHalfs[frame] * flights::kRotorHalf / 9;
  // The ink at a sprite cell this frame; 0 none
  auto ink_at = [&](int x, int y) -> uint8_t {
    if (x < 0 || y < 0 || x >= sp->w || y >= sp->h)
      return 0;
    if (rotor && y == 0)
      return x >= flights::kRotorMid - half && x <= flights::kRotorMid + half ? flights::kArtDetail : 0;
    // The tail rotor turns: up a pixel every other step
    if (rotor && x == 0 && (frame & 1) && (y == 2 || y == 3)) {
      const uint8_t low = flights::sprite_px(*sp, 0, 3);
      return y == 3 ? 0 : low != 0 ? low : flights::sprite_px(*sp, 0, 2);
    }
    const uint8_t v = flights::sprite_px(*sp, x, y);
    if (ps != nullptr && x == ps->x && y >= ps->y0 && y <= ps->y1 && v == flights::kArtDetail &&
        !prop_on(*sp, *ps, y, frame))
      return 0;
    return v;
  };
  // A fading, dashed contrail sliding away behind a jet
  if (m == PlaneMotion::JET)
    for (int d = 0, n = (6 + r(11, 5)) * sc, ty = py + tail_row(*sp) * sc + (sc - 1) / 2; d < n; d++)
      if (((d / sc + 4 - (int) ((t / 250) % 4)) & 3) != 3)
        for (int j = 0; j < (sc + 1) / 2; j++)
          blend(s.flip ? W - px + d : px - 1 - d, ty + j, 0xDCE0E8, 128 * (n - d) / n);
  // A dark halo keeps the plane clear of the scene
  const uint32_t tail = s.tail & 0xFFFFFF;
  const bool deep = g.elev >= 10 && (tail & 255) > ((tail >> 16) & 255) && (tail & 255) > ((tail >> 8) & 255);
  // Three cells down a column: lit bits, then tail bits
  auto column = [&](int cx, int cy) -> unsigned {
    unsigned m = 0;
    for (int d = 0; d < 3; d++) {
      const uint8_t v = ink_at(cx, cy - 1 + d);
      m |= (unsigned) (v != 0) << d | (unsigned) (v == flights::kArtTail) << (4 + d);
    }
    return m;
  };
  // A column's bits spread to the cells round the middle
  auto spread = [](unsigned m, int dx) -> unsigned {
    return (m & 1) << dx | (m >> 1 & 1) << (3 + dx) | (m >> 2 & 1) << (6 + dx);
  };
  for (int cy = -1; cy <= sp->h; cy++) {
    unsigned a = 0, b = 0, c = column(0, cy);
    for (int cx = -1; cx <= sp->w; cx++, a = b, b = c, c = column(cx + 1, cy)) {
      if ((b & 2) != 0 || ((a | b | c) & 7) == 0)
        continue;
      // The eight cells round this empty one, a bit each
      const unsigned on = spread(a, 0) | spread(b, 1) | spread(c, 2);
      const unsigned by_tail = spread(a >> 4, 0) | spread(b >> 4, 1) | spread(c >> 4, 2);
      // Its pixels one away from a lit cell
      for (int j = 0; j < sc; j++)
        for (int i = 0; i < sc; i++) {
          unsigned m = 0;
          for (int k = 0; k < 9; k++) {
            const int kx = k % 3, ky = k / 3;
            if ((kx == 1 || (kx == 0 ? i == 0 : i == sc - 1)) && (ky == 1 || (ky == 0 ? j == 0 : j == sc - 1)))
              m |= 1u << k;
          }
          if ((on & m) == 0)
            continue;
          const int x = px + cx * sc + i;
          blend(s.flip ? W - 1 - x : x, py + cy * sc + j, 0, deep && (by_tail & m) != 0 ? 256 : 200);
        }
    }
  }
  const uint16_t ink[4] = {0, rgb565(flights::kColBody), rgb565(s.tail), rgb565(flights::kColDetail)};
  p.mirror = s.flip != 0;
  for (int y = 0; y < sp->h; y++)
    for (int x = 0; x < sp->w; x++)
      if (const uint8_t v = ink_at(x, y))
        p.fill(px + x * sc, py + y * sc, sc, sc, ink[v]);
}

}  // namespace espn
