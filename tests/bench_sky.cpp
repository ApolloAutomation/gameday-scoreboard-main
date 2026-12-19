// Weather's scene per frame: direct paint against the kept layer.
#include <chrono>
#include <cstdio>
#include <vector>

#include "sky.h"
#include "track.h"

#include <utility>

using namespace espn;

namespace {

struct Case {
  const char *name;
  int land, elev;
  uint8_t cover, fall, rate, storm, fog, wind, ground;
};
const Case kCases[] = {
    {"clear", 0, 40, 0, 0, 0, 0, 0, 0, 0},     {"cloudy", 4, 20, 2, 0, 0, 0, 0, 0, 0},
    {"overcast", 1, 20, 3, 0, 0, 0, 0, 0, 0},  {"rain", 0, 15, 3, 1, 2, 0, 0, 1, 1},
    {"storm", 2, 15, 3, 1, 2, 1, 0, 0, 1},     {"snow", 4, -20, 3, 2, 1, 0, 0, 0, 2},
    {"fog", 3, 8, 2, 0, 0, 0, 1, 0, 0},        {"night", 2, -30, 0, 0, 0, 0, 0, 0, 0},
    {"coast dusk", 3, 3, 1, 0, 0, 0, 0, 0, 0}, {"windy", 0, 30, 2, 0, 0, 0, 0, 1, 0},
};

double now_us() {
  return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

int main() {
  const int W = 128, H = 48, kFrames = 600;
  std::vector<uint64_t> mem((wx_cache_size() + 7) / 8);
  WxCache *c = reinterpret_cast<WxCache *>(mem.data());
  wx_cache_clear(c);
  std::vector<uint16_t> buf((size_t) W * H);
  Px565 p;
  p.px = buf.data();
  p.w = p.stride = W;
  p.h = H;
  p.clip = PxBox{0, 0, W, H};
  printf("%-11s %9s %9s %9s %9s %9s %6s\n", "128x48", "direct", "worst", "kept", "worst", "build", "ratio");
  double all_d = 0, all_k = 0;
  for (const Case &k : kCases) {
    AppSky s;
    s.w = W;
    s.h = H;
    s.scene = kSkyWeather;
    s.elev = (int8_t) k.elev;
    s.flags = (uint8_t) ((k.elev > 0 ? kSkyDay : 0) | kSkyWx | k.land << kSkyLandShift);
    s.cover = k.cover;
    s.fall = k.fall;
    s.rate = k.rate;
    s.storm = k.storm;
    s.fog = k.fog;
    s.wind = k.wind;
    s.ground = (uint8_t) (k.ground | 1 << 6);
    s.moon = 3;
    s.seed = 0x5EED * 7;
    s.home = 0xBEEF01u;
    s.tail = sky_calm(0, 10, 50, 24);
    double direct = 0, kept = 0, worst_d = 0, worst_k = 0, build = 0;
    for (int f = 0; f < kFrames; f++) {
      const uint32_t t = 600000 + (uint32_t) f * kSkyFrameMs;
      double a = now_us();
      sky_paint(p, s, t);
      double b = now_us();
      direct += b - a;
      worst_d = b - a > worst_d ? b - a : worst_d;
      a = now_us();
      const bool fresh = sky_paint(p, s, t, c);
      b = now_us();
      if (fresh) {
        build = b - a;
      } else {
        kept += b - a;
        worst_k = b - a > worst_k ? b - a : worst_k;
      }
    }
    direct /= kFrames;
    kept /= kFrames - 1;
    all_d += direct;
    all_k += kept;
    printf("%-11s %9.1f %9.1f %9.1f %9.1f %9.1f %6.1f\n", k.name, direct, worst_d, kept, worst_k, build, direct / kept);
  }
  printf("mean us a frame: direct %.1f, kept %.1f, %.1fx\n", all_d / 10, all_k / 10, all_d / all_k);
  // Weather's other boxes: bands, hazed air, the tall scene
  std::vector<uint16_t> big((size_t) kAppSkyMaxW * kAppSkyMaxH);
  p.px = big.data();
  for (const auto &b : {std::pair<int, int>{128, 64}, std::pair<int, int>{128, 18}, std::pair<int, int>{64, 14},
                        std::pair<int, int>{128, 40}})
    for (uint8_t haze : {0, 4}) {
      double sum = 0, worst = 0;
      int n = 0;
      for (const Case &k : kCases) {
        AppSky s;
        s.w = (uint8_t) b.first;
        s.h = (uint8_t) b.second;
        s.scene = kSkyWeather;
        s.elev = (int8_t) k.elev;
        s.flags = (uint8_t) ((k.elev > 0 ? kSkyDay : 0) | kSkyWx | k.land << kSkyLandShift);
        s.cover = k.cover;
        s.fall = k.fall;
        s.rate = k.rate;
        s.storm = k.storm;
        s.fog = k.fog;
        s.wind = k.wind;
        s.ground = (uint8_t) (k.ground | 1 << 6);
        s.haze = haze;
        s.seed = 0x5EED * 7;
        s.home = 0xBEEF01u;
        s.tail = b.second == 64 ? sky_calm(0, 2, 72, 54) : 0;
        p.w = p.stride = (int16_t) b.first;
        p.h = (int16_t) b.second;
        p.clip = PxBox{0, 0, (int16_t) b.first, (int16_t) b.second};
        for (int f = 0; f < kFrames; f++) {
          const double a = now_us();
          const bool fresh = sky_paint(p, s, 600000 + (uint32_t) f * kSkyFrameMs, c);
          const double d = now_us() - a;
          if (!fresh)
            sum += d, n++, worst = d > worst ? d : worst;
        }
      }
      printf("weather %3dx%-2d haze %d kept %6.1f worst %6.1f us\n", b.first, b.second, haze, sum / n, worst);
    }
  p.px = buf.data();
  // The racing track: still layer kept, ten cars over
  for (const char *where : {"Martinsville Speedway", "Daytona International Speedway", "Circuit of the Americas"}) {
    for (const auto &b : {std::pair<int, int>{58, 45}, std::pair<int, int>{128, 48}}) {
      AppSky s;
      s.w = (uint8_t) b.first;
      s.h = (uint8_t) b.second;
      s.scene = kSkyTrack;
      s.flags = kSkyDay;
      s.track = track_of_venue(where);
      s.race = kTrackByPos;
      s.cars = 10;
      p.w = p.stride = b.first;
      p.h = b.second;
      double kept = 0, worst = 0, build = 0;
      for (int f = 0; f < kFrames; f++) {
        const double a = now_us();
        const bool fresh = sky_paint(p, s, (uint32_t) f * kSkyFrameMs + 1, c);
        const double d = now_us() - a;
        if (fresh)
          build = d;
        else
          kept += d, worst = d > worst ? d : worst;
      }
      printf("track %-30s %3dx%-2d kept %6.1f worst %6.1f build %7.1f us\n", where, b.first, b.second,
             kept / (kFrames - 1), worst, build);
    }
  }
  return 0;
}
