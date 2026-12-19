// Review images: make -C tests review
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "gif_write.h"
#include "review_apps.h"
#include "review_boot.h"
#include "review_field.h"
#include "review_map.h"
#include "review_ticker.h"
#include "scene_render.h"

using namespace espn;

namespace {

void render(const std::string &dir, const ScenePlay &play, int w, int h, const Kit2 &kit, bool named, bool mirror,
            int feet = 0) {
  // The panel has no alternate colors
  const Kit2 bare{kit.name, kit.color, 0, kit.other, 0};
  const Scene sc = scene_of(play, w, h, bare, named, mirror, feet);
  std::vector<uint16_t> buf((size_t) w * h);
  GifWriter g;
  g.w = w;
  g.h = h;
  g.scale = 4;
  const std::vector<uint32_t> ts = scene_times(sc.args.kind);
  for (size_t i = 0; i < ts.size(); i++) {
    if (i == 0)
      scene_full(buf, sc, ts[0]);
    else
      scene_step(buf, sc, ts[i - 1], ts[i]);
    // Round each frame's end to centiseconds
    const int cs = i + 1 == ts.size() ? 150 : (int) ((ts[i + 1] + 5) / 10 - (ts[i] + 5) / 10);
    g.add(buf.data(), w, cs);
  }
  char name[128];
  snprintf(name, sizeof name, "/anim_%s_%dx%d_%s%s%s.gif", play.play, w, h, kit.name,
           mirror ? "_mirror" : "", feet == 0 ? "" : feet > 401 ? "_long" : "_short");
  const std::string path = dir + name;
  if (g.save(path))
    printf("%s  \"%s\" \"%s\"\n", path.c_str(), sc.say, sc.score);
  else
    fprintf(stderr, "can't write %s\n", path.c_str());
}

}  // namespace

// Optional second argument: one play, or anim_name's kind
int main(int argc, char **argv) {
  const std::string dir = argc > 1 ? argv[1] : "build/review";
  const std::string only = argc > 2 ? argv[2] : "";
  // Labels in spleen when REVIEW_FONTS names its BDFs
  if (only.empty() || only == "field") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d field views\n", render_field_views(dir, "fixtures", review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "field")
      return 0;
  }
  if (only.empty() || only == "map") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d radar maps\n", render_map_views(dir, "fixtures", review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "map")
      return 0;
  }
  if (only.empty() || only == "planes") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d plane radars\n", render_plane_views(dir, "fixtures", review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "planes")
      return 0;
  }
  if (only.empty() || only == "wide") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d wider reads\n", render_wide_views(dir, review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "wide")
      return 0;
  }
  if (only.empty() || only == "ticker") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d ticker rows\n", render_ticker_views(dir, review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "ticker")
      return 0;
  }
  if (only.empty() || only == "sky") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d plane skies\n", render_sky_views(dir, "fixtures", review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "sky")
      return 0;
  }
  if (only.empty() || only == "flights") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d flight screens\n", render_flight_views(dir, "fixtures", review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "flights")
      return 0;
  }
  if (only.empty() || only == "boot") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d start-up screens\n", render_boot_views(dir, review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "boot")
      return 0;
  }
  if (only.empty() || only == "weather") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d weather pages\n", render_weather_views(dir, "fixtures", review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "weather")
      return 0;
  }
  if (only.empty() || only == "wxscene") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d weather scenes\n", render_weather_scenes(dir, "fixtures", review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "wxscene")
      return 0;
  }
  if (only.empty() || only == "wxpages") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d weather page variants\n", render_weather_pages(dir, "fixtures", review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "wxpages")
      return 0;
  }
  if (only.empty() || only == "f1") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d F1 cards\n", render_f1_views(dir, review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "f1")
      return 0;
  }
  if (only.empty() || only == "markets") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d market cards\n", render_market_views(dir, review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "markets")
      return 0;
  }
  if (only.empty() || only == "golf") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d golf cards\n", render_golf_views(dir, review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "golf")
      return 0;
  }
  if (only.empty() || only == "nascar") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d NASCAR cards\n", render_nascar_views(dir, review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "nascar")
      return 0;
  }
  if (only.empty() || only == "creators") {
    const char *fonts = getenv("REVIEW_FONTS");
    printf("%d Creator Stats cards\n", render_creator_views(dir, review_fonts(fonts != nullptr ? fonts : "")));
    if (only == "creators")
      return 0;
  }
  // Golf's and NASCAR's: the Try it, then a name
  for (const ScenePlay &p : kCoursePlays) {
    if (!only.empty() && only != p.play && only != "course")
      continue;
    static const Kit2 kSample{"sample", 0x14284B, 0, 0x9E1B32, 0}, kNamed{"named", 0x14284B, 0, 0x9E1B32, 0};
    for (const auto &s : kSceneScreens) {
      render(dir, p, s[0], s[1], kSample, false, false);
      render(dir, p, s[0], s[1], kNamed, true, false);
    }
  }
  if (only == "course")
    return 0;
  for (const ScenePlay &p : kScenePlays) {
    const AnimKind k = anim_sample(p.play).args.kind;
    if (!only.empty() && only != anim_name(k) && only != p.play)
      continue;
    for (const auto &s : kSceneScreens) {
      // Navy: the Try it caption; the rest name a scorer
      for (int i = 0; i < 4; i++)
        render(dir, p, s[0], s[1], kReviewKits[i], i != 0, false);
      if (k != AnimKind::HOME_RUN)
        render(dir, p, s[0], s[1], kReviewKits[1], true, true);
      else
        for (int feet : {440, 360})
          render(dir, p, s[0], s[1], kReviewKits[1], true, false, feet);
    }
  }
  return 0;
}
