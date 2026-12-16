// Creator Stats' accounts, reads and words (creators.h).
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif
#include "creators.h"

#include <cstdio>
#include <cstdlib>

namespace creators {

namespace {

bool lower_c(char c) { return c >= 'a' && c <= 'z'; }
bool upper_c(char c) { return c >= 'A' && c <= 'Z'; }
bool digit_c(char c) { return c >= '0' && c <= '9'; }
bool alnum_c(char c) { return lower_c(c) || upper_c(c) || digit_c(c); }

std::string lower(std::string s) {
  for (char &c : s)
    if (upper_c(c))
      c = (char) (c - 'A' + 'a');
  return s;
}

bool starts_ci(const std::string &s, const char *p) {
  const size_t n = strlen(p);
  return s.size() >= n && lower(s.substr(0, n)) == p;
}

// Drops a leading prefix, any case.
bool strip(std::string &s, const char *p) {
  if (!starts_ci(s, p))
    return false;
  s.erase(0, strlen(p));
  return true;
}

// Spaces off both ends; a link's scheme, www. and m.
std::string tidy(const std::string &in) {
  size_t a = 0, b = in.size();
  while (a < b && (in[a] == ' ' || in[a] == '\t'))
    a++;
  while (b > a && (in[b - 1] == ' ' || in[b - 1] == '\t'))
    b--;
  std::string s = in.substr(a, b - a);
  if (!strip(s, "https://"))
    strip(s, "http://");
  for (const char *p : {"www.", "m."}) {
    if (!starts_ci(s, p))
      continue;
    // Only before a service's own host
    const std::string rest = s.substr(strlen(p));
    if (starts_ci(rest, "youtube.com/") || starts_ci(rest, "bsky.app/") || starts_ci(rest, "github.com/"))
      s = rest;
    break;
  }
  return s;
}

// Up to the first / ? or #.
std::string part(const std::string &s) { return s.substr(0, s.find_first_of("/?#")); }

int hex(char c) {
  return digit_c(c) ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
}

// A pasted link's %XX, as bytes.
std::string unescape(const std::string &s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size() && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0) {
      out += (char) (hex(s[i + 1]) * 16 + hex(s[i + 2]));
      i += 2;
    } else {
      out += s[i];
    }
  }
  return out;
}

bool all_of(const std::string &s, size_t from, bool (*ok)(char)) {
  for (size_t i = from; i < s.size(); i++)
    if (!ok(s[i]))
      return false;
  return true;
}

bool id_c(char c) { return alnum_c(c) || c == '-' || c == '_'; }
bool repo_c(char c) { return id_c(c) || c == '.'; }
bool user_c(char c) { return alnum_c(c) || c == '_'; }
bool gh_c(char c) { return alnum_c(c) || c == '-'; }

// A handle's characters, counted as letters; -1 refused.
int handle_chars(const std::string &s) {
  int n = 0;
  for (size_t i = 0; i < s.size(); n++) {
    const unsigned char c = (unsigned char) s[i];
    if (c < 0x80) {
      if (!id_c((char) c) && c != '.')
        return -1;
      i++;
      continue;
    }
    // Well-formed UTF-8 only, as the page decodes
    const size_t more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
    if (c < 0xC2 || c > 0xF4 || i + more >= s.size())
      return -1;
    const unsigned char lo = c == 0xE0 ? 0xA0 : c == 0xF0 ? 0x90 : 0x80;
    const unsigned char hi = c == 0xED ? 0x9F : c == 0xF4 ? 0x8F : 0xBF;
    for (size_t k = 1; k <= more; k++) {
      const unsigned char b = (unsigned char) s[i + k];
      if (b < (k == 1 ? lo : 0x80) || b > (k == 1 ? hi : 0xBF))
        return -1;
    }
    i += more + 1;
  }
  return n;
}

// Lowercase a-z 0-9 - labels, two or more, no address.
bool domain_ok(const std::string &d) {
  if (d.empty() || d.size() > kHandleMax || d.front() == '.' || d.back() == '.')
    return false;
  size_t start = 0;
  int labels = 0;
  bool numeric = true;
  while (start <= d.size()) {
    size_t end = d.find('.', start);
    if (end == std::string::npos)
      end = d.size();
    const std::string l = d.substr(start, end - start);
    if (l.empty() || l.size() > 63 || l.front() == '-' || l.back() == '-')
      return false;
    for (char c : l) {
      if (!lower_c(c) && !digit_c(c) && c != '-')
        return false;
      numeric = numeric && digit_c(c);
    }
    labels++;
    start = end + 1;
  }
  return labels >= 2 && !numeric;
}

bool ends(const std::string &s, const char *t) {
  const size_t n = strlen(t);
  return s.size() >= n && s.compare(s.size() - n, n, t) == 0;
}

// Not a name on the home network.
bool public_host(const std::string &h) {
  static const char *const kLocal[] = {".local", ".lan", ".home", ".internal", ".localhost", ".arpa", ".localdomain"};
  if (!domain_ok(h))
    return false;
  for (const char *t : kLocal)
    if (ends(h, t))
      return false;
  // Never an address: lwIP reads digits and 0x
  const std::string tld = h.substr(h.rfind('.') + 1);
  return tld.rfind("xn--", 0) == 0 || all_of(tld, 0, lower_c);
}

bool youtube(std::string s, std::string &out) {
  // A legacy name, as saved
  if (s.rfind("user:", 0) == 0)
    s = "youtube.com/user/" + s.substr(5);
  if (strip(s, "youtube.com/")) {
    s = unescape(s);
    if (strip(s, "channel/")) {
      s = part(s);
    } else if (strip(s, "user/")) {
      s = part(s);
      if (s.empty() || s.size() > 30 || !all_of(s, 0, alnum_c))
        return false;
      out = "user:" + s;
      return true;
    } else if (!s.empty() && s[0] == '@') {
      s = part(s);
    } else {
      return false;  // c/ and other links: use the @handle
    }
  }
  if (s.size() == 24 && s[0] == 'U' && s[1] == 'C' && all_of(s, 2, id_c)) {
    out = s;
    return true;
  }
  if (!s.empty() && s[0] == '@')
    s.erase(0, 1);
  const int n = handle_chars(s);
  if (n < 3 || n > 30 || s.size() + 1 > kHandleMax)
    return false;
  out = "@" + s;
  return true;
}

bool bluesky(std::string s, std::string &out) {
  strip(s, "bsky.app/profile/");
  s = lower(part(s));
  if (!s.empty() && s[0] == '@')
    s.erase(0, 1);
  if (s.rfind("did:plc:", 0) == 0) {
    if (s.size() != 32)
      return false;
    for (size_t i = 8; i < s.size(); i++)
      if (!lower_c(s[i]) && !(s[i] >= '2' && s[i] <= '7'))
        return false;
    out = s;
    return true;
  }
  if (!s.empty() && s.find('.') == std::string::npos)
    s += ".bsky.social";
  if (!domain_ok(s))
    return false;
  out = s;
  return true;
}

bool mastodon(std::string s, std::string &out) {
  std::string user, host;
  const size_t slash = s.find("/@");
  if (slash != std::string::npos) {
    host = s.substr(0, slash);
    user = part(s.substr(slash + 2));
  } else {
    if (!s.empty() && s[0] == '@')
      s.erase(0, 1);
    const size_t at = s.find('@');
    if (at == std::string::npos)
      return false;
    user = s.substr(0, at);
    host = s.substr(at + 1);
  }
  host = lower(host);
  if (!host.empty() && host.back() == '/')
    host.pop_back();
  if (user.empty() || user.size() > 30 || !all_of(user, 0, user_c) || !public_host(host))
    return false;
  out = user + "@" + host;
  return out.size() <= kHandleMax;
}

bool gh_name(const std::string &s) {
  return !s.empty() && s.size() <= 39 && s.front() != '-' && s.back() != '-' && all_of(s, 0, gh_c);
}

bool github(std::string s, std::string &out) {
  strip(s, "github.com/");
  if (!s.empty() && s[0] == '@')
    s.erase(0, 1);
  // An organisation's page: its name
  if (strip(s, "orgs/"))
    s = part(s);
  s = s.substr(0, s.find_first_of("?#"));
  while (!s.empty() && s.back() == '/')
    s.pop_back();
  const size_t a = s.find('/');
  if (a == std::string::npos) {
    if (!gh_name(s))
      return false;
    out = s;
    return true;
  }
  const std::string owner = s.substr(0, a);
  std::string repo = part(s.substr(a + 1));
  if (ends(repo, ".git"))
    repo.resize(repo.size() - 4);
  if (!gh_name(owner) || repo.empty() || repo == "." || repo == ".." || !all_of(repo, 0, repo_c))
    return false;
  out = owner + "/" + repo;
  return out.size() <= kHandleMax;
}

bool same_ci(const char *a, const char *b) { return lower(a) == lower(b); }

bool slot_num(const std::string &v, int lo, int hi, int &out) {
  if (v.empty() || v.size() > 2 || !all_of(v, 0, digit_c))
    return false;
  out = atoi(v.c_str());
  return out >= lo && out <= hi;
}

void put(Slot &s, Svc v, const std::string &h) {
  s = Slot{};
  s.svc = (uint8_t) v;
  memcpy(s.handle, h.data(), h.size());
}

// Digits in threes: 2,420,000
std::string group3(uint64_t v) {
  char buf[32];
  snprintf(buf, sizeof buf, "%llu", (unsigned long long) v);
  std::string d = buf, out;
  for (size_t i = 0; i < d.size(); i++) {
    if (i > 0 && (d.size() - i) % 3 == 0)
      out += ',';
    out += d[i];
  }
  return out;
}

}  // namespace

const char *svc_key(Svc s) {
  static const char *const k[] = {"", "yt", "bs", "md", "gh"};
  return k[(int) s < kSvcCount ? (int) s : 0];
}

const char *svc_name(Svc s) {
  static const char *const k[] = {"", "YouTube", "Bluesky", "Mastodon", "GitHub"};
  return k[(int) s < kSvcCount ? (int) s : 0];
}

bool svc_parse(const std::string &key, Svc &out) {
  for (int i = 1; i < kSvcCount; i++)
    if (key == svc_key((Svc) i)) {
      out = (Svc) i;
      return true;
    }
  return false;
}

bool parse_handle(Svc s, const std::string &in, std::string &out) {
  out.clear();
  if (in.size() > kInputMax)
    return false;
  for (char c : in)
    if ((unsigned char) c < 0x20 || c == 0x7F)
      return false;
  std::string t = tidy(in);
  bool ok = false;
  switch (s) {
    case Svc::YOUTUBE:
      ok = youtube(t, out);
      break;
    case Svc::BLUESKY:
      ok = bluesky(t, out);
      break;
    case Svc::MASTODON:
      ok = mastodon(t, out);
      break;
    case Svc::GITHUB:
      ok = github(t, out);
      break;
    default:
      break;
  }
  if (!ok || out.empty() || out.size() > kHandleMax) {
    out.clear();
    return false;
  }
  return true;
}

bool key_ok(const char *key) {
  if (key == nullptr || strlen(key) != kKeyLen || strncmp(key, "AIza", 4) != 0)
    return false;
  for (size_t i = 4; i < kKeyLen; i++)
    if (!id_c(key[i]))
      return false;
  return true;
}

int slot_count(const Prefs &p) {
  int n = 0;
  while (n < kSlots && p.slots[n].svc != 0)
    n++;
  return n;
}

bool slot_valid(const Slot &s) {
  std::string out;
  return slot_svc(s) != Svc::NONE && parse_handle(slot_svc(s), s.handle, out) && out == s.handle;
}

void prefs_clean(Prefs &p) {
  if (p.ver != 1)
    p = Prefs{};
  Prefs q = p;
  memset(q.slots, 0, sizeof q.slots);
  int n = 0;
  for (Slot &s : p.slots) {
    s.handle[kHandleMax] = '\0';
    if (s.svc != 0)
      q.slots[n++] = s;
  }
  q.yt_key[kKeyLen] = '\0';
  p = q;
}

uint32_t slot_id(const Slot &s) {
  uint32_t h = 2166136261u ^ s.svc;
  for (const char *c = s.handle; *c != '\0'; c++)
    h = (h ^ (uint8_t) (upper_c(*c) ? *c - 'A' + 'a' : *c)) * 16777619u;
  return h | 1;
}

espn::AppSet creators_set(Prefs &p, const std::string &key, const std::string &value) {
  using espn::AppSet;
  Prefs w = p;
  const int n = slot_count(w);
  if (key == "cr") {
    const size_t a = value.find(','), b = a == std::string::npos ? a : value.find(',', a + 1);
    int at = 0;
    Svc v;
    std::string h;
    if (b == std::string::npos || !slot_num(value.substr(0, a), 0, n, at) ||
        !svc_parse(value.substr(a + 1, b - a - 1), v) || !parse_handle(v, value.substr(b + 1), h))
      return AppSet::REFUSED;
    for (int i = 0; i < n; i++)
      if (i + 1 != at && w.slots[i].svc == (uint8_t) v && same_ci(w.slots[i].handle, h.c_str()))
        return AppSet::REFUSED;  // the account is already listed
    if (at == 0 && n >= kSlots)
      return AppSet::REFUSED;
    put(w.slots[at == 0 ? n : at - 1], v, h);
  } else if (key == "crdel") {
    int at = 0;
    if (!slot_num(value, 1, n, at))
      return AppSet::REFUSED;
    for (int i = at - 1; i + 1 < kSlots; i++)
      w.slots[i] = w.slots[i + 1];
    w.slots[kSlots - 1] = Slot{};
  } else if (key == "crmove") {
    const size_t c = value.find(',');
    int from = 0, to = 0;
    if (c == std::string::npos || !slot_num(value.substr(0, c), 1, n, from) || !slot_num(value.substr(c + 1), 1, n, to))
      return AppSet::REFUSED;
    const Slot s = w.slots[from - 1];
    for (int i = from - 1; i < to - 1; i++)
      w.slots[i] = w.slots[i + 1];
    for (int i = from - 1; i > to - 1; i--)
      w.slots[i] = w.slots[i - 1];
    w.slots[to - 1] = s;
  } else if (key == "crytkey") {
    memset(w.yt_key, 0, sizeof w.yt_key);
    if (value != "none") {
      if (!key_ok(value.c_str()))
        return AppSet::REFUSED;
      memcpy(w.yt_key, value.data(), kKeyLen);
    }
  } else {
    return AppSet::REFUSED;
  }
  if (memcmp(&w, &p, sizeof w) == 0)
    return AppSet::SAME;
  p = w;
  return AppSet::CHANGED;
}

std::string count_short(uint64_t v) {
  if (v < 10000)
    return group3(v);
  static const char kUnit[] = {'K', 'M', 'B'};
  int u = v >= 1000000000ull ? 2 : v >= 1000000ull ? 1 : 0;
  const uint64_t div = u == 2 ? 1000000000ull : u == 1 ? 1000000ull : 1000ull;
  const uint64_t whole = v / div;
  char buf[16];
  if (whole >= 1000)
    return "999B";
  if (whole >= 100) {
    snprintf(buf, sizeof buf, "%llu%c", (unsigned long long) whole, kUnit[u]);
    return buf;
  }
  // Fractions cut, never rounded up
  const int places = whole >= 10 ? 1 : 2;
  const uint64_t frac = (v % div) / (places == 1 ? div / 10 : div / 100);
  snprintf(buf, sizeof buf, places == 1 ? "%llu.%01llu" : "%llu.%02llu", (unsigned long long) whole,
           (unsigned long long) frac);
  std::string s = buf;
  while (s.back() == '0')
    s.pop_back();
  if (s.back() == '.')
    s.pop_back();
  return s + kUnit[u];
}

std::string count_full(uint64_t v) { return group3(v); }

std::string short_handle(const Slot &s, size_t chars) {
  std::string h = s.handle;
  switch (slot_svc(s)) {
    case Svc::YOUTUBE:
      if (h.rfind("user:", 0) == 0)
        h.erase(0, 5);
      break;
    case Svc::BLUESKY:
      if (ends(h, ".bsky.social"))
        h.resize(h.size() - 12);
      break;
    case Svc::MASTODON:
      h = h.substr(0, h.find('@'));
      break;
    case Svc::GITHUB:
      if (h.size() > chars && h.find('/') != std::string::npos)
        h = h.substr(h.find('/') + 1);
      break;
    default:
      break;
  }
  h = esphome::gameday::panel_text(h);
  // Whole letters only
  size_t i = 0, k = 0;
  for (; i < h.size(); i++)
    if (((unsigned char) h[i] & 0xC0) != 0x80 && k++ == chars)
      break;
  return h.substr(0, i);
}

std::string full_handle(const Slot &s) {
  std::string h = s.handle;
  if (slot_svc(s) == Svc::MASTODON)
    return "@" + h;
  if (h.rfind("user:", 0) == 0)
    return h.substr(5);
  return h;
}

const char *value_label(const Slot &s, bool hidden, int k, uint64_t v) {
  static const char *const kWords[][3] = {{"", "", ""},
                                          {"subscribers", "views", "videos"},
                                          {"followers", "posts", ""},
                                          {"followers", "posts", ""},
                                          {"followers", "repos", ""}};
  static const char *const kOne[][3] = {{"", "", ""},
                                        {"subscriber", "view", "video"},
                                        {"follower", "post", ""},
                                        {"follower", "post", ""},
                                        {"follower", "repo", ""}};
  static const char *const kRepo[2][2] = {{"stars", "forks"}, {"star", "fork"}};
  if (k < 0 || k > 2)
    return "";
  const int one = v == 1 ? 1 : 0;
  if (slot_repo(s))
    return k < 2 ? kRepo[one][k] : "";
  const int i = (int) slot_svc(s);
  // Hidden subscribers: views first
  const int j = slot_svc(s) == Svc::YOUTUBE && hidden ? k + 1 : k;
  if (j > 2)
    return "";
  return one ? kOne[i][j] : kWords[i][j];
}

std::string url_escape(const std::string &s) {
  static const char kHex[] = "0123456789ABCDEF";
  std::string out;
  for (char c : s) {
    if (alnum_c(c) || c == '-' || c == '.' || c == '_' || c == '~') {
      out += c;
    } else {
      out += '%';
      out += kHex[((unsigned char) c) >> 4];
      out += kHex[((unsigned char) c) & 15];
    }
  }
  return out;
}

std::string mastodon_host(const Slot &s) {
  if (slot_svc(s) != Svc::MASTODON)
    return "";
  const char *at = strchr(s.handle, '@');
  return at != nullptr ? at + 1 : "";
}

std::string read_url(const Slot &s) {
  const std::string h = s.handle;
  switch (slot_svc(s)) {
    case Svc::YOUTUBE: {
      std::string q = h.rfind("user:", 0) == 0 ? "forUsername=" + url_escape(h.substr(5))
                      : h[0] == '@'            ? "forHandle=" + url_escape(h)
                                               : "id=" + url_escape(h);
      return "https://youtube.googleapis.com/youtube/v3/channels?part=statistics&fields=items%2Fstatistics&" + q;
    }
    case Svc::BLUESKY:
      return "https://public.api.bsky.app/xrpc/app.bsky.actor.getProfile?actor=" + url_escape(h);
    case Svc::MASTODON: {
      const size_t at = h.find('@');
      return "https://" + h.substr(at + 1) + "/api/v1/accounts/lookup?acct=" + url_escape(h.substr(0, at));
    }
    case Svc::GITHUB: {
      const size_t a = h.find('/');
      if (a == std::string::npos)
        return "https://api.github.com/users/" + url_escape(h);
      return "https://api.github.com/repos/" + url_escape(h.substr(0, a)) + "/" + url_escape(h.substr(a + 1));
    }
    default:
      return "";
  }
}

void fill_filter(Svc s, JsonDocument &f) {
  switch (s) {
    case Svc::YOUTUBE: {
      JsonObject st = f["items"][0]["statistics"].to<JsonObject>();
      for (const char *k : {"subscriberCount", "viewCount", "videoCount", "hiddenSubscriberCount"})
        st[k] = true;
      f["error"]["errors"][0]["reason"] = true;
      f["error"]["details"][0]["reason"] = true;
      break;
    }
    case Svc::BLUESKY:
      for (const char *k : {"followersCount", "postsCount", "error"})
        f[k] = true;
      break;
    case Svc::MASTODON:
      for (const char *k : {"followers_count", "statuses_count"})
        f[k] = true;
      break;
    default:
      for (const char *k : {"followers", "public_repos", "stargazers_count", "forks_count"})
        f[k] = true;
      break;
  }
}

namespace {

// A count as a number or text; false if neither.
bool count(JsonVariantConst v, uint64_t &out) {
  if (v.is<uint64_t>()) {
    out = v.as<uint64_t>();
    return true;
  }
  const char *s = v.as<const char *>();
  if (s == nullptr || *s == '\0')
    return false;
  for (const char *c = s; *c != '\0'; c++)
    if (!digit_c(*c))
      return false;
  out = strtoull(s, nullptr, 10);
  return true;
}

}  // namespace

St youtube_reason(const char *r) {
  if (r == nullptr)
    return St::WAIT;
  static const struct {
    const char *reason;
    St st;
  } kMap[] = {{"API_KEY_INVALID", St::BADKEY},     {"keyInvalid", St::BADKEY},
              {"quotaExceeded", St::QUOTA},        {"dailyLimitExceeded", St::QUOTA},
              {"accessNotConfigured", St::APIOFF}, {"SERVICE_DISABLED", St::APIOFF},
              {"channelNotFound", St::NOTFOUND},   {"rateLimitExceeded", St::RATE},
              {"userRateLimitExceeded", St::RATE}, {"forbidden", St::REFUSED}};
  for (const auto &m : kMap)
    if (strcmp(r, m.reason) == 0)
      return m.st;
  // API_KEY_SERVICE_BLOCKED, ..._IP_ADDRESS_BLOCKED and kin
  return strstr(r, "BLOCKED") != nullptr ? St::BLOCKED : St::WAIT;
}

bool read_doc(Svc s, bool repo, JsonObjectConst root, Read &out) {
  out = Read{};
  uint64_t a = 0, b = 0, c = 0;
  switch (s) {
    case Svc::YOUTUBE: {
      JsonObjectConst err = root["error"];
      if (!err.isNull()) {
        // details name the key's problem, errors the rest
        St why = youtube_reason(err["details"][0]["reason"]);
        if (why == St::WAIT)
          why = youtube_reason(err["errors"][0]["reason"]);
        out.why = why == St::WAIT ? St::REFUSED : why;
        return false;
      }
      JsonObjectConst st = root["items"][0]["statistics"];
      if (st.isNull()) {
        out.why = St::NOTFOUND;
        return false;
      }
      out.hidden = st["hiddenSubscriberCount"] | false;
      if (!count(st["viewCount"], b))
        return false;
      count(st["videoCount"], c);
      const bool subs = !out.hidden && count(st["subscriberCount"], a);
      out.hidden = !subs;
      if (subs) {
        out.v[0] = a;
        out.v[1] = b;
        out.v[2] = c;
        out.n = 3;
      } else {
        out.v[0] = b;
        out.v[1] = c;
        out.n = 2;
      }
      return true;
    }
    case Svc::BLUESKY:
      if (!root["error"].isNull()) {
        out.why = St::NOTFOUND;
        return false;
      }
      if (!count(root["followersCount"], a) || !count(root["postsCount"], b))
        return false;
      break;
    case Svc::MASTODON:
      if (!count(root["followers_count"], a) || !count(root["statuses_count"], b))
        return false;
      break;
    default:
      if (!count(root[repo ? "stargazers_count" : "followers"], a) ||
          !count(root[repo ? "forks_count" : "public_repos"], b))
        return false;
      break;
  }
  out.v[0] = a;
  out.v[1] = b;
  out.n = 2;
  return true;
}

int64_t next_quota_reset(int64_t now) {
  const int64_t day = 86400, at = 8 * 3600;
  int64_t t = now - (now % day + day) % day + at;
  return t > now ? t : t + day;
}

const char *st_key(St s) {
  static const char *const k[] = {"wait",     "ok",     "nokey", "badkey",  "refused", "apioff", "blocked",
                                  "quota",    "notfound", "signin", "limit", "unreach", "bad",    "unreach"};
  return k[(int) s <= (int) St::RATE ? (int) s : 0];
}

void st_lines(St s, Svc v, const char *&a, const char *&b) {
  static const char *const k[][2] = {{"Checking", ""},          {"", ""},
                                     {"Needs a key", "see page"}, {"Key not", "accepted"},
                                     {"Key", "refused"},        {"Turn on the", "YouTube API"},
                                     {"Key blocks", "YouTube"}, {"Daily quota", "used up"},
                                     {"Not found", "check name"}, {"Server needs", "sign-in"},
                                     {"Hourly limit", "try later"}, {"Can't reach", ""},
                                     {"Check it on", "the page"}, {"Can't reach", ""}};
  const int i = (int) s <= (int) St::RATE ? (int) s : 0;
  a = k[i][0];
  b = k[i][1];
  if (s == St::UNREACH || s == St::RATE)
    b = svc_name(v);
}

const char *st_word(St s) {
  static const char *const k[] = {"Checking", "",          "No key",  "Bad key", "Refused",  "API off",  "Blocked",
                                  "No quota", "Not found", "Sign-in", "Limit",   "No answer", "Check it", "No answer"};
  return k[(int) s <= (int) St::RATE ? (int) s : 0];
}

std::string st_phrase(St s, const Slot &slot) {
  const Svc v = slot_svc(slot);
  const std::string host = v == Svc::MASTODON ? mastodon_host(slot) : std::string(svc_name(v));
  switch (s) {
    case St::NOKEY:
      return "add a YouTube key on the device page";
    case St::BADKEY:
      return "YouTube didn't accept the key";
    case St::REFUSED:
      return "YouTube refused the key";
    case St::APIOFF:
      return "turn on YouTube Data API v3 for the key";
    case St::BLOCKED:
      return "the key isn't allowed to use YouTube Data API v3";
    case St::QUOTA:
      return "today's YouTube quota is used up, back after midnight Pacific";
    case St::NOTFOUND:
      return "not found on " + host;
    case St::SIGNIN:
      return host + " only answers signed-in apps";
    case St::LIMIT:
      return "GitHub's hourly limit is used up, trying again soon";
    case St::UNREACH:
    case St::RATE:
      return "can't reach " + host;
    case St::BAD:
      return "check this account on the device page";
    default:
      return "checking";
  }
}

}  // namespace creators
