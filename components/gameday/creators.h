// Creator Stats: accounts, checks, reads and words; pure.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>

#include <ArduinoJson.h>

#include "apps.h"

namespace creators {

constexpr int kSlots = 6;
constexpr size_t kHandleMax = 62;  // bytes, without the NUL
constexpr size_t kKeyLen = 39;     // "AIza" and 35 more
constexpr size_t kInputMax = 120;  // a pasted link, before it's cut

// Saved as a byte: append only, never renumber.
enum class Svc : uint8_t { NONE = 0, YOUTUBE = 1, BLUESKY = 2, MASTODON = 3, GITHUB = 4 };
constexpr int kSvcCount = 5;

// Its set keys, nullptr-ended; tests/web/mock_device.py reads this list.
constexpr const char *kCreatorSetKeys[] = {"cr", "crdel", "crmove", "crytkey", nullptr};

struct Slot {
  uint8_t svc{0};
  char handle[kHandleMax + 1]{};
} __attribute__((packed));
static_assert(sizeof(Slot) == 64, "a saved slot keeps its size");

// Kept packed from slot 0; saved as it is.
struct Prefs {
  uint8_t ver{1};
  uint8_t pad[3]{};
  Slot slots[kSlots]{};
  char yt_key[kKeyLen + 1]{};
  uint8_t spare[84]{};
} __attribute__((packed));
static_assert(sizeof(Prefs) == 512, "Prefs is saved as it is: a new size resets Creator Stats");

// What the page and the panel say about an account.
enum class St : uint8_t {
  WAIT = 0,
  OK,
  NOKEY,     // YouTube, no key saved
  BADKEY,    // YouTube says the key isn't valid
  REFUSED,   // YouTube refused the key, reason unknown
  APIOFF,    // YouTube Data API v3 not on for it
  BLOCKED,   // the key is restricted from it
  QUOTA,     // the key's day is used up
  NOTFOUND,
  SIGNIN,    // a Mastodon server for signed-in apps only
  LIMIT,     // GitHub's hourly limit for the home
  UNREACH,
  BAD,       // a saved account the checks refuse
  RATE,      // too fast: a short wait, never shown
};

const char *svc_key(Svc s);
const char *svc_name(Svc s);
bool svc_parse(const std::string &key, Svc &out);
inline Svc slot_svc(const Slot &s) { return s.svc < kSvcCount ? (Svc) s.svc : Svc::NONE; }

// A typed or pasted account as it's saved; false: refused.
bool parse_handle(Svc s, const std::string &in, std::string &out);
// "AIza" and 35 letters, digits, - or _.
bool key_ok(const char *key);
int slot_count(const Prefs &p);
// Saved and still passes its check.
bool slot_valid(const Slot &s);
// GitHub "owner/repo", not a user.
inline bool slot_repo(const Slot &s) { return slot_svc(s) == Svc::GITHUB && strchr(s.handle, '/') != nullptr; }
// Ends strings, packs the list; bad slots stay.
void prefs_clean(Prefs &p);
// cr "slot,svc,handle", crdel slot, crmove "from,to", crytkey key or none.
espn::AppSet creators_set(Prefs &p, const std::string &key, const std::string &value);
// svc and handle, so stats follow their account.
uint32_t slot_id(const Slot &s);

// At most five characters, rounded down: 9,876 12.3K 1.23M.
std::string count_short(uint64_t v);
// Every digit, in threes: 2,420,000
std::string count_full(uint64_t v);

// The panel's handle: the user part, cut to chars.
std::string short_handle(const Slot &s, size_t chars);
// The ticker's: "@user@host", "@name".
std::string full_handle(const Slot &s);
// What value k counts: subscribers, views, followers, stars.
const char *value_label(const Slot &s, bool hidden, int k, uint64_t v);

// Escapes all but A-Z a-z 0-9 - . _ ~
std::string url_escape(const std::string &s);
// The read's address; YouTube's key goes in a header.
std::string read_url(const Slot &s);
// The Mastodon server a slot reads, else "".
std::string mastodon_host(const Slot &s);

// One read's answer, written on the fetch task.
struct Read {
  uint64_t v[3]{};
  uint8_t n{0};  // how many values were read
  bool hidden{false};
  St why{St::WAIT};  // from an error body; WAIT none
};
void fill_filter(Svc s, JsonDocument &f);
// True with its numbers; else why may say.
bool read_doc(Svc s, bool repo, JsonObjectConst root, Read &out);
// A YouTube error reason as a state.
St youtube_reason(const char *reason);

// The next 08:00 UTC, about midnight Pacific.
int64_t next_quota_reset(int64_t now);

const char *st_key(St s);
// Two short lines for 64 pixels; b may be "".
void st_lines(St s, Svc v, const char *&a, const char *&b);
// At most nine letters, for a list: "Not found".
const char *st_word(St s);
// The ticker's: "YouTube didn't accept the key".
std::string st_phrase(St s, const Slot &slot);

}  // namespace creators
