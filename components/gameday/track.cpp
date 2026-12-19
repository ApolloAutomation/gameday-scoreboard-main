// The racing track scene (track.h): drawn for this project.
#include "track.h"

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace espn {

// Stylized shapes by eye; COTA and Mexico use F1's
// Words of ESPN's location or the calendar's label
const TrackVenue kTrackVenues[] = {
    {"martinsville", TrackShape::PAPERCLIP, 60, ""},
    {"bowman gray", TrackShape::PAPERCLIP, 40, ""},
    {"bristol", TrackShape::PAPERCLIP, 30, ""},
    {"new hampshire|loudon", TrackShape::PAPERCLIP, 38, ""},
    {"north wilkesboro", TrackShape::EGG, 34, ""},
    {"richmond", TrackShape::D, 34, ""},
    {"iowa", TrackShape::D, 34, ""},
    {"phoenix", TrackShape::TRI, 34, ""},
    {"dover", TrackShape::OVAL, 32, ""},
    {"darlington", TrackShape::EGG, 42, ""},
    {"world wide technology|gateway|madison", TrackShape::EGG, 36, ""},
    {"homestead|miami", TrackShape::OVAL, 36, ""},
    {"atlanta|echopark", TrackShape::QUAD, 40, ""},
    {"charlotte", TrackShape::QUAD, 40, ""},
    {"texas", TrackShape::QUAD, 40, ""},
    {"kansas", TrackShape::TRI, 40, ""},
    {"las vegas", TrackShape::TRI, 40, ""},
    {"street|san diego|coronado", TrackShape::STREET, 30, ""},
    {"chicagoland|joliet|chicago", TrackShape::TRI, 40, ""},
    {"kentucky|sparta", TrackShape::TRI, 40, ""},
    {"nashville", TrackShape::D, 38, ""},
    {"michigan", TrackShape::D, 40, ""},
    {"auto club|fontana|california", TrackShape::D, 40, ""},
    {"pocono", TrackShape::TRIANGLE, 28, ""},
    {"indianapolis", TrackShape::BOX, 40, ""},
    {"daytona|duel", TrackShape::SUPER, 46, ""},
    {"talladega", TrackShape::SUPER, 50, ""},
    {"watkins glen", TrackShape::GLEN, 28, ""},
    {"sonoma", TrackShape::SONOMA, 28, ""},
    {"circuit of the americas|cota|austin", TrackShape::GLEN, 16, "austin"},
    {"hermanos rodriguez|mexico", TrackShape::GLEN, 16, "mexico-city"},
};
const size_t kTrackVenueCount = sizeof(kTrackVenues) / sizeof(kTrackVenues[0]);

namespace {

const CircuitInfo *circuit_of_key(const char *key) {
  for (const CircuitInfo &c : kCircuits)
    if (strcmp(c.key, key) == 0)
      return &c;
  return nullptr;
}

// Every word of key is a word of text
bool has_words(const std::string &text, const char *key, size_t n) {
  const std::string k(key, n);
  size_t at = 0;
  while ((at = text.find(k, at)) != std::string::npos) {
    const bool l = at == 0 || text[at - 1] == ' ', r = at + n >= text.size() || text[at + n] == ' ';
    if (l && r)
      return true;
    at++;
  }
  return false;
}

}  // namespace

uint8_t track_of_circuit(const CircuitInfo *c) {
  if (c == nullptr)
    return 0;
  const size_t i = (size_t) (c - kCircuits);
  return i < sizeof(kCircuits) / sizeof(kCircuits[0]) && i + kTrackF1 < kTrackVenue ? (uint8_t) (kTrackF1 + i) : 0;
}

uint8_t track_of_venue(const std::string &location) {
  std::string low;
  for (char ch : location)
    low += ch >= 'A' && ch <= 'Z' ? (char) (ch - 'A' + 'a') : ch == '-' ? ' ' : ch;
  for (size_t i = 0; i < kTrackVenueCount; i++) {
    const TrackVenue &v = kTrackVenues[i];
    for (const char *p = v.keys; *p != '\0';) {
      const char *bar = strchr(p, '|');
      const size_t n = bar != nullptr ? (size_t) (bar - p) : strlen(p);
      if (has_words(low, p, n)) {
        const CircuitInfo *c = v.circuit[0] != '\0' ? circuit_of_key(v.circuit) : nullptr;
        return c != nullptr ? track_of_circuit(c) : (uint8_t) (kTrackVenue + i);
      }
      if (bar == nullptr)
        break;
      p = bar + 1;
    }
  }
  return kTrackGenericOval;
}

bool track_clockwise(uint8_t track) {
  if (track < kTrackF1 || track >= kTrackVenue || track - kTrackF1 >= (int) (sizeof(kCircuits) / sizeof(kCircuits[0])))
    return false;
  const CircuitInfo &c = kCircuits[track - kTrackF1];
  const uint8_t *p = kCircuitPoints + 2 * c.at;
  long area = 0;
  for (int i = 0; i < c.n; i++) {
    const int j = (i + 1) % c.n;
    area += (long) p[2 * i] * p[2 * j + 1] - (long) p[2 * j] * p[2 * i + 1];
  }
  return area > 0;
}

bool track_is_road(uint8_t track) {
  if (track >= kTrackF1 && track < kTrackVenue)
    return true;
  if (track < kTrackVenue || track - kTrackVenue >= (int) kTrackVenueCount)
    return false;
  const TrackShape s = kTrackVenues[track - kTrackVenue].shape;
  return s == TrackShape::GLEN || s == TrackShape::SONOMA || s == TrackShape::STREET;
}

namespace {

constexpr int kSamples = 1024;
constexpr int kCtrl = 360;

struct Pt {
  float x, y;
};

int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

uint32_t mix(uint32_t a, uint32_t b, int t) {
  const uint32_t u = (uint32_t) (256 - t), v = (uint32_t) t;
  return ((((a & 0xFF00FF) * u + (b & 0xFF00FF) * v) >> 8) & 0xFF00FF) |
         ((((a & 0x00FF00) * u + (b & 0x00FF00) * v) >> 8) & 0x00FF00);
}

uint32_t rgb_of(uint16_t c) {
  const uint32_t r = c >> 11, g = (c >> 5) & 63, b = c & 31;
  return ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
}

uint32_t hash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

// A polygon's corners rounded to arcs of radius r
int rounded(const Pt *v, const float *r, int n, Pt *out, int cap) {
  int m = 0;
  for (int i = 0; i < n; i++) {
    const Pt P = v[i], A = v[(i + n - 1) % n], B = v[(i + 1) % n];
    float ux = A.x - P.x, uy = A.y - P.y, vx = B.x - P.x, vy = B.y - P.y;
    const float la = sqrtf(ux * ux + uy * uy), lb = sqrtf(vx * vx + vy * vy);
    if (la < 1e-4f || lb < 1e-4f)
      continue;
    ux /= la, uy /= la, vx /= lb, vy /= lb;
    const float half = acosf(fmaxf(-1.0f, fminf(1.0f, ux * vx + uy * vy))) / 2;
    if (r[i] <= 0 || half < 0.01f || half > 1.56f) {
      if (m < cap)
        out[m++] = P;
      continue;
    }
    float d = r[i] / tanf(half), rr = r[i];
    const float dmax = 0.5f * fminf(la, lb);
    if (d > dmax) {
      d = dmax;
      rr = d * tanf(half);
    }
    float bx = ux + vx, by = uy + vy;
    const float bl = sqrtf(bx * bx + by * by);
    bx /= bl, by /= bl;
    const float cx = P.x + bx * rr / sinf(half), cy = P.y + by * rr / sinf(half);
    const float a1 = atan2f(P.y + uy * d - cy, P.x + ux * d - cx);
    float sweep = atan2f(P.y + vy * d - cy, P.x + vx * d - cx) - a1;
    while (sweep > 3.14159265f)
      sweep -= 6.2831853f;
    while (sweep < -3.14159265f)
      sweep += 6.2831853f;
    const int steps = 2 + (int) (fabsf(sweep) * 12);
    for (int k = 0; k <= steps && m < cap; k++) {
      const float a = a1 + sweep * k / steps;
      out[m++] = Pt{cx + rr * cosf(a), cy + rr * sinf(a)};
    }
  }
  return m;
}

// A venue's outline, height 1, bottom stretch first
int venue_ctrl(const TrackVenue &v, Pt *out, int cap) {
  const float A = v.aspect / 16.0f;
  Pt p[16];
  float r[16];
  int n = 0;
  auto add = [&](float x, float y, float rad) {
    p[n] = Pt{x, y};
    r[n++] = rad;
  };
  switch (v.shape) {
    case TrackShape::PAPERCLIP:
      add(0, 1, 0.5f), add(A, 1, 0.5f), add(A, 0, 0.5f), add(0, 0, 0.5f);
      break;
    case TrackShape::TRI:
    case TrackShape::SUPER: {
      // A pointed apex on the front stretch
      const float dip = v.shape == TrackShape::SUPER ? 0.55f : 0.48f;
      add(0, 1, 0.36f), add(A / 2, 1 + dip, 0.16f), add(A, 1, 0.36f), add(A, 0, 0.5f), add(0, 0, 0.5f);
      break;
    }
    case TrackShape::QUAD:
      add(0, 1, 0.3f), add(A * 0.3f, 1.38f, 0.12f), add(A * 0.7f, 1.38f, 0.12f), add(A, 1, 0.3f), add(A, 0, 0.5f),
          add(0, 0, 0.5f);
      break;
    case TrackShape::D:
      // The back stretch flat, the front one bowed
      add(0, 1, 0.2f), add(A * 0.2f, 1.46f, 0.6f), add(A / 2, 1.62f, 1.0f), add(A * 0.8f, 1.46f, 0.6f), add(A, 1, 0.2f),
          add(A, 0, 0.3f), add(0, 0, 0.3f);
      break;
    case TrackShape::EGG:
      // One end tight and narrow, the other wide
      add(0, 0.7f, 0.18f), add(A, 1, 0.5f), add(A, 0, 0.5f), add(0, 0.3f, 0.18f);
      break;
    case TrackShape::TRIANGLE:
      add(0, 1, 0.24f), add(A, 1, 0.3f), add(A * 0.42f, 0, 0.18f);
      break;
    case TrackShape::BOX:
      add(0, 1, 0.07f), add(A, 1, 0.07f), add(A, 0, 0.07f), add(0, 0, 0.07f);
      break;
    case TrackShape::GLEN:
      // A long front stretch, the loop beyond the far corner
      add(0.1f, 0.86f, 0.06f), add(0.62f, 0.88f, 0.05f), add(0.7f, 0.74f, 0.08f), add(0.86f, 0.46f, 0.1f),
          add(1.0f, 0.2f, 0.07f), add(0.94f, 0.04f, 0.06f), add(0.74f, 0.2f, 0.1f), add(0.5f, 0.32f, 0.08f),
          add(0.34f, 0.24f, 0.06f), add(0.22f, 0.3f, 0.06f), add(0.16f, 0.52f, 0.06f), add(0.02f, 0.62f, 0.06f);
      for (int i = 0; i < n; i++)
        p[i].x *= A;
      break;
    case TrackShape::SONOMA:
      add(0.06f, 0.72f, 0.06f), add(0.36f, 0.94f, 0.08f), add(0.62f, 0.9f, 0.06f), add(0.72f, 0.72f, 0.05f),
          add(0.9f, 0.84f, 0.06f), add(1.0f, 0.6f, 0.06f), add(0.84f, 0.42f, 0.05f), add(0.92f, 0.16f, 0.06f),
          add(0.72f, 0.02f, 0.06f), add(0.56f, 0.24f, 0.05f), add(0.38f, 0.08f, 0.06f), add(0.18f, 0.24f, 0.06f),
          add(0.3f, 0.44f, 0.05f), add(0.1f, 0.48f, 0.05f);
      for (int i = 0; i < n; i++)
        p[i].x *= A;
      break;
    case TrackShape::STREET:
      add(0, 1, 0.05f), add(A * 0.62f, 1, 0.05f), add(A * 0.62f, 0.72f, 0.05f), add(A, 0.72f, 0.05f),
          add(A, 0.1f, 0.05f), add(A * 0.4f, 0.1f, 0.05f), add(A * 0.4f, 0, 0.05f), add(0, 0, 0.05f);
      break;
    default:
      add(0, 1, 0.5f), add(A, 1, 0.5f), add(A, 0, 0.5f), add(0, 0, 0.5f);
      break;
  }
  return rounded(p, r, n, out, cap);
}

}  // namespace

// The still layer: the venue drawn, the path cars take
struct TrackCache {
  AppSky key;    // first, as WxCache's: each tells the other stale
  int16_t w, h;  // 0 until built
  int16_t n;     // path samples, a pixel apart
  int16_t half;  // the asphalt's half width
  bool oval;
  int16_t sx[kSamples], sy[kSamples];  // sixteenths of a pixel
  float tx[kSamples], ty[kSamples];    // unit tangents, worked out once
  // Scratch for the outline while it builds
  alignas(4) uint16_t base[kAppSkyMaxW * kAppSkyMaxH];
};

static_assert(sizeof(float) * 4 * kCtrl + 4 * kSamples <= sizeof(TrackCache::base), "the outline's scratch fits");

size_t track_cache_size() { return sizeof(TrackCache); }

namespace {

// One build's canvas
struct Pen {
  uint16_t *px;
  int w, h, stride;
  void put(int x, int y, uint32_t c) const { this->put565(x, y, rgb565(c)); }
  void put565(int x, int y, uint16_t c) const {
    if (x >= 0 && y >= 0 && x < this->w && y < this->h)
      this->px[y * this->stride + x] = c;
  }
  uint32_t get(int x, int y) const { return rgb_of(this->px[y * this->stride + x]); }
};

// The unit outline fitted to the box, margin m round
int fit(const Pt *in, int n, int W, int H, float m, float stretch, Pt *out) {
  float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
  for (int i = 0; i < n; i++) {
    x0 = fminf(x0, in[i].x), x1 = fmaxf(x1, in[i].x);
    y0 = fminf(y0, in[i].y), y1 = fmaxf(y1, in[i].y);
  }
  const float bw = fmaxf(x1 - x0, 1e-3f), bh = fmaxf(y1 - y0, 1e-3f);
  const float s = fminf((W - 1 - 2 * m) / bw, (H - 1 - 2 * m) / bh);
  // A wide box may stretch an oval a little
  const float sx = fminf((W - 1 - 2 * m) / bw, s * stretch);
  const float ox = (W - 1 - bw * sx) / 2, oy = (H - 1 - bh * s) / 2;
  for (int i = 0; i < n; i++)
    out[i] = Pt{ox + (in[i].x - x0) * sx, oy + (in[i].y - y0) * s};
  return n;
}

// Samples a pixel apart round the closed outline
int resample(const Pt *p, int n, TrackCache &c) {
  float carry = 0;
  int k = 0;
  for (int i = 0; i < n && k < kSamples; i++) {
    const Pt a = p[i], b = p[(i + 1) % n];
    const float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);
    float at = carry;
    while (at < len && k < kSamples) {
      c.sx[k] = (int16_t) lroundf((a.x + dx * at / len) * 16);
      c.sy[k] = (int16_t) lroundf((a.y + dy * at / len) * 16);
      k++;
      at += 1.0f;
    }
    carry = at - len;
  }
  return k;
}

// Every sample's unit tangent, from its neighbours
void tangents(TrackCache &c) {
  const int n = c.n;
  for (int i = 0; i < n; i++) {
    const int a = (i + n - 2) % n, b = (i + 2) % n;
    float tx = (float) (c.sx[b] - c.sx[a]), ty = (float) (c.sy[b] - c.sy[a]);
    const float l = sqrtf(tx * tx + ty * ty);
    if (l > 0)
      tx /= l, ty /= l;
    c.tx[i] = tx;
    c.ty[i] = ty;
  }
}

void tangent(const TrackCache &c, int i, float &tx, float &ty) {
  tx = c.tx[i];
  ty = c.ty[i];
}

// As lroundf where the pixel lands on the canvas
int px_round(float v) { return v > -0.5f ? (int) (v + 0.5f) : -1; }

// One ring round the path at o, quarter steps along
template<typename F> void stroke(const TrackCache &c, float sign, float o, F color) {
  for (int i = 0; i < c.n; i++) {
    const uint32_t c32 = color(i, o);
    if (c32 == 1)
      continue;
    const uint16_t col = rgb565(c32);
    const float ox = -c.ty[i] * sign * o, oy = c.tx[i] * sign * o;
    const int j = (i + 1) % c.n;
    for (int q = 0; q < 4; q++) {
      const float x = (c.sx[i] + (c.sx[j] - c.sx[i]) * q / 4.0f) / 16, y = (c.sy[i] + (c.sy[j] - c.sy[i]) * q / 4.0f) / 16;
      color.pen->put565(px_round(x + ox), px_round(y + oy), col);
    }
  }
}

// Whether sample i runs the front stretch, by the bottom
bool front(const TrackCache &c, int i) { return c.sy[i] > c.h * 16 * 62 / 100 && fabsf(c.tx[i]) > 0.9f; }

void build(TrackCache &c, const AppSky &s, Pen &pen) {
  const int W = pen.w, H = pen.h;
  const bool day = (s.flags & kSkyDay) != 0;
  const uint8_t tr = s.track;
  const bool f1 = tr >= kTrackF1 && tr < kTrackVenue;
  const TrackVenue *v = tr >= kTrackVenue && tr - kTrackVenue < (int) kTrackVenueCount ? &kTrackVenues[tr - kTrackVenue]
                                                                                        : nullptr;
  static const TrackVenue kPlain{"", TrackShape::OVAL, 36, ""};
  const TrackVenue &venue = v != nullptr ? *v : kPlain;
  c.oval = !f1 && !track_is_road(tr);
  const bool big = W >= 96 && H >= 44;
  // Narrow asphalt on small boxes: the shape shows
  c.half = (int16_t) (c.oval ? (big ? 3 : 2) : 1);
  Pt *ctrl = reinterpret_cast<Pt *>(c.base), *fitted = ctrl + kCtrl;
  int n = 0;
  if (f1) {
    const CircuitInfo &ci = kCircuits[tr - kTrackF1];
    const uint8_t *p = kCircuitPoints + 2 * ci.at;
    for (int i = 0; i < ci.n && n < kCtrl; i++)
      ctrl[n++] = Pt{(float) p[2 * i], (float) p[2 * i + 1]};
    if (n > 1 && ctrl[0].x == ctrl[n - 1].x && ctrl[0].y == ctrl[n - 1].y)
      n--;
  } else {
    n = venue_ctrl(venue, ctrl, kCtrl);
  }
  // The wall, the stands or kerbs round it
  const float margin = c.oval ? c.half + (big ? 5.0f : H >= 40 ? 3.0f : 2.0f) : 2.5f;
  fit(ctrl, n, W, H, margin, c.oval ? 1.35f : 1.0f, fitted);
  c.n = (int16_t) resample(fitted, n, c);
  if (c.n < 8) {
    c.n = 0;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++)
        pen.put(x, y, 0);
    return;
  }
  // Ovals start at the front stretch's middle
  if (c.oval) {
    int best = 0, score = INT32_MIN;
    for (int i = 0; i < c.n; i++) {
      const int sc = c.sy[i] * 4 - abs(c.sx[i] - (W - 1) * 8);
      if (sc > score)
        score = sc, best = i;
    }
    int16_t *tx = reinterpret_cast<int16_t *>(fitted + kCtrl), *ty = tx + kSamples;
    for (int i = 0; i < c.n; i++)
      tx[i] = c.sx[(best + i) % c.n], ty[i] = c.sy[(best + i) % c.n];
    memcpy(c.sx, tx, sizeof(int16_t) * c.n);
    memcpy(c.sy, ty, sizeof(int16_t) * c.n);
  }
  if ((s.race & kTrackRev) != 0)
    for (int i = 1, j = c.n - 1; i < j; i++, j--) {
      std::swap(c.sx[i], c.sx[j]);
      std::swap(c.sy[i], c.sy[j]);
    }
  tangents(c);
  long area = 0;
  for (int i = 0; i < c.n; i++) {
    const int j = (i + 1) % c.n;
    area += (long) c.sx[i] * c.sy[j] - (long) c.sx[j] * c.sy[i];
  }
  // Outward: the normal on the loop's outer side
  const float sign = area < 0 ? 1.0f : -1.0f;
  const int R = c.half;
  // Ground, then the infield's mown grass
  const uint32_t ground = !c.oval ? 0x000000 : day ? 0x0E2414 : 0x060E08;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      pen.put(x, y, ground);
  if (c.oval) {
    const uint32_t g1 = day ? 0x1E6428 : 0x0C2A12, g2 = day ? 0x267632 : 0x103418;
    for (int y = 0; y < H; y++) {
      int xs[64], k = 0;
      const int yy = y * 16 + 8;
      for (int i = 0; i < c.n && k < 64; i++) {
        const int j = (i + 1) % c.n;
        const int a = c.sy[i], b = c.sy[j];
        if ((a <= yy) != (b <= yy))
          xs[k++] = c.sx[i] + (c.sx[j] - c.sx[i]) * (yy - a) / (b - a);
      }
      for (int p = 0; p < k; p++)
        for (int q = p + 1; q < k; q++)
          if (xs[q] < xs[p])
            std::swap(xs[p], xs[q]);
      for (int p = 0; p + 1 < k; p += 2)
        for (int x = (xs[p] + 15) / 16; x * 16 <= xs[p + 1]; x++)
          pen.put(x, y, ((x + y) / 3) & 1 ? g1 : g2);
    }
  }
  struct Col {
    const Pen *pen;
    const TrackCache *c;
    int R;
    bool oval, day, big;
    uint32_t operator()(int i, float o) const {
      if (!this->oval) {
        if (fabsf(o) > R + 0.1f)
          return 1;
        return this->big && fabsf(o) > R - 0.6f ? 0x5C5C68 : 0x9494A0;
      }
      if (o > R + 1.6f) {
        // Stands over the front stretch: a crowd
        if (!front(*this->c, i) || !this->big)
          return 1;
        const uint32_t hsh = hash((uint32_t) i * 31 + (uint32_t) (o * 2));
        static const uint32_t kCrowd[6] = {0xB03030, 0x3050B0, 0xC0A030, 0xD0D0D0, 0x308040, 0xA04090};
        return (hsh & 3) == 0 ? 0x202028 : mix(kCrowd[hsh % 6], 0x202028, this->day ? 90 : 150);
      }
      if (o > R + 0.6f)
        return this->day ? 0xE8E8EC : 0xB8B8C0;  // the outer SAFER wall
      if (o >= -R - 0.1f) {
        // Banked: darker low, lit toward the wall
        const int t = clampi((int) ((o + R) * 256 / (2 * R)), 0, 256);
        const uint32_t c = mix(0x24242C, 0x5A5A66, t);
        return this->day ? c : mix(c, 0, 70);
      }
      if (o >= -R - 1.1f)
        return this->day ? 0x8A909C : 0x585C66;  // the asphalt's apron edge
      if (!front(*this->c, i) || !this->big)
        return 1;
      if (o >= -R - 1.6f)
        return 0xC8C8D0;  // the pit wall
      if (o >= -R - 2.6f)
        return (i % 4 == 0) && o < -R - 2.1f ? 0xE0E0E0 : 0x3C3C46;  // pit road, its boxes
      return 1;
    }
  };
  struct Stroke {
    const Pen *pen;
    Col col;
    uint32_t operator()(int i, float o) const { return this->col(i, o); }
  } st{&pen, Col{&pen, &c, R, c.oval, day, big}};
  // Outermost first: stands, wall, asphalt, apron, pits
  const float out = c.oval ? R + (big ? 4.5f : 1.0f) : (float) R;
  for (float o = out; o >= (c.oval ? -R - (big ? 2.5f : 1.0f) : -R) - 1e-3f; o -= 0.5f)
    stroke(c, sign, o, st);
  // Kerbs on a circuit's tight corners, outside
  if (!c.oval)
    for (int i = 0; i < c.n; i++) {
      float ax, ay, bx, by;
      tangent(c, (i + c.n - 3) % c.n, ax, ay);
      tangent(c, (i + 3) % c.n, bx, by);
      const float cross = ax * by - ay * bx;
      if (fabsf(cross) < 0.55f)
        continue;
      float tx, ty;
      tangent(c, i, tx, ty);
      const float side = cross * sign > 0 ? -1.0f : 1.0f, o = (R + 1) * side;
      pen.put((int) lroundf(c.sx[i] / 16.0f - ty * sign * o), (int) lroundf(c.sy[i] / 16.0f + tx * sign * o),
              (i / 2) & 1 ? 0xE02020 : 0xF0F0F0);
    }
  // A chequered strip across the start
  for (int k = -1; k <= 0; k++) {
    const int i = (k + c.n) % c.n;
    float tx, ty;
    tangent(c, i, tx, ty);
    const int w = c.oval ? R : R + 1;
    for (int o = -w; o <= w; o++)
      pen.put((int) lroundf(c.sx[i] / 16.0f - ty * sign * o), (int) lroundf(c.sy[i] / 16.0f + tx * sign * o),
              ((o + k) & 1) ? 0x101010 : 0xF4F4F4);
  }
}

AppSky still_key(const AppSky &s) {
  AppSky k;
  k.w = s.w;
  k.h = s.h;
  k.scene = s.scene;
  k.track = s.track;
  k.race = (uint8_t) (s.race & kTrackRev);
  k.flags = (uint8_t) (s.flags & kSkyDay);
  return k;
}

uint32_t darker(uint32_t c, int k) { return mix(c, 0, k); }

// A car at sample u; leader, followed outlines
void car(const Pen &p, const TrackCache &c, int u, uint32_t body, bool lead, bool ring) {
  const int i = ((u % c.n) + c.n) % c.n;
  const int x = (c.sx[i] + 8) >> 4, y = (c.sy[i] + 8) >> 4;
  float tx, ty;
  tangent(c, i, tx, ty);
  if (!c.oval) {
    if (ring)
      for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
          if (abs(dx) == 2 || abs(dy) == 2)
            p.put(x + dx, y + dy, 0xFFC800);
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++)
        p.put(x + dx, y + dy, lead && dx == 0 && dy == 0 ? 0xFFFFFF : body);
    return;
  }
  // Long side along the dominant axis, nose ahead
  const bool horiz = fabsf(tx) >= fabsf(ty);
  const int dir = horiz ? (tx >= 0 ? 1 : -1) : (ty >= 0 ? 1 : -1);
  auto at = [&](int along, int across, uint32_t col) {
    if (horiz)
      p.put(x + along * dir, y + across, col);
    else
      p.put(x + across, y + along * dir, col);
  };
  if (ring || lead) {
    const uint32_t rc = ring ? 0xFFC800 : 0xFFFFFF;
    for (int a = -3; a <= 3; a++)
      for (int b = -2; b <= 2; b++)
        if ((abs(a) == 3) != (abs(b) == 2))
          at(a, b, rc);
  }
  for (int a = -2; a <= 2; a++)
    for (int b = -1; b <= 1; b++)
      at(a, b, a == -2 ? darker(body, 110) : a == 1 && b == 0 ? 0x101018 : body);
}

}  // namespace

uint32_t track_lap_ms(const AppSky &s, int length) {
  const bool oval = !track_is_road(s.track);
  // About a pixel each frame: smooth, not stepping
  uint32_t ms = (uint32_t) clampi(length * (oval ? 90 : 80), 6000, 30000);
  if ((s.race & kTrackState) == kTrackYellow)
    ms *= 2;
  return ms;
}

int track_car_back(const AppSky &s, int i, int length) {
  if (i <= 0 || length <= 0)
    return 0;
  const bool oval = !track_is_road(s.track);
  const int step = oval ? 7 : 5;
  const int state = s.race & kTrackState;
  if (state == kTrackYellow || state == kTrackDone || state == kTrackRed)
    return step * i;
  int back = 0;
  if ((s.race & kTrackByPos) != 0) {
    // The leader clear, a pack, a gap, the rest
    for (int k = 1; k <= i; k++)
      back += step + (k == 1 ? 5 : k == 4 ? 8 : 0);
    return back;
  }
  int total = 0;
  for (int k = 1; k < kTrackCars && k < s.cars; k++)
    total += std::max(step, s.gap[k] * length / 256);
  const int room = length * 4 / 5;
  for (int k = 1; k <= i && k < kTrackCars; k++) {
    int g = std::max(step, s.gap[k] * length / 256);
    if (total > room && total > step * (s.cars - 1))
      g = step + (g - step) * (room - step * (s.cars - 1)) / std::max(1, total - step * (s.cars - 1));
    back += std::max(step, g);
  }
  return back;
}

int track_cars_shown(const AppSky &s, int length) {
  const int cars = std::min<int>(s.cars, kTrackCars);
  int k = cars > 0 ? 1 : 0;
  // Half a lap at most: never a ring
  while (k < cars && track_car_back(s, k, length) <= length / 2)
    k++;
  return k;
}

bool track_paint(Px565 &out, const AppSky &s, uint32_t t, TrackCache *cache) {
  const int W = out.w, H = out.h;
  TrackCache *c = cache;
  // No still layer: black, never a heap copy each frame
  if (c == nullptr) {
    out.fill(0, 0, W, H, 0);
    return false;
  }
  const AppSky key = still_key(s);
  const bool stale = c->w != W || c->h != H || memcmp(&c->key, &key, sizeof key) != 0;
  if (stale) {
    c->key = key;
    c->w = (int16_t) W;
    c->h = (int16_t) H;
    Pen pen{c->base, W, H, W};
    build(*c, s, pen);
  }
  for (int y = 0; y < H; y++)
    memcpy(out.px + y * out.stride, c->base + y * W, (size_t) W * 2);
  Pen p{out.px, W, H, out.stride};
  const int n = c->n, state = s.race & kTrackState;
  if (n > 0 && (s.race & kTrackPace) != 0) {
    // A pace marker laps, its tail fading
    const int u = (int) ((uint64_t) (t % 8000) * n / 8000);
    for (int k = 16; k >= 0; k--) {
      const int i = ((u - k) % n + n) % n;
      p.put((c->sx[i] + 8) >> 4, (c->sy[i] + 8) >> 4, mix(0xFFC800, 0x8C8C98, k * 16));
    }
  } else if (n > 0) {
    const bool moving = state == kTrackGreen || state == kTrackYellow;
    const uint32_t lap = track_lap_ms(s, n);
    // Parked or still: in order behind the line
    int u0 = moving ? (int) ((uint64_t) (t % lap) * n / lap) : n - 2;
    if (!moving || t == 0)
      u0 = n - 2;
    const bool blink = t == 0 || (t / 400) % 2 == 0;
    const int shown = track_cars_shown(s, n);
    // A followed car past them takes the last place
    int last = shown - 1;
    for (int i = std::min<int>(s.cars, kTrackCars) - 1; i >= shown && last > 0; i--)
      if (((s.follow >> i) & 1) != 0 && ((s.follow >> last) & 1) == 0)
        last = i;
    for (int i = shown - 1; i >= 0; i--) {
      const int k = i == shown - 1 ? last : i;
      int u = u0 - track_car_back(s, i, n);
      if (moving && t != 0 && c->oval)
        u += (int) lroundf(sinf((float) t / 700.0f + i * 1.9f));
      car(p, *c, u, rgb_of(s.car[k]), i == 0, blink && ((s.follow >> k) & 1) != 0);
    }
    // A caution: the stripe at the line blinks yellow
    if (state == kTrackYellow && (t / 500) % 2 == 0)
      for (int i = 0; i < 2; i++)
        p.put((c->sx[i] + 8) >> 4, (c->sy[i] + 8) >> 4, 0xFFD000);
  }
  return stale;
}

}  // namespace espn
