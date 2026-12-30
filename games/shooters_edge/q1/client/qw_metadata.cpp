// QuakeWorld's recordings read into metadata (qw_metadata.hpp).
//
// ge:summary QuakeWorld's recordings read into demo metadata: match signals, day, mod, server
// ge:keywords quakeworld demo-metadata qwd mvd qwz status matchdate matchkey epoch serverinfo
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#include "shooters_edge/q1/client/qw_metadata.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "replay/demo_name.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/demo_board.hpp"
#include "shooters_edge/client/demo_metadata.hpp"
#include "shooters_edge/profiles/words.hpp"
#include "shooters_edge/q1/client/ktx_stats.hpp"
#include "shooters_edge/q1/client/q1_demo.hpp"
#include "shooters_edge/q1/client/qw_tables.hpp"

namespace shooters_edge::client {

namespace {

using ge::classic::plain_text;

constexpr double kBrokenOff = 0.5;  // back at Standby this long with no word of an end, s
constexpr double kTables = 5;       // a match's closing tables come within this, s

std::string stated(const DemoState& s, std::string_view key) {
  for (const auto& [k, v] : s.serverinfo)
    if (k == key) return v;
  return {};
}
int64_t stated_number(const DemoState& s, std::string_view key) {
  return std::atoll(stated(s, key).c_str());
}

// The zones servers' clocks name by letters.
std::string_view zone_of(std::string_view word) {
  static constexpr std::pair<std::string_view, std::string_view> kZones[] = {
      {"UTC", "Z"},       {"GMT", "Z"},      {"WET", "Z"},       {"BST", "+01:00"},
      {"WEST", "+01:00"}, {"CET", "+01:00"}, {"CEST", "+02:00"}, {"MET", "+01:00"},
      {"MEST", "+02:00"}, {"EET", "+02:00"}, {"EEST", "+03:00"}, {"MSK", "+03:00"},
      {"EST", "-05:00"},  {"EDT", "-04:00"}, {"CDT", "-05:00"},  {"PST", "-08:00"},
      {"PDT", "-07:00"},  {"BRT", "-03:00"}};
  for (const auto& [name, zone] : kZones)
    if (name == word) return zone;
  return "";
}

// The wall clock a day's reader told (demo_board.hpp), without a zone: nobody said which.
std::string wall_date(int64_t unix_s) {
  std::string d = md::date_text(unix_s + ge::replay::local_utc_offset(unix_s));
  d.pop_back();  // the Z
  return d;
}
// The day a name tells, with the clock when it has one.
std::string named_date(std::string_view name) {
  const auto t = demo_day_name(name);
  if (!t) return {};
  std::string d = wall_date(*t);
  return d.ends_with("T12:00:00") ? d.substr(0, 10) : d;
}

// "21-2003-6-22:21-54-29": the match's number, the day, the clock.
std::string key_date(std::string_view t) {
  std::array<int, 7> n{};
  const char* at = t.data();
  const char* const end = t.data() + t.size();
  for (int& v : n) {
    while (at < end && (*at < '0' || *at > '9')) at++;
    at = std::from_chars(at, end, v).ptr;
  }
  if (n[1] < 1996 || n[1] > 2100) return {};
  char out[40];
  std::snprintf(out, sizeof out, "%04d-%02d-%02dT%02d:%02d:%02d", n[1], n[2], n[3], n[4], n[5],
                n[6]);
  return md::is_date(out) ? out : std::string();
}

class QwWords final : public DemoWords {
 public:
  explicit QwWords(std::string_view file_name) : file_name_(file_name) {
    for (const profiles::WordRow& w : profiles::kQ1ServerWords) book.add(w.key, w.text);
  }

  void open(DemoGather&, Demo& d) override {
    d.every_player = true;
    d.hidden_blocks = &blocks_;
  }

  std::string_view weapon(std::string_view key) override {
    if (key == "discharge") return "lg";
    return key == "tele" || key == "squish" || key == "other" ? std::string_view() : key;
  }

  // The stand-in KTX leaves on the board for one who left.
  bool nobody(const DemoState& s, size_t slot) override {
    const std::string& name = s.names[slot];
    return name.size() > 2 && name[0] == '\x83' && name[1] == ' ';
  }

  void line(DemoGather& g, int level, std::string_view raw, std::string_view plain) override {
    if (level == 3) return;
    if (plain.find("match has begun!") != plain.npos ||
        plain.find("duel has begun!") != plain.npos) {
      // An arena's rounds begin so one after another, and the score goes on.
      const GatherMatch* m = g.running();
      if (m == nullptr || m->mode != "arena" || (!m->told_begin && !m->going_already))
        g.begin_match();
    }
    if (plain.starts_with("The match is over")) {
      if (GatherMatch* m = g.running(); m != nullptr && !m->told_begin) g.going_already();
      g.end_match();
      tables_.clear();
      return;
    }
    if (plain.find("overtime follows") != plain.npos)
      if (GatherMatch* m = g.running()) m->overtimes++;
    if (const size_t at = plain.find("matchdate: "); at != plain.npos) {
      if (const auto t = demo_day_line(raw)) {
        const std::string_view zone = zone_of(plain.substr(plain.find_last_of(' ') + 1));
        g.dated(wall_date(*t) + std::string(zone), g.now_s(), md::kRecorded);
      }
    } else if (const size_t key = plain.find("matchkey: "); key != plain.npos) {
      g.dated(key_date(plain.substr(key + 10)), g.now_s(), md::kRecorded);
    }
    if (plain.find("recorded with QW Qizmo") != plain.npos) program_ = "Qizmo";
    if (plain.starts_with("Recorded by ")) program_ = plain.substr(12);
    if (GatherMatch* m = g.ended(); m != nullptr && g.now_s() - m->end_s <= kTables)
      tables_.line(g, *m, plain);
  }

  void frame(DemoGather& g, const Demo& d) override {
    const DemoState& s = d.state;
    if (s.match_starts != starts_) {
      starts_ = s.match_starts;
      g.begin_match();
    }
    status(g, s);
    deaths(g, d);
    if (GatherMatch* m = g.running()) {
      if (const int64_t n = stated_number(s, "timelimit"); n > 0) m->limit_s = n * 60;
      if (const int64_t n = stated_number(s, "fraglimit"); n > 0) m->limit_score = n;
      m->teamplay = stated_number(s, "teamplay") != 0;
      if (const std::string word = stated(s, "mode"); !word.empty()) {
        m->mode_name = word;
        m->mode = ktx_mode(word);
      } else if (stated(s, "*gamedir") == "arena") {
        m->mode = "arena";
      }
    }
    if (const std::string e = stated(s, "epoch"); e != epoch_) {
      // The clock when the match was set up: a server's recording begins there, and a client sees
      // the setting change if it was there.
      const bool first = !seen_;
      if (const int64_t t = std::atoll(e.c_str());
          t > 0 && (!first || s.format == DemoFormat::multiview))
        g.dated(md::date_text(t), g.now_s(), md::kRecorded);
      epoch_ = e;
    }
    if (!s.serverinfo.empty()) seen_ = true;
    for (const char* key : {"serverdemo", "matchtag", "hostname", "ktxver", "kmod", "xmod",
                            "*version", "*qwe_version"})
      if (std::string v = stated(s, key); !v.empty()) {
        std::string& kept = said(key);
        if (kept.empty() || std::string_view(key) == "serverdemo") kept = std::move(v);
      }
    const int own = d.recorder >= 0 ? d.recorder : s.player;
    if (s.format == DemoFormat::client && own >= 0)
      if (const int p = g.seated(static_cast<size_t>(own)); p >= 0) recorder_ = p;
    if (g.ended() != nullptr) statistics(g);
  }

  void close(DemoGather& g, const Demo&) override {
    statistics(g);
    if (!g.has_date()) g.dated(named_date(said("serverdemo")), 0, md::kInferred);
    if (!g.has_date()) g.dated(named_date(file_name_), 0, md::kInferred);
  }

  void finish(DemoGather&, const Demo& d, md::Demo& out) override {
    const DemoState& s = d.state;
    out.game = "quakeworld";
    md::HowRecorded& how = out.recording ? *out.recording : out.recording.emplace();
    const bool multi = s.format == DemoFormat::multiview;
    if (!how.type) how.type = multi ? "mvd" : "qwd";
    if (s.protocol > 0) how.protocol = int64_t{s.protocol};
    how.view = multi ? "multiview" : d.recorder_watches ? "spectator" : "player";
    if (!multi && recorder_ >= 0) how.seen_by = {{int64_t{recorder_} + 1}};
    if (!program_.empty()) how.program = program_;
    mod(s, out);
    server(s, out);
    std::string event = event_.empty() ? plain_text(said("matchtag")) : event_;
    if (!event.empty()) out.event.emplace().name = std::move(event);
  }

 private:
  // The `status` setting: Standby, Countdown, or the minutes left.
  void status(DemoGather& g, const DemoState& s) {
    const std::string now = stated(s, "status");
    const bool waits = now == "Standby" || now == "Countdown";
    if (now != status_) {
      if (waits) {
        standby_s_ = g.now_s();
      } else if (now.find("left") != std::string::npos) {
        const bool from_wait = status_ == "Standby" || status_ == "Countdown";
        if (from_wait)
          g.begin_match();
        else if (GatherMatch* m = g.running(); status_.empty() && m != nullptr && !m->told_begin)
          g.going_already();
      }
      status_ = now;
    }
    if (!waits) return;
    g.waiting();
    if (GatherMatch* m = g.running(); m != nullptr && now == "Standby" &&
                                      (m->told_begin || m->going_already) &&
                                      g.now_s() - std::max(standby_s_, m->begin_s) > kBrokenOff)
      g.end_match("aborted");
  }

  // A player whose health is gone, where the recording carries it: every player's in a multiview
  // recording, the recorder's own in a client's.
  void deaths(DemoGather& g, const Demo& d) {
    const auto one = [&](size_t slot, int32_t health) {
      if (health_[slot] > 0 && health <= 0) g.death_seen(slot);
      health_[slot] = health;
    };
    if (d.state.format == DemoFormat::multiview) {
      for (size_t k = 0; k < std::min(d.player_stats.size(), health_.size()); k++)
        one(k, d.player_stats[k][kStatHealth]);
    } else if (!d.recorder_watches && d.recorder >= 0 && d.recorder < 32) {
      one(static_cast<size_t>(d.recorder), d.state.stats[kStatHealth]);
    }
  }

  void statistics(DemoGather& g) {
    GatherMatch* m = g.ended() != nullptr ? g.ended() : g.running();
    if (m == nullptr || blocks_.empty()) return;
    const std::vector<std::string> texts = ktx_texts(blocks_);
    if (texts.empty()) return;
    blocks_.clear();
    KtxTold told;
    if (!read_ktx_stats(texts.back(), g, *m, told)) return;
    g.dated(told.date, m->end_s, md::kRecorded);
    if (!told.event.empty()) event_ = told.event;
  }

  void mod(const DemoState& s, md::Demo& out) {
    md::Mod m;
    if (!said("ktxver").empty()) {
      m = {.id = "ktx", .name = "KTX", .version = said("ktxver"), .more = {}};
    } else if (!said("kmod").empty()) {
      m = {.id = "kteams", .name = "Kombat Teams", .version = said("kmod"), .more = {}};
    } else if (!s.game.empty() && s.game != "qw" && s.game != "id1") {
      m.id = s.game;
    }
    if (m.id) out.mod = std::move(m);
  }

  void server(const DemoState& s, md::Demo& out) {
    md::Server v;
    // While a match runs its sides stand behind the name: "... (red vs. blue)".
    std::string raw = said("hostname");
    if (const size_t vs = plain_text(raw).find(" vs. "); vs != std::string::npos)
      if (const size_t open = raw.rfind(" (", vs); open != std::string::npos) raw.resize(open);
    std::string name = plain_text(raw);
    while (!name.empty() && name.back() == ' ') name.pop_back();
    if (!name.empty()) {
      if (raw != name) v.raw_name = md::raw_text(raw);
      v.name = std::move(name);
    }
    const std::string version = said("*version");
    if (!said("*qwe_version").empty())
      v.program = "QWE " + said("*qwe_version");
    else if (!version.empty() && version[0] >= '0' && version[0] <= '9')
      v.program = "QuakeWorld Server " + version;
    else if (!version.empty())
      v.program = version;
    for (const auto& [key, value] : s.serverinfo)
      if (setting_ok(key, value)) v.settings.emplace_back(plain_text(key), plain_text(value));
    if (v.name || v.program || !v.settings.empty()) out.server = std::move(v);
  }

  // A setting anyone may read: none that says who runs the server, where it is or how to get in,
  // and none that only told where the match stood.
  static bool setting_ok(std::string_view key, std::string_view value) {
    static constexpr std::string_view kNot[] = {
        "hostname", "status",   "epoch",  "serverdemo", "matchtag", "score", "ktxver",
        "kmod",     "*version", "mode",   "ktxbuild",   "*progs",   "*qvm",  "*qwe_version",
        "*gamedir", "map",      "*z_ext", "*z_ext2",    "xmod"};
    static constexpr std::string_view kPrivate[] = {"admin", "pass", "mail",  "url", "addr",
                                                    "rcon",  "icq",  "phone", "irc", "contact"};
    if (value.empty() || std::ranges::find(kNot, key) != std::end(kNot)) return false;
    std::string low(key);
    for (char& c : low)
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    if (low == "ip" || low == "*ip" || low == "port") return false;
    for (const std::string_view p : kPrivate)
      if (low.find(p) != std::string::npos) return false;
    return value.find('@') == value.npos && value.find("://") == value.npos &&
           std::ranges::count(value, '.') < 3;
  }

  std::string& said(std::string_view key) {
    for (auto& [k, v] : said_)
      if (k == key) return v;
    return said_.emplace_back(std::string(key), std::string()).second;
  }

  std::string file_name_, program_, status_, epoch_, event_;
  std::vector<std::pair<std::string, std::string>> said_;  // settings by key, as first stated
  std::vector<HiddenBlock> blocks_;
  std::array<int32_t, 32> health_{};
  QwTables tables_;
  double standby_s_ = 0;
  int64_t starts_ = 0;
  int recorder_ = -1;  // into the people
  bool seen_ = false;  // the server's settings came
};

bool ends_with(std::string_view name, std::string_view ending) {
  if (name.size() < ending.size()) return false;
  name.remove_prefix(name.size() - ending.size());
  return std::ranges::equal(name, ending, [](char a, char b) {
    return (a >= 'A' && a <= 'Z' ? static_cast<char>(a + 32) : a) == b;
  });
}

constexpr std::string_view kEndings[] = {".mvd", ".qwd", ".mvdv", ".qwdv", ".qwz"};

bool mine(std::span<const uint8_t> bytes, std::string_view name) {
  if (std::ranges::any_of(kEndings, [&](std::string_view e) { return ends_with(name, e); }))
    return true;
  return is_multiview(bytes);
}

bool read(std::span<const uint8_t> bytes, std::string_view name, md::Demo& out,
          std::string& error) {
  if (ends_with(name, ".qwz")) {
    out.game = "quakeworld";
    out.recording.emplace().type = "qwz";
    if (std::string day = named_date(name); !day.empty()) {
      out.start = std::move(day);
      md::set_source(out.sources, "start", md::kInferred);
    }
    error = "it is packed by Qizmo, and only Qizmo unpacks it; unpack it to a .qwd first";
    return false;
  }
  QwWords words(name);
  return read_demo_metadata(bytes, words, out, error);
}

}  // namespace

const md::DemoReader kQwMetadataReader{.endings = kEndings, .mine = &mine, .read = &read};

}  // namespace shooters_edge::client
