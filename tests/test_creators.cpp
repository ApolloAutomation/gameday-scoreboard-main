// Creator Stats: accounts, keys, counts, reads, waits, frames and state.
#include <ArduinoJson.h>

#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "app_creators.h"
#include "app_frame_check.h"
#include "board_layout.h"
#include "creators.h"

using namespace creators;
using espn::AppFrame;
using espn::AppRequest;
using espn::AppResult;
using espn::AppSet;

namespace {

int checks = 0;
int failures = 0;

#define CCHECK(cond, ...)                         \
  do {                                            \
    checks++;                                     \
    if (!(cond)) {                                \
      failures++;                                 \
      printf("FAIL %s:%d: ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);                        \
      printf("\n");                               \
    }                                             \
  } while (0)

std::string slurp(const std::string &name) {
  std::ifstream f("fixtures/" + name, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

bool has(const std::string &s, const std::string &p) { return s.find(p) != std::string::npos; }

// Keys made here, so none sits in the repo.
std::string test_key(char fill, const char *end = "k3Fz") { return "AIza" + std::string(31, fill) + end; }

std::string handle(Svc s, const std::string &in) {
  std::string out;
  return parse_handle(s, in, out) ? out : "-";
}

// 2026-12-16 12:00 UTC
constexpr int64_t kNow = 1797422400;

void test_handles() {
  // YouTube: handles, channel ids, legacy names, links
  CCHECK(handle(Svc::YOUTUBE, "@apolloautomation") == "@apolloautomation", "plain");
  CCHECK(handle(Svc::YOUTUBE, " apolloautomation ") == "@apolloautomation", "no @");
  CCHECK(handle(Svc::YOUTUBE, "https://www.youtube.com/@Example.Channel-1/videos") == "@Example.Channel-1", "%s",
         handle(Svc::YOUTUBE, "https://www.youtube.com/@Example.Channel-1/videos").c_str());
  CCHECK(handle(Svc::YOUTUBE, "m.youtube.com/@abc") == "@abc", "mobile link");
  CCHECK(handle(Svc::YOUTUBE, "UCaaaaaaaaaaaaaaaaaaaaaa") == "UCaaaaaaaaaaaaaaaaaaaaaa", "a channel id");
  CCHECK(handle(Svc::YOUTUBE, "youtube.com/channel/UCbbbbbbbbbbbbbbbbbbbb_-") == "UCbbbbbbbbbbbbbbbbbbbb_-", "id link");
  CCHECK(handle(Svc::YOUTUBE, "https://youtube.com/user/ExampleName") == "user:ExampleName", "legacy name");
  CCHECK(handle(Svc::YOUTUBE, "youtube.com/c/ExampleName") == "-", "custom links need the handle");
  CCHECK(handle(Svc::YOUTUBE, "@ab") == "-" && handle(Svc::YOUTUBE, "@" + std::string(31, 'a')) == "-", "3 to 30");
  CCHECK(handle(Svc::YOUTUBE, "@" + std::string(30, 'a')) != "-", "30 is fine");
  CCHECK(handle(Svc::YOUTUBE, "@two words") == "-" && handle(Svc::YOUTUBE, "@a/b?c") == "-", "spaces, slashes");
  // Other scripts count as letters, and links decode
  CCHECK(handle(Svc::YOUTUBE, "@\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86") == "@\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86",
         "three letters in another script");
  CCHECK(handle(Svc::YOUTUBE, "youtube.com/@%E3%81%82%E3%81%84%E3%81%86") == "@\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86",
         "an escaped link");
  CCHECK(handle(Svc::YOUTUBE, "@\x01\x02\x03") == "-" && handle(Svc::YOUTUBE, std::string(121, 'a')) == "-",
         "controls, too long");
  // Only UTF-8 the page would decode
  CCHECK(handle(Svc::YOUTUBE, "youtube.com/@%C3abc") == "-" && handle(Svc::YOUTUBE, "youtube.com/@abc%E3%81") == "-" &&
             handle(Svc::YOUTUBE, "youtube.com/@abc%C0%AE") == "-" && handle(Svc::YOUTUBE, "@abc\xED\xA0\x80") == "-" &&
             handle(Svc::YOUTUBE, "@abc\xF4\x90\x80\x80") == "-" && handle(Svc::YOUTUBE, "@ab\x80" "c") == "-",
         "broken UTF-8");
  CCHECK(handle(Svc::YOUTUBE, "@ab\xF0\x9F\x98\x80") == "@ab\xF0\x9F\x98\x80", "four bytes, one letter");
  // www. and m. go only before the service's host
  CCHECK(handle(Svc::YOUTUBE, "m.example") == "@m.example" && handle(Svc::YOUTUBE, "www.example") == "@www.example",
         "a handle that starts with m.");
  CCHECK(handle(Svc::YOUTUBE, "WWW.YouTube.com/@abc") == "@abc", "any case");

  // Bluesky: domains and dids
  CCHECK(handle(Svc::BLUESKY, "@Example.bsky.social") == "example.bsky.social", "lowercased");
  CCHECK(handle(Svc::BLUESKY, "https://bsky.app/profile/example.com") == "example.com", "a profile link");
  CCHECK(handle(Svc::BLUESKY, "example") == "example.bsky.social", "a bare name");
  CCHECK(handle(Svc::BLUESKY, "did:plc:abcdefghijklmnopqrstuvwx") == "did:plc:abcdefghijklmnopqrstuvwx", "a did");
  CCHECK(handle(Svc::BLUESKY, "m.example.com") == "m.example.com" &&
             handle(Svc::BLUESKY, "https://www.bsky.app/profile/example.com") == "example.com",
         "m. kept on a handle, www. off a link");
  CCHECK(handle(Svc::BLUESKY, "did:plc:short") == "-" && handle(Svc::BLUESKY, "-bad.example.com") == "-" &&
             handle(Svc::BLUESKY, "a..b") == "-" && handle(Svc::BLUESKY, "x_y.example.com") == "-",
         "bad domains");

  // Mastodon: the server's own name, never an address
  CCHECK(handle(Svc::MASTODON, "@example@mastodon.example") == "example@mastodon.example", "full address");
  CCHECK(handle(Svc::MASTODON, "example@Mastodon.Example") == "example@mastodon.example", "host lowercased");
  CCHECK(handle(Svc::MASTODON, "https://social.example.org/@example_1") == "example_1@social.example.org", "a link");
  CCHECK(handle(Svc::MASTODON, "@example") == "-" && handle(Svc::MASTODON, "example@localhost") == "-",
         "a server is needed, a public one");
  CCHECK(handle(Svc::MASTODON, "a@192.168.1.10") == "-" && handle(Svc::MASTODON, "a@box.local") == "-" &&
             handle(Svc::MASTODON, "a@nas.lan") == "-" && handle(Svc::MASTODON, "a@host.example:8080") == "-",
         "home addresses and ports");
  CCHECK(handle(Svc::MASTODON, "bad-name@mastodon.example") == "-", "user names are letters, digits, _");
  CCHECK(handle(Svc::MASTODON, "a@192.168.1.0x1") == "-" && handle(Svc::MASTODON, "a@0xc0.0xa8.0x1.0x1") == "-" &&
             handle(Svc::MASTODON, "a@0300.0250.1.1") == "-" && handle(Svc::MASTODON, "a@1.2.3.4x") == "-",
         "addresses in hex and octal");
  CCHECK(handle(Svc::MASTODON, "a@123.example") == "a@123.example" && handle(Svc::MASTODON, "a@example.xn--p1ai") ==
                                                                       "a@example.xn--p1ai",
         "a name's last part is letters");
  CCHECK(handle(Svc::MASTODON, "https://m.example.org/@name") == "name@m.example.org", "a server named m.");

  // GitHub: a user or a project
  CCHECK(handle(Svc::GITHUB, "example-user") == "example-user", "a user");
  CCHECK(handle(Svc::GITHUB, "https://github.com/example-org/example.repo/tree/main") == "example-org/example.repo",
         "a project link");
  CCHECK(handle(Svc::GITHUB, "github.com/example-org/example-repo.git") == "example-org/example-repo", ".git");
  CCHECK(handle(Svc::GITHUB, "-bad") == "-" && handle(Svc::GITHUB, std::string(40, 'a')) == "-" &&
             handle(Svc::GITHUB, "a/..") == "-" && handle(Svc::GITHUB, "a b") == "-",
         "bad names");
  CCHECK(handle(Svc::GITHUB, "https://github.com/orgs/Example-Org/repositories") == "Example-Org" &&
             handle(Svc::GITHUB, "github.com/orgs/Example-Org") == "Example-Org",
         "an organisation's link");
  CCHECK(handle(Svc::GITHUB, "m.example") == "-" && handle(Svc::GITHUB, "https://www.github.com/example") == "example",
         "m. on a name, www. on a link");
  CCHECK(handle(Svc::NONE, "x") == "-", "no service");
}

void test_keys() {
  CCHECK(key_ok(test_key('x').c_str()) && key_ok(("AIza" + std::string(35, '_')).c_str()), "a key's shape");
  CCHECK(!key_ok(("AIza" + std::string(34, 'x')).c_str()) && !key_ok(("AIza" + std::string(36, 'x')).c_str()),
         "exactly 39");
  CCHECK(!key_ok(("AIzb" + std::string(35, 'x')).c_str()) && !key_ok(("AIza" + std::string(34, 'x') + " ").c_str()),
         "the start, no spaces");
  // The likely wrong pastes
  CCHECK(!key_ok("123456789012-abcdefghijklmnopqrstuvwxyz012345.apps.googleusercontent.com") &&
             !key_ok(("GOCSPX-" + std::string(28, 'x')).c_str()) && !key_ok("") && !key_ok(nullptr),
         "a client id or secret");
}

std::string list_of(const Prefs &p) {
  std::string out;
  for (int i = 0; i < slot_count(p); i++)
    out += (out.empty() ? "" : ",") + std::string(svc_key(slot_svc(p.slots[i]))) + ":" + p.slots[i].handle;
  return out;
}

void test_set() {
  Prefs p;
  CCHECK(creators_set(p, "cr", "0,yt,@apolloautomation") == AppSet::CHANGED, "add");
  CCHECK(creators_set(p, "cr", "0,bs,example") == AppSet::CHANGED, "add bluesky");
  CCHECK(creators_set(p, "cr", "0,yt,@ApolloAutomation") == AppSet::REFUSED, "a duplicate, any case");
  CCHECK(creators_set(p, "cr", "0,gh,example-org/example-repo") == AppSet::CHANGED &&
             creators_set(p, "cr", "0,md,@example@mastodon.example") == AppSet::CHANGED,
         "four");
  CCHECK(list_of(p) == "yt:@apolloautomation,bs:example.bsky.social,gh:example-org/example-repo,md:example@mastodon.example",
         "%s", list_of(p).c_str());
  CCHECK(creators_set(p, "cr", "2,bs,example.bsky.social") == AppSet::SAME, "the same in place");
  CCHECK(creators_set(p, "cr", "2,bs,other") == AppSet::CHANGED && has(list_of(p), "bs:other.bsky.social"), "replace");
  CCHECK(creators_set(p, "cr", "9,bs,x") == AppSet::REFUSED && creators_set(p, "cr", "6,bs,x") == AppSet::REFUSED,
         "past the list");
  CCHECK(creators_set(p, "cr", "0,tw,example") == AppSet::REFUSED && creators_set(p, "cr", "0,yt") == AppSet::REFUSED &&
             creators_set(p, "cr", "0,yt,@a b") == AppSet::REFUSED && creators_set(p, "cr", "") == AppSet::REFUSED,
         "bad requests");
  CCHECK(creators_set(p, "cr", "0,gh,second-user") == AppSet::CHANGED && creators_set(p, "cr", "0,gh,third") ==
                                                                              AppSet::CHANGED,
         "six");
  CCHECK(creators_set(p, "cr", "0,gh,seventh") == AppSet::REFUSED, "six is the most");
  CCHECK(creators_set(p, "crmove", "6,1") == AppSet::CHANGED && std::string(p.slots[0].handle) == "third", "to the top");
  CCHECK(creators_set(p, "crmove", "1,6") == AppSet::CHANGED && std::string(p.slots[5].handle) == "third", "back down");
  CCHECK(creators_set(p, "crmove", "3,3") == AppSet::SAME && creators_set(p, "crmove", "7,1") == AppSet::REFUSED &&
             creators_set(p, "crmove", "1") == AppSet::REFUSED,
         "moves");
  CCHECK(creators_set(p, "crdel", "1") == AppSet::CHANGED && slot_count(p) == 5 &&
             std::string(p.slots[0].handle) == "other.bsky.social",
         "delete packs the list");
  CCHECK(creators_set(p, "crdel", "6") == AppSet::REFUSED && creators_set(p, "crdel", "0") == AppSet::REFUSED &&
             creators_set(p, "crdel", "x") == AppSet::REFUSED,
         "past the list");
  const std::string key = test_key('q');
  CCHECK(creators_set(p, "crytkey", key) == AppSet::CHANGED && std::string(p.yt_key) == key, "a key");
  CCHECK(creators_set(p, "crytkey", key) == AppSet::SAME, "the same key");
  CCHECK(creators_set(p, "crytkey", key.substr(1)) == AppSet::REFUSED && std::string(p.yt_key) == key, "bad key kept");
  CCHECK(creators_set(p, "crytkey", "none") == AppSet::CHANGED && p.yt_key[0] == '\0', "cleared");
  CCHECK(creators_set(p, "crytkey", "none") == AppSet::SAME, "cleared again");
  CCHECK(creators_set(p, "other", "1") == AppSet::REFUSED, "not its key");
}

void test_clean() {
  Prefs p;
  creators_set(p, "cr", "0,yt,@apolloautomation");
  creators_set(p, "cr", "0,gh,example-user");
  // A gap, a later service, a string with no end
  Prefs q = p;
  q.slots[2] = q.slots[1];
  q.slots[1] = Slot{};
  q.slots[3].svc = 9;
  memset(q.slots[3].handle, 'z', sizeof q.slots[3].handle);
  memset(q.yt_key, 'k', sizeof q.yt_key);
  prefs_clean(q);
  CCHECK(slot_count(q) == 3 && std::string(q.slots[1].handle) == "example-user", "packed, %d", slot_count(q));
  CCHECK(q.slots[2].svc == 9 && strlen(q.slots[2].handle) == kHandleMax && !slot_valid(q.slots[2]),
         "a slot it can't read is kept, unread");
  CCHECK(strlen(q.yt_key) == kKeyLen && !key_ok(q.yt_key), "the key ended");
  Prefs r;
  r.ver = 7;
  r.slots[0].svc = 1;
  prefs_clean(r);
  CCHECK(slot_count(r) == 0 && r.ver == 1, "another version starts empty");
  CCHECK(slot_id(p.slots[0]) != slot_id(p.slots[1]), "ids differ");
  Slot a = p.slots[0], b = p.slots[0];
  b.handle[1] = 'A';
  CCHECK(slot_id(a) == slot_id(b), "ids ignore case");
}

void test_counts() {
  struct Case {
    uint64_t v;
    const char *want;
  } cases[] = {{0, "0"},
               {999, "999"},
               {9999, "9,999"},
               {10000, "10K"},
               {12345, "12.3K"},
               {99999, "99.9K"},
               {100000, "100K"},
               {999999, "999K"},
               {1000000, "1M"},
               {1239999, "1.23M"},
               {2420000, "2.42M"},
               {2400000, "2.4M"},
               {12345678, "12.3M"},
               {999999999, "999M"},
               {1000000000, "1B"},
               {123456789012ull, "123B"},
               {999999999999ull, "999B"},
               {1000000000000ull, "999B"},
               {UINT64_MAX, "999B"}};
  for (const Case &c : cases)
    CCHECK(count_short(c.v) == c.want, "%llu: %s", (unsigned long long) c.v, count_short(c.v).c_str());
  // Never more than five, never above the count
  for (uint64_t v = 1; v < 2000000000000ull; v = v * 3 + 7) {
    const std::string s = count_short(v);
    double back = 0;
    char unit = s.back();
    std::string num;
    for (char c : s)
      if (c != ',' && c != 'K' && c != 'M' && c != 'B')
        num += c;
    back = atof(num.c_str()) * (unit == 'K' ? 1e3 : unit == 'M' ? 1e6 : unit == 'B' ? 1e9 : 1);
    CCHECK(s.size() <= 5 && back <= (double) v + 0.5, "%llu: %s", (unsigned long long) v, s.c_str());
  }
  CCHECK(count_full(2420000) == "2,420,000" && count_full(0) == "0" && count_full(999) == "999", "full");
}

Slot slot(Svc s, const char *h) {
  Slot out;
  out.svc = (uint8_t) s;
  strncpy(out.handle, h, kHandleMax);
  return out;
}

void test_words() {
  CCHECK(short_handle(slot(Svc::BLUESKY, "example.bsky.social"), 12) == "example", "bsky.social dropped");
  CCHECK(short_handle(slot(Svc::MASTODON, "example@mastodon.example"), 12) == "example", "the user part");
  CCHECK(short_handle(slot(Svc::GITHUB, "example-org/example-repo"), 12) == "example-repo", "the project alone");
  CCHECK(short_handle(slot(Svc::GITHUB, "a/b"), 12) == "a/b", "whole when it fits");
  CCHECK(short_handle(slot(Svc::YOUTUBE, "@apolloautomation"), 12) == "@apolloautom", "cut");
  CCHECK(short_handle(slot(Svc::YOUTUBE, "user:Example"), 12) == "Example", "a legacy name");
  CCHECK(full_handle(slot(Svc::MASTODON, "example@mastodon.example")) == "@example@mastodon.example", "full");
  const Slot yt = slot(Svc::YOUTUBE, "@x"), repo = slot(Svc::GITHUB, "o/r"), user = slot(Svc::GITHUB, "o");
  CCHECK(std::string(value_label(yt, false, 0, 5)) == "subscribers" && std::string(value_label(yt, false, 2, 1)) == "video",
         "labels");
  CCHECK(std::string(value_label(yt, true, 0, 5)) == "views" && std::string(value_label(yt, true, 2, 5)).empty(),
         "hidden: views first");
  CCHECK(std::string(value_label(repo, false, 0, 5)) == "stars" && std::string(value_label(user, false, 1, 5)) == "repos",
         "github");
  for (int s = 0; s <= (int) St::RATE; s++) {
    const char *a, *b;
    st_lines((St) s, Svc::MASTODON, a, b);
    CCHECK(strlen(a) <= 12 && strlen(b) <= 12 && strlen(st_word((St) s)) <= 9, "%d: %s / %s / %s", s, a, b,
           st_word((St) s));
  }
  CCHECK(has(st_phrase(St::NOTFOUND, slot(Svc::MASTODON, "a@social.example")), "social.example"),
         "Mastodon's not found names the server");
  CCHECK(next_quota_reset(kNow) == kNow + 20 * 3600 && next_quota_reset(kNow - 5 * 3600) == kNow - 4 * 3600,
         "08:00 UTC next");
}

void test_urls() {
  CCHECK(read_url(slot(Svc::YOUTUBE, "@apolloautomation")) ==
             "https://youtube.googleapis.com/youtube/v3/channels?part=statistics&fields=items%2Fstatistics&"
             "forHandle=%40apolloautomation",
         "%s", read_url(slot(Svc::YOUTUBE, "@apolloautomation")).c_str());
  CCHECK(has(read_url(slot(Svc::YOUTUBE, "UCaaaaaaaaaaaaaaaaaaaaaa")), "&id=UCaaaaaaaaaaaaaaaaaaaaaa"), "by id");
  CCHECK(has(read_url(slot(Svc::YOUTUBE, "user:Example")), "&forUsername=Example"), "by name");
  CCHECK(has(read_url(slot(Svc::YOUTUBE, "@\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86")), "forHandle=%40%E3%81%82"), "escaped");
  CCHECK(read_url(slot(Svc::BLUESKY, "example.bsky.social")) ==
             "https://public.api.bsky.app/xrpc/app.bsky.actor.getProfile?actor=example.bsky.social",
         "bluesky");
  CCHECK(read_url(slot(Svc::BLUESKY, "did:plc:abcdefghijklmnopqrstuvwx")) ==
             "https://public.api.bsky.app/xrpc/app.bsky.actor.getProfile?actor=did%3Aplc%3Aabcdefghijklmnopqrstuvwx",
         "a did");
  CCHECK(read_url(slot(Svc::MASTODON, "example@mastodon.example")) ==
             "https://mastodon.example/api/v1/accounts/lookup?acct=example",
         "mastodon");
  CCHECK(read_url(slot(Svc::GITHUB, "example-user")) == "https://api.github.com/users/example-user" &&
             read_url(slot(Svc::GITHUB, "example-org/example.repo")) ==
                 "https://api.github.com/repos/example-org/example.repo",
         "github");
  CCHECK(url_escape("a b&c=d/é") == "a%20b%26c%3Dd%2F%C3%A9", "%s", url_escape("a b&c=d/é").c_str());
}

// A fixture through the read's filter, as run_app_job_ does.
bool read_file(Svc s, bool repo, const std::string &body, Read &out) {
  JsonDocument f, d;
  fill_filter(s, f);
  if (deserializeJson(d, body, DeserializationOption::Filter(f), DeserializationOption::NestingLimit(40)))
    return false;
  return read_doc(s, repo, d.as<JsonObjectConst>(), out);
}

void test_parse() {
  Read r;
  CCHECK(read_file(Svc::YOUTUBE, false, slurp("creators_youtube_channel.json"), r) && r.n == 3 && r.v[0] == 2420000 &&
             r.v[1] == 123456789 && r.v[2] == 6000 && !r.hidden,
         "a channel");
  CCHECK(read_file(Svc::YOUTUBE, false, slurp("creators_youtube_hidden.json"), r) && r.hidden && r.n == 2 &&
             r.v[0] == 98765 && r.v[1] == 12,
         "hidden: views, videos");
  CCHECK(!read_file(Svc::YOUTUBE, false, slurp("creators_youtube_empty.json"), r) && r.why == St::NOTFOUND, "no channel");
  struct E {
    const char *file;
    St why;
  } errors[] = {{"creators_youtube_badkey.json", St::BADKEY},
                {"creators_youtube_quota.json", St::QUOTA},
                {"creators_youtube_apioff.json", St::APIOFF},
                {"creators_youtube_blocked.json", St::BLOCKED}};
  for (const E &e : errors)
    CCHECK(!read_file(Svc::YOUTUBE, false, slurp(e.file), r) && r.why == e.why, "%s: %s", e.file, st_key(r.why));
  CCHECK(youtube_reason("rateLimitExceeded") == St::RATE && youtube_reason("API_KEY_IP_ADDRESS_BLOCKED") == St::BLOCKED &&
             youtube_reason("somethingNew") == St::WAIT && youtube_reason(nullptr) == St::WAIT,
         "reasons");
  CCHECK(!read_file(Svc::YOUTUBE, false, "{\"error\":{\"code\":403}}", r) && r.why == St::REFUSED, "no reason");
  CCHECK(read_file(Svc::BLUESKY, false, slurp("creators_bluesky_profile.json"), r) && r.v[0] == 12345 && r.v[1] == 890,
         "bluesky");
  CCHECK(!read_file(Svc::BLUESKY, false, slurp("creators_bluesky_notfound.json"), r) && r.why == St::NOTFOUND,
         "bluesky's 400");
  CCHECK(read_file(Svc::MASTODON, false, slurp("creators_mastodon_lookup.json"), r) && r.v[0] == 4321 && r.v[1] == 765,
         "mastodon");
  CCHECK(!read_file(Svc::MASTODON, false, slurp("creators_mastodon_notfound.json"), r), "mastodon's 404 body");
  CCHECK(read_file(Svc::GITHUB, false, slurp("creators_github_user.json"), r) && r.v[0] == 1234 && r.v[1] == 42, "user");
  CCHECK(read_file(Svc::GITHUB, true, slurp("creators_github_repo.json"), r) && r.v[0] == 9876 && r.v[1] == 543, "repo");
  CCHECK(!read_file(Svc::GITHUB, true, slurp("creators_github_notfound.json"), r), "github's 404 body");
  CCHECK(!read_file(Svc::GITHUB, false, "{\"followers\":\"12x\",\"public_repos\":1}", r) &&
             !read_file(Svc::MASTODON, false, "[]", r) && !read_file(Svc::BLUESKY, false, "{\"followersCount\":-3}", r),
         "junk");
  // A long profile costs time; the filter drops it
  std::string big = slurp("creators_bluesky_profile.json");
  big.insert(big.find("\"description\":\"") + 15, std::string(12000, 'w'));
  JsonDocument f, d;
  fill_filter(Svc::BLUESKY, f);
  CCHECK(!deserializeJson(d, big, DeserializationOption::Filter(f)) && d.overflowed() == false && big.size() > 12000 &&
             read_doc(Svc::BLUESKY, false, d.as<JsonObjectConst>(), r) && r.v[0] == 12345,
         "a 12 KB bio");
}

// ---- The app ----------------------------------------------------------------------

struct Answer {
  int status{200};
  std::string body;
};
using Net = std::function<Answer(const AppRequest &, int64_t)>;

Answer file(const char *name, int status = 200) { return Answer{status, slurp(name)}; }

// One read as the component runs it; false: none due.
bool step(CreatorsApp &a, int64_t now, const Net &net, AppRequest *seen = nullptr) {
  AppRequest r;
  if (!a.request(now, r))
    return false;
  if (seen != nullptr)
    *seen = r;
  const Answer ans = net(r, now);
  bool ok = false;
  if (ans.status == 200 || (r.errors && ans.status >= 400 && ans.status <= 404)) {
    JsonDocument f, d;
    ok = a.filter(f) &&
         !deserializeJson(d, ans.body, DeserializationOption::Filter(f), DeserializationOption::NestingLimit(40)) &&
         a.parse_doc(d.as<JsonObjectConst>(), now);
  }
  a.ended(AppResult{ans.status, espn::is_throttle_status(ans.status), 0});
  a.apply(ok, now);
  return true;
}

Answer good(const AppRequest &r, int64_t) {
  if (has(r.url, "youtube"))
    return file("creators_youtube_channel.json");
  if (has(r.url, "bsky"))
    return file("creators_bluesky_profile.json");
  if (has(r.url, "/repos/"))
    return file("creators_github_repo.json");
  if (has(r.url, "github"))
    return file("creators_github_user.json");
  return file("creators_mastodon_lookup.json");
}

// Every account read at now.
void read_all(CreatorsApp &a, int64_t now, const Net &net) {
  for (int i = 0; i < 20 && step(a, now, net); i++) {
  }
}

void add_all(CreatorsApp &a, const std::string &key) {
  a.setup();
  a.set("cr", "0,yt,@apolloautomation");
  a.set("cr", "0,bs,example.bsky.social");
  a.set("cr", "0,md,example@mastodon.example");
  a.set("cr", "0,gh,example-user");
  a.set("cr", "0,gh,example-org/example-repo");
  a.set("cr", "0,yt,UCaaaaaaaaaaaaaaaaaaaaaa");
  if (!key.empty())
    a.set("crytkey", key);
}

std::string state_of(const CreatorsApp &a, int64_t now) {
  JsonDocument d;
  a.state(d.to<JsonObject>(), now);
  std::string out;
  serializeJson(d, out);
  return out;
}

// What a frame and its ticker say, all of it.
std::string frame_text(const AppFrame &f) {
  std::string out = f.ticker + "|" + f.message + "|" + f.rows.title;
  for (const auto &t : f.texts)
    out += "|" + t.text;
  return out;
}

void test_secret() {
  const std::string key = test_key('s', "Zq9w");
  CreatorsApp a;
  add_all(a, key);
  a.shown(true);
  std::vector<AppRequest> seen;
  for (int i = 0; i < 10; i++) {
    AppRequest r;
    if (!step(a, kNow, good, &r))
      break;
    seen.push_back(r);
  }
  CCHECK(seen.size() == 6, "six reads, %zu", seen.size());
  int with_key = 0;
  for (const AppRequest &r : seen) {
    CCHECK(!has(r.url, key) && !has(r.url, "key=") && !has(r.url, "AIza") && r.body.empty(), "no key in %s",
           r.url.c_str());
    bool agent = false;
    for (const auto &h : r.headers) {
      agent = agent || (h.name == "User-Agent" && has(h.value, "ApolloPulse/"));
      if (h.name == "X-Goog-Api-Key") {
        with_key++;
        CCHECK(h.value == key && has(r.url, "youtube.googleapis.com"), "the key goes to YouTube alone");
      }
    }
    CCHECK(agent, "the panel's User-Agent");
  }
  CCHECK(with_key == 2, "both YouTube reads carry it");
  const std::string st = state_of(a, kNow);
  CCHECK(!has(st, key) && !has(st, key.substr(0, 20)) && has(st, "\"end\":\"Zq9w\"") && has(st, "\"set\":true"),
         "the state masks it: %s", st.c_str());
  for (int w : {64, 128, 192, 256}) {
    AppFrame f;
    a.frame(w, w == 128 ? 128 : 64, kNow, f);
    CCHECK(!has(frame_text(f), "AIza"), "no key on the panel");
  }
  // The log's copy of a refused set
  espn::AppSlots slots;
  espn::app_register(slots, &a);
  CCHECK(std::string(espn::app_log_value(slots, "crytkey", key)) == "(hidden)", "a set key's value hidden");
  CCHECK(std::string(espn::app_log_value(slots, "cr", "0,yt,@x")) == "0,yt,@x", "others shown");
  CCHECK(a.secret("crytkey") && !a.secret("cr"), "secret keys");
  // A saved key that fails the check
  Prefs bad = a.saved();
  memset(bad.yt_key, 'k', kKeyLen);
  CreatorsApp b;
  memcpy(b.prefs(), &bad, sizeof bad);
  b.setup();
  CCHECK(has(state_of(b, kNow), "\"key\":{\"set\":true,\"ok\":false}") && !has(state_of(b, kNow), "kkkk"), "%s",
         state_of(b, kNow).c_str());
  CCHECK(b.status(0, kNow) == St::NOKEY, "a bad saved key reads nothing");
}

void test_states() {
  const std::string key = test_key('t');
  // No key: YouTube waits, the rest read
  CreatorsApp a;
  add_all(a, "");
  a.shown(true);
  read_all(a, kNow, good);
  CCHECK(a.status(0, kNow) == St::NOKEY && a.status(1, kNow) == St::OK && a.status(5, kNow) == St::NOKEY, "no key");
  a.set("crytkey", key);
  CCHECK(a.status(0, kNow) == St::WAIT && a.stat(0).check, "a key: a check owed");
  read_all(a, kNow + 1, good);
  CCHECK(a.status(0, kNow + 1) == St::OK && a.stat(0).v[0] == 2420000, "read");

  struct Case {
    const char *file;
    int status;
    St want;
  } cases[] = {{"creators_youtube_badkey.json", 400, St::BADKEY},
               {"creators_youtube_quota.json", 403, St::QUOTA},
               {"creators_youtube_apioff.json", 403, St::APIOFF},
               {"creators_youtube_blocked.json", 403, St::BLOCKED},
               {"creators_youtube_empty.json", 200, St::NOTFOUND}};
  for (const Case &c : cases) {
    CreatorsApp b;
    add_all(b, key);
    b.shown(true);
    read_all(b, kNow, [&](const AppRequest &r, int64_t n) { return has(r.url, "youtube") ? file(c.file, c.status) : good(r, n); });
    CCHECK(b.status(0, kNow) == c.want && b.status(1, kNow) == St::OK, "%s: %s", c.file, st_key(b.status(0, kNow)));
    if (c.want == St::QUOTA)
      CCHECK(b.host(CreatorsApp::HOST_YOUTUBE).until == next_quota_reset(kNow), "quota: until 08:00 UTC");
    if (c.want == St::NOTFOUND)
      CCHECK(b.status(5, kNow) == St::NOTFOUND, "the other channel too");
    else
      CCHECK(b.status(5, kNow) == c.want, "the key's state is every channel's");
  }
  // Not found, sign-in, limits by status alone
  CreatorsApp c;
  add_all(c, key);
  c.shown(true);
  read_all(c, kNow, [](const AppRequest &r, int64_t n) {
    if (has(r.url, "mastodon"))
      return Answer{401, "{\"error\":\"This API requires an authenticated user\"}"};
    if (has(r.url, "bsky"))
      return file("creators_bluesky_notfound.json", 400);
    if (has(r.url, "/users/"))
      return Answer{403, "{\"message\":\"API rate limit exceeded\"}"};
    if (has(r.url, "/repos/"))
      return file("creators_github_notfound.json", 404);
    return good(r, n);
  });
  CCHECK(c.status(1, kNow) == St::NOTFOUND && c.status(2, kNow) == St::SIGNIN && c.status(3, kNow) == St::LIMIT,
         "%s %s %s", st_key(c.status(1, kNow)), st_key(c.status(2, kNow)), st_key(c.status(3, kNow)));
  CCHECK(c.host(CreatorsApp::HOST_GITHUB).until >= kNow + 900, "GitHub's limit waits 15 minutes");
  const std::string st = state_of(c, kNow);
  CCHECK(has(st, "\"st\":\"notfound\"") && has(st, "\"st\":\"signin\"") && has(st, "\"st\":\"limit\""), "%s", st.c_str());
  // Three silent reads: can't reach, figures kept and grey
  CreatorsApp d;
  add_all(d, key);
  d.shown(true);
  read_all(d, kNow, good);
  for (int64_t t = kNow + 400; t < kNow + 3 * 3600; t += 60)
    while (step(d, t, [](const AppRequest &r, int64_t n) { return has(r.url, "bsky") ? Answer{0, ""} : good(r, n); })) {
    }
  CCHECK(d.status(1, kNow) == St::UNREACH && d.fresh(1, kNow + 3 * 3600), "can't reach, still shown");
  AppFrame dt;
  d.frame(128, 64, kNow + 3 * 3600, dt);
  CCHECK(has(dt.ticker, "Bluesky example.bsky.social 12.3K followers, 890 posts (can't reach Bluesky)"), "%s",
         dt.ticker.c_str());
  CCHECK(has(state_of(d, kNow + 3 * 3600), "\"st\":\"unreach\",\"main\":12345"), "%s",
         state_of(d, kNow + 3 * 3600).c_str());
}

// Reads per host over a run, 100 ms passes.
struct Sim {
  CreatorsApp *a{nullptr};
  bool on{true};
  int64_t epoch0{kNow};
  std::map<std::string, std::vector<int64_t>> reads;
  int spins{0};
  void go(int64_t seconds, const Net &net) {
    uint32_t ms = 1, last = 0;
    espn::HostWait wait;
    int64_t t = epoch0;
    for (; t < epoch0 + seconds; ms += 100, t = epoch0 + ms / 1000) {
      if (!espn::app_read_due(*this->a, this->on, false, wait, 0, last, ms, t))
        continue;
      AppRequest seen;
      if (!step(*this->a, t, net, &seen)) {
        this->spins++;
        continue;
      }
      last = ms;
      this->reads[espn::url_host(seen.url)].push_back(t - this->epoch0);
    }
  }
  size_t count(const char *host) const {
    auto it = this->reads.find(host);
    return it == this->reads.end() ? 0 : it->second.size();
  }
  size_t most_per_hour(const char *host) const {
    auto it = this->reads.find(host);
    size_t most = 0;
    if (it == this->reads.end())
      return 0;
    const auto &v = it->second;
    for (size_t i = 0, j = 0; i < v.size(); i++) {
      while (v[i] - v[j] >= 3600)
        j++;
      most = std::max(most, i - j + 1);
    }
    return most;
  }
};

void test_cadence() {
  const std::string key = test_key('c');
  CreatorsApp a;
  add_all(a, key);
  a.shown(true);
  Sim s;
  s.a = &a;
  s.go(6 * 3600, good);
  // Two channels every 10 minutes; Bluesky and Mastodon every 5
  CCHECK(s.count("youtube.googleapis.com") >= 70 && s.count("youtube.googleapis.com") <= 74, "YouTube %zu",
         s.count("youtube.googleapis.com"));
  CCHECK(s.count("public.api.bsky.app") >= 70 && s.count("public.api.bsky.app") <= 73, "Bluesky %zu",
         s.count("public.api.bsky.app"));
  CCHECK(s.count("mastodon.example") >= 70 && s.count("mastodon.example") <= 73, "Mastodon %zu",
         s.count("mastodon.example"));
  CCHECK(s.most_per_hour("api.github.com") <= 6 && s.count("api.github.com") >= 20, "GitHub %zu, %zu an hour",
         s.count("api.github.com"), s.most_per_hour("api.github.com"));
  CCHECK(s.spins < 100, "requests refused while due: %d", s.spins);

  // Six GitHub accounts: still six an hour
  CreatorsApp g;
  g.setup();
  for (const char *u : {"u-a", "u-b", "u-c", "u-d", "u-e", "u-f"})
    g.set("cr", std::string("0,gh,") + u);
  g.shown(true);
  Sim sg;
  sg.a = &g;
  sg.go(4 * 3600, good);
  CCHECK(sg.most_per_hour("api.github.com") <= 7, "six accounts: %zu an hour", sg.most_per_hour("api.github.com"));

  // Off screen: nothing, but one check after a change
  CreatorsApp o;
  add_all(o, key);
  o.shown(false);
  Sim so;
  so.a = &o;
  so.on = false;
  so.go(3600, good);
  CCHECK(so.count("youtube.googleapis.com") == 2 && so.count("public.api.bsky.app") == 1 &&
             so.count("api.github.com") == 2,
         "one check each after the change: %zu %zu %zu", so.count("youtube.googleapis.com"),
         so.count("public.api.bsky.app"), so.count("api.github.com"));
  Sim so2;
  so2.a = &o;
  so2.on = false;
  so2.go(3600, good);
  CCHECK(so2.reads.empty(), "then none off screen");
  // Booted with saved accounts: no read till shown
  CreatorsApp boot;
  memcpy(boot.prefs(), &o.saved(), sizeof(Prefs));
  boot.setup();
  boot.shown(false);
  Sim sb;
  sb.a = &boot;
  sb.on = false;
  sb.go(3600, good);
  CCHECK(sb.reads.empty(), "boot reads nothing off screen");

  // A dead server waits alone, doubling to an hour
  CreatorsApp m;
  m.setup();
  m.set("cr", "0,md,a@dead.example");
  m.set("cr", "0,md,b@alive.example");
  m.shown(true);
  Sim sm;
  sm.a = &m;
  sm.go(6 * 3600, [](const AppRequest &r, int64_t n) { return has(r.url, "dead") ? Answer{0, ""} : good(r, n); });
  CCHECK(sm.count("alive.example") >= 70, "the live server reads on: %zu", sm.count("alive.example"));
  CCHECK(sm.count("dead.example") <= 14 && sm.most_per_hour("dead.example") <= 8, "the dead one: %zu, %zu an hour",
         sm.count("dead.example"), sm.most_per_hour("dead.example"));
  CCHECK(m.stat(0).server.until - (kNow + 6 * 3600) <= 3600 + 450, "its wait is an hour at most");
  CCHECK(m.status(0, kNow) == St::UNREACH && m.status(1, kNow) == St::OK, "states");

  // YouTube's figures go after a day unread
  CreatorsApp y;
  add_all(y, key);
  y.shown(true);
  read_all(y, kNow, good);
  CCHECK(y.fresh(0, kNow + 86399) && !y.fresh(0, kNow + 86400) && y.fresh(1, kNow + 86400 * 3), "a day for YouTube");
  CCHECK(!has(state_of(y, kNow + 86400), "\"main\":2420000"), "not in the state");
  y.shown(false);
  AppRequest r;
  y.request(kNow + 86400, r);
  CCHECK(y.stat(0).n == 0 && y.stat(1).n > 0, "dropped once old");
}

void test_snapshot() {
  const std::string key = test_key('n');
  CreatorsApp a;
  add_all(a, key);
  a.shown(true);
  // A read in flight while the list changes
  AppRequest r;
  CCHECK(a.request(kNow, r) && has(r.url, "youtube"), "first: YouTube");
  a.set("crmove", "1,3");
  // A change makes the component drop the read
  a.dropped();
  CCHECK(std::string(a.saved().slots[2].handle) == "@apolloautomation" && a.stat(2).n == 0 && a.stat(0).n == 0,
         "nothing applied");
  read_all(a, kNow, good);
  CCHECK(a.status(2, kNow) == St::OK && a.stat(2).v[0] == 2420000, "read again where it moved");
  // Removed while read: dropped
  const int64_t later = kNow + 3600;
  CCHECK(a.request(later, r), "next");
  const std::string url = r.url;
  for (int i = 0; i < slot_count(a.saved()); i++)
    if (has(url, a.saved().slots[i].handle) || (has(url, "bsky") && a.saved().slots[i].svc == 2)) {
      a.set("crdel", std::to_string(i + 1));
      break;
    }
  a.dropped();
  CCHECK(slot_count(a.saved()) == 5, "deleted, nothing applied");
  // A worker given up on fails that read
  auto fails = [&a]() {
    int n = 0;
    for (int i = 0; i < kSlots; i++)
      n += a.stat(i).fails;
    return n;
  };
  const int before = fails();
  CCHECK(a.request(later, r), "another");
  a.request(later, r);
  CCHECK(fails() == before + 1, "the read given up on failed");
}

// Off screen, the one check holds till an answer.
void test_checks() {
  const Net silent = [](const AppRequest &, int64_t) { return Answer{0, ""}; };
  CreatorsApp a;
  a.setup();
  a.shown(false);
  a.set("cr", "0,bs,first");
  AppRequest r;
  CCHECK(a.request(kNow, r) && has(r.url, "first"), "first's check");
  a.set("cr", "0,gh,second");
  a.dropped();
  CCHECK(a.stat(0).check && a.stat(1).check, "both owed");
  read_all(a, kNow + 1, good);
  CCHECK(a.status(0, kNow) == St::OK && a.status(1, kNow) == St::OK, "both read off screen: %s %s",
         st_key(a.status(0, kNow)), st_key(a.status(1, kNow)));
  CCHECK(a.idle_poll_ms(kNow + 2) == 0, "then nothing owed");

  // No answer: tried again after the host's wait
  CreatorsApp b;
  b.setup();
  b.shown(false);
  b.set("cr", "0,bs,first");
  step(b, kNow, silent);
  CCHECK(b.status(0, kNow) == St::WAIT && b.stat(0).check && b.idle_poll_ms(kNow) >= 30000,
         "a check with no answer is still owed");
  int tries = 1;
  for (int64_t t = kNow; t < kNow + 3600; t += 5)
    tries += step(b, t, silent) ? 1 : 0;
  CCHECK(tries == CreatorsApp::kNoDataFails && b.status(0, kNow) == St::UNREACH && !b.stat(0).check, "%d tries, %s",
         tries, st_key(b.status(0, kNow)));

  // The same key again: a held channel retries
  const std::string key = test_key('y');
  CreatorsApp y;
  y.setup();
  y.set("cr", "0,yt,@apolloautomation");
  y.set("cr", "0,bs,example");
  y.set("crytkey", key);
  y.shown(true);
  read_all(y, kNow, [](const AppRequest &q, int64_t n) {
    return has(q.url, "youtube") ? file("creators_youtube_badkey.json", 400) : good(q, n);
  });
  CCHECK(y.status(0, kNow) == St::BADKEY && y.poll_ms(kNow) > 0, "held: %s", st_key(y.status(0, kNow)));
  CCHECK(y.set("crytkey", key) == AppSet::CHANGED, "saved again");
  CCHECK(y.status(0, kNow) == St::WAIT && y.stat(0).check && y.poll_ms(kNow) == 0, "checked now");
  read_all(y, kNow, good);
  CCHECK(y.status(0, kNow) == St::OK && y.set("crytkey", key) == AppSet::SAME, "read; then the same key is the same");

  // Only the key and the owner's server never redirect
  CreatorsApp m;
  add_all(m, key);
  m.shown(true);
  std::map<std::string, AppRequest> seen;
  for (int i = 0; i < 6; i++) {
    AppRequest q;
    step(m, kNow, [](const AppRequest &x, int64_t n) { return has(x.url, "mastodon") ? Answer{302, ""} : good(x, n); },
         &q);
    seen[espn::url_host(q.url)] = q;
  }
  const AppRequest &yt = seen["youtube.googleapis.com"], &md = seen["mastodon.example"],
                   &bs = seen["public.api.bsky.app"], &gh = seen["api.github.com"];
  CCHECK(yt.no_redirect && !yt.own_host && md.no_redirect && md.own_host && !bs.no_redirect && !bs.own_host &&
             !gh.no_redirect && !gh.own_host,
         "redirect flags");
  CCHECK(m.status(2, kNow) == St::NOTFOUND, "a Mastodon redirect: not this server's: %s", st_key(m.status(2, kNow)));
}

// Gray means reads stopped, not a long wait.
void test_gray() {
  const uint32_t kStaleColor = 0x707070;
  auto stale = [&](const CreatorsApp &a, int64_t t) {
    int n = 0;
    for (const auto &z : {std::pair<int, int>{128, 64}, {192, 64}, {256, 64}, {128, 128}}) {
      AppFrame f;
      a.frame(z.first, z.second, t, f);
      for (const auto &tx : f.texts)
        n += tx.color == kStaleColor ? 1 : 0;
    }
    return n;
  };
  CreatorsApp g;
  g.setup();
  for (const char *u : {"u-a", "u-b", "u-c", "u-d", "u-e", "u-f"})
    g.set("cr", std::string("0,gh,") + u);
  g.shown(true);
  int grey = 0;
  for (int64_t t = kNow; t < kNow + 3 * 3600; t += 30) {
    read_all(g, t, good);
    grey += stale(g, t);
  }
  CCHECK(grey == 0, "six GitHub accounts read hourly never gray: %d", grey);
  CCHECK(stale(g, kNow + 3 * 3600 + 7300) > 0, "gray past two missed reads");
  CreatorsApp b;
  b.setup();
  b.set("cr", "0,bs,example");
  b.shown(true);
  read_all(b, kNow, good);
  CCHECK(stale(b, kNow + 1799) == 0 && stale(b, kNow + 1801) > 0, "Bluesky: half an hour");

  // The list's handle gets the room a count leaves
  CreatorsApp l;
  l.setup();
  l.set("cr", "0,gh,example-org-one");
  l.set("cr", "0,gh,example-org-two");
  l.shown(true);
  read_all(l, kNow, good);
  AppFrame f;
  l.frame(128, 128, kNow, f);
  const int row = l.shown_slot(kNow) == 0 ? 1 : 0;
  bool found = false;
  for (const auto &tx : f.texts)
    found = found || (tx.x == 42 && tx.text == short_handle(l.saved().slots[row], 11) && tx.text.size() == 11);
  CCHECK(found, "eleven letters beside a count");
}

void test_frames() {
  const std::string key = test_key('f');
  struct Size {
    int w, h;
  } sizes[] = {{64, 64}, {128, 64}, {192, 64}, {256, 64}, {128, 128}};
  const Net nets[] = {good,
                      [](const AppRequest &r, int64_t n) {
                        return has(r.url, "youtube") ? file("creators_youtube_quota.json", 403)
                               : has(r.url, "bsky")  ? Answer{0, ""}
                                                     : good(r, n);
                      },
                      [](const AppRequest &r, int64_t n) {
                        return has(r.url, "youtube") ? file("creators_youtube_hidden.json") : good(r, n);
                      }};
  const char *kBig = "0123456789,.KMB";
  for (int accounts : {0, 1, 3, 6}) {
    for (int net = 0; net < 3; net++) {
      for (bool read : {false, true}) {
        CreatorsApp a;
        a.setup();
        const char *const adds[] = {"0,yt,@apolloautomation", "0,bs,example", "0,gh,example-org/example-repo",
                                    "0,md,example@mastodon.example", "0,yt,@a-very-long-channel-handle", "0,gh,u"};
        for (int i = 0; i < accounts; i++)
          a.set("cr", adds[i]);
        a.set("crytkey", key);
        a.shown(true);
        if (read)
          for (int64_t t = kNow; t < kNow + 2000; t += 50)
            read_all(a, t, nets[net]);
        for (const Size &z : sizes)
          for (int64_t t : {kNow, kNow + 4, kNow + 8, kNow + 21, kNow + 47, kNow + 7200}) {
            AppFrame f;
            a.frame(z.w, z.h, t, f);
            espn::app_frame_trim(f);
            const auto problems = app_frame_problems(f, z.w, z.h);
            CCHECK(problems.empty(), "%d accounts, net %d, %dx%d: %s", accounts, net, z.w, z.h,
                   problems.empty() ? "" : problems[0].c_str());
            CCHECK(!f.ticker.empty(), "a ticker");
            CCHECK(accounts > 0 || f.message == "Add channels on the device page", "no accounts: a message");
            for (const auto &tx : f.texts)
              if (tx.font == esphome::gameday::BoardFont::S24 || tx.font == esphome::gameday::BoardFont::S32)
                for (char c : tx.text)
                  CCHECK(strchr(kBig, c) != nullptr, "\"%s\" has a glyph the big fonts lack", tx.text.c_str());
            if (z.w >= 192 && z.h == 64 && accounts > 1)
              CCHECK(f.bar.w == 190 && f.bar.y == 8 + 8 * a.shown_slot(t), "the bar on the shown row");
          }
      }
    }
  }
  // The card says what's wrong
  CreatorsApp q;
  q.setup();
  q.set("cr", "0,yt,@apolloautomation");
  q.set("crytkey", key);
  q.shown(true);
  read_all(q, kNow, nets[1]);
  AppFrame f;
  q.frame(64, 64, kNow, f);
  CCHECK(has(frame_text(f), "Daily quota") && has(f.ticker, "quota is used up"), "%s", frame_text(f).c_str());
  read_all(q, next_quota_reset(kNow), good);
  AppFrame g;
  q.frame(128, 64, next_quota_reset(kNow), g);
  CCHECK(has(frame_text(g), "2.42M") && has(g.ticker, "YouTube @apolloautomation 2.42M subscribers, 123M views, 6,000 videos"),
         "%s", g.ticker.c_str());
}

void test_round_trip() {
  const std::string key = test_key('r');
  CreatorsApp a;
  add_all(a, key);
  Prefs blob;
  memcpy(&blob, a.prefs(), sizeof blob);
  CreatorsApp b;
  memcpy(b.prefs(), &blob, sizeof blob);
  b.setup();
  CCHECK(memcmp(a.prefs(), b.prefs(), sizeof(Prefs)) == 0 && state_of(a, kNow) == state_of(b, kNow),
         "saved and loaded alike");
  CCHECK(a.prefs_size() == 512 && std::string(espn::display_key(a.id())) == "creators", "blob and key");
  const char *const *h = a.hosts();
  CCHECK(std::string(h[0]) == "youtube.googleapis.com" && h[3] == nullptr, "hosts");
  CCHECK(std::string(a.set_keys()[0]) == "cr" && std::string(a.set_keys()[3]) == "crytkey" && a.set_keys()[4] == nullptr,
         "set keys");
}

}  // namespace

int run_creators_tests(int &total_checks) {
  espn::AppEnv &env = espn::app_env();
  const espn::AppEnv saved = env;
  env.version = "2026.12.0";
  test_handles();
  test_keys();
  test_set();
  test_clean();
  test_counts();
  test_words();
  test_urls();
  test_parse();
  test_secret();
  test_states();
  test_cadence();
  test_snapshot();
  test_checks();
  test_gray();
  test_frames();
  test_round_trip();
  env = saved;
  total_checks += checks;
  return failures;
}
