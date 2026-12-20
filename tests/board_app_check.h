// Golf's and NASCAR's displays: a stand-in network and card checks.
#pragma once

#include <ArduinoJson.h>

#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "app_board.h"
#include "app_frame_check.h"

namespace board_check {

inline std::string slurp(const std::string &path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

// Bodies by a piece of their URL; down answers 500.
struct Net {
  std::map<std::string, std::string> bodies;
  bool down{false};
  int status{500};
  std::vector<std::string> asked;
};

inline std::string body_for(const Net &net, const std::string &url) {
  for (const auto &b : net.bodies)
    if (url.find(b.first) != std::string::npos)
      return b.second;
  return "";
}

// The body read as the firmware reads it.
inline bool read_body(espn::App &a, const std::string &body, int64_t now) {
  JsonDocument filter;
  if (!a.filter(filter)) {
    espn::AppTextStream in(body);
    return a.parse(in, now);
  }
  JsonDocument doc;
  return !deserializeJson(doc, body, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(40)) &&
         a.parse_doc(doc.as<JsonObjectConst>(), now);
}

// One due read; false when none.
inline bool serve(espn::App &a, int64_t now, Net &net) {
  espn::AppRequest rq;
  if (!a.request(now, rq))
    return false;
  net.asked.push_back(rq.url);
  const std::string body = body_for(net, rq.url);
  if (net.down || body.empty()) {
    a.ended(espn::AppResult{net.status, false, 0});
    a.apply(false, now);
    return true;
  }
  const bool ok = read_body(a, body, now);
  a.ended(espn::AppResult{200, false, 0});
  a.apply(ok, now);
  return true;
}

// Every read due now.
inline void settle(espn::App &a, int64_t now, Net &net) {
  for (int i = 0; i < 10 && a.poll_ms(now) == 0 && serve(a, now, net); i++) {
  }
}

struct Size {
  int w, h;
};
const Size kSizes[] = {{64, 64}, {128, 64}, {192, 64}, {256, 64}, {128, 128}};

// One card at one size, before the view's trim.
struct Drawn {
  espn::LbCard card;
  int w, h;
  espn::AppFrame f;
};

// Every card the rotation has now, at every size.
inline std::vector<Drawn> every_card(const espn::BoardApp &a, int64_t now) {
  std::vector<Drawn> out;
  espn::LbCard list[5];
  const size_t n = a.rotation(now, list, 5);
  for (size_t i = 0; i < n; i++) {
    int64_t t = now;
    for (int s = 0; s < 120 && a.card(t) != list[i]; s++)
      t++;
    for (const Size &z : kSizes) {
      Drawn d{list[i], z.w, z.h, espn::AppFrame{}};
      a.frame(z.w, z.h, t, d.f);
      out.push_back(std::move(d));
    }
  }
  return out;
}

// Everything a frame shows as text, for looking up words.
inline std::string frame_words(const espn::AppFrame &f) {
  std::string s = f.rows.title + "|" + f.rows.status + "|";
  for (size_t i = 0; i < f.rows.name.size(); i++)
    s += (i < f.rows.pos.size() ? f.rows.pos[i] : "") + " " + f.rows.name[i] + " " +
         (i < f.rows.value.size() ? f.rows.value[i] : "") + " " + (i < f.rows.detail.size() ? f.rows.detail[i] : "") + "|";
  for (const espn::AppText &t : f.texts)
    s += t.text + "|";
  return s;
}

// The cards' layouts, printed when GD_PRINT_CARDS is set.
inline void print_cards(const char *what, const std::vector<Drawn> &all) {
  if (getenv("GD_PRINT_CARDS") == nullptr)
    return;
  for (const Drawn &d : all) {
    printf("== %s %s %dx%d\n", what, espn::lb_card_key(d.card), d.w, d.h);
    printf("   rows title \"%s\" status \"%s\"\n", d.f.rows.title.c_str(), d.f.rows.status.c_str());
    for (size_t i = 0; i < d.f.rows.name.size(); i++)
      printf("   row %-3s %-12s %-4s %s\n", i < d.f.rows.pos.size() ? d.f.rows.pos[i].c_str() : "",
             d.f.rows.name[i].c_str(), i < d.f.rows.value.size() ? d.f.rows.value[i].c_str() : "",
             i < d.f.rows.detail.size() ? d.f.rows.detail[i].c_str() : "");
    for (const espn::AppText &t : d.f.texts)
      printf("   text %3d,%3d w%3d f%d \"%s\"\n", t.x, t.y, t.w, (int) t.font, t.text.c_str());
    if (d.f.bar.w > 0)
      printf("   bar %d,%d %dx%d\n", d.f.bar.x, d.f.bar.y, d.f.bar.w, d.f.bar.h);
    for (const espn::AppArt &a : d.f.art)
      printf("   art %d,%d\n", a.x, a.y);
    printf("   message \"%s\" ticker \"%s\"\n", d.f.message.c_str(), d.f.ticker.c_str());
  }
}

}  // namespace board_check
