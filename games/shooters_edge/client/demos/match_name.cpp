// A match's recording name (match_name.hpp).
//
// ge:summary The match name's kind, facts, cleaning, free number and settings, defined
// ge:keywords match_type demo_name_facts clean_match_text free_match_file add_match_cvars
// ge:skill shooter replay
// ge:test tests/shooters_edge_match_name_test.cpp
#include "shooters_edge/client/demos/match_name.hpp"

#include <algorithm>
#include <cstdio>
#include <system_error>
#include <utility>

#include "replay/demo_name.hpp"
#include "shooters_edge/client/demos/demo_caption.hpp"

namespace shooters_edge::client {

namespace {

namespace con = ge::console;

// The teams in the order first seen among the players, with their sizes.
struct Teams {
  std::vector<std::pair<std::string, int>> list;
  int biggest = 0;  // the biggest named team's size
};

std::vector<const NamedPlayer*> playing(const MatchFacts& f) {
  std::vector<const NamedPlayer*> out;
  for (const NamedPlayer& p : f.players)
    if (!p.spectator && !p.name.empty()) out.push_back(&p);
  return out;
}

Teams teams_of(const std::vector<const NamedPlayer*>& ps) {
  Teams t;
  for (const NamedPlayer* p : ps) {
    auto it = std::find_if(t.list.begin(), t.list.end(),
                           [&](const auto& e) { return e.first == p->team; });
    if (it == t.list.end())
      t.list.emplace_back(p->team, 1);
    else
      it->second++;
  }
  for (const auto& [name, n] : t.list)
    if (!name.empty()) t.biggest = std::max(t.biggest, n);
  return t;
}

const NamedPlayer* me_of(const MatchFacts& f) {
  return f.me >= 0 && static_cast<size_t>(f.me) < f.players.size() ? &f.players[f.me] : nullptr;
}

bool has_word(std::string_view text, std::string_view word) {
  std::string low(text);
  for (char& c : low)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return low.find(word) != std::string::npos;
}

std::string two(int v, int width = 2) {
  char b[16];
  std::snprintf(b, sizeof b, "%0*d", width, v);
  return b;
}

bool unfit(unsigned char c) {
  return c < ' ' || c == ' ' || c == '\\' || c == '/' || c == '?' || c == '*' || c == ':' ||
         c == '<' || c == '>' || c == '"' || c == '|';
}

}  // namespace

std::string match_type(const MatchFacts& f) {
  const std::vector<const NamedPlayer*> ps = playing(f);
  const Teams t = teams_of(ps);
  const size_t n = ps.size();
  if (n == 0) return "";
  if (has_word(f.gamedir, "qw") && f.gamedir.size() == 2 && f.race) return "race";
  if (n == 1) return "solo";
  if (f.fortress) {
    if (n == 2) return "tfduel";
    return t.list.size() < 2 ? "unknown" : "tfclanwar";
  }
  if (has_word(f.gamedir, "arena")) return "arena";
  if (f.deathmatch == 0) return "coop";
  if (n == 2) return f.teamplay == 0 || t.list.size() == 2 ? "duel" : "unknown";
  if (f.teamplay == 0 || t.biggest <= 1) return "ffa";
  if (t.list.size() != 2) return t.list.size() > 2 ? "multiteam" : "unknown";
  if (t.biggest == 2) return "2on2";
  if (t.biggest == 3) return "3on3";
  if (t.biggest == 4) return "4on4";
  return "tdm";
}

std::string clean_match_text(std::string_view text, bool path) {
  const std::string plain = path ? std::string(text) : plain_text(text);
  std::string out;
  bool run = false;  // the last character written is a `_` made of an unfit one
  for (const char ch : plain) {
    auto c = static_cast<unsigned char>(ch);
    if (path && c == '\\') c = '/';
    const bool keep = path && (c == ' ' || c == '/');
    if (!keep && unfit(c)) {
      if (!run) out += '_';
      run = true;
      continue;
    }
    run = false;
    out += static_cast<char>(c);
  }
  if (path)
    while (!out.empty() && out[0] == '/') out.erase(0, 1);
  if (out.size() > 1023) out.resize(1023);
  return out;
}

ge::replay::DemoNameFacts demo_name_facts(const MatchFacts& f) {
  ge::replay::DemoNameFacts d;
  // The local clock's fields as they are: an instant whose UTC reads them, at offset 0.
  const int64_t y = f.year - (f.month <= 2 ? 1 : 0);
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int64_t yoe = y - era * 400;
  const int64_t mp = f.month > 2 ? f.month - 3 : f.month + 9;
  const int64_t doy = (153 * mp + 2) / 5 + f.day - 1;
  const int64_t days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
  d.unix_s = days * 86400 + int64_t{f.hour} * 3600 + int64_t{f.minute} * 60 + f.second;
  d.map = f.map;
  d.game = f.gamedir;
  d.mode = match_type(f);
  const NamedPlayer* me = me_of(f);
  d.pov = plain_text(me != nullptr ? me->name : "");
  const std::vector<const NamedPlayer*> ps = playing(f);
  d.teams = f.teamplay != 0 && teams_of(ps).biggest > 0;
  for (const NamedPlayer* p : ps) {
    const std::string name = plain_text(p->name);
    const std::string side = d.teams ? plain_text(p->team) : name;
    auto it = std::find_if(d.sides.begin(), d.sides.end(),
                           [&](const ge::replay::DemoSide& s) { return s.name == side; });
    if (it == d.sides.end()) {
      d.sides.push_back({side, {}});
      it = d.sides.end() - 1;
    }
    it->players.push_back(name);
  }
  return d;
}

std::string match_name(const MatchFacts& f,
                       const std::function<std::string(const std::string& setting)>& setting_of) {
  std::string tmpl = setting_of("demo_name_pov");  // the player's own template when set
  if (tmpl.empty()) tmpl = ge::replay::kDemoNamePov;
  return ge::replay::fill_demo_name(tmpl, demo_name_facts(f));
}

std::string free_match_file(const std::filesystem::path& folder, const std::string& name,
                            const std::vector<std::string>& exts) {
  for (int n = 1; n < 1000; n++) {
    const std::string stem = n == 1 ? name : name + "_" + std::to_string(n);
    bool free = true;
    for (const std::string& ext : exts) {
      std::error_code ec;
      std::string file = stem;
      file += '.';
      file += ext;
      if (std::filesystem::exists(folder / file, ec)) free = false;
    }
    if (free) return stem;
  }
  return "";
}

std::string free_numbered_file(const std::filesystem::path& folder, const std::string& stem,
                               int digits, const std::vector<std::string>& exts) {
  int count = 1;
  for (int i = 0; i < digits; i++) count *= 10;
  for (int n = 0; n < count; n++) {
    const std::string name = stem + two(n, digits);
    std::error_code ec;
    const bool taken = std::any_of(exts.begin(), exts.end(), [&](const std::string& ext) {
      std::string file = name;
      file += '.';
      file += ext;
      return std::filesystem::exists(folder / file, ec);
    });
    if (!taken) return name;
  }
  return "";
}

void add_match_cvars(con::Console& c) {
  if (c.cvars().find("match_auto_record") != nullptr) return;  // a server joined and a match here
  // The engine's two templates (replay/demo_name_defaults.hpp), outside the classic layer: read
  // by name when a recording is named, so no field holds them.
  const std::pair<std::string_view, std::string_view> templates[][2] = {
      {{"demo_name_pov", ge::replay::kDemoNamePov}, {ge::replay::kDemoNamePovHelp, ""}},
      {{"demo_name_multiview", ge::replay::kDemoNameMultiview},
       {ge::replay::kDemoNameMultiviewHelp, ""}},
  };
  for (const auto& t : templates)
    if (c.cvars().find(std::string(t[0].first)) == nullptr)
      c.cvars().add({.name = std::string(t[0].first),
                     .fallback = std::string(t[0].second),
                     .flags = con::kArchive,
                     .help = std::string(t[1].first),
                     .kind = con::CvarKind::text,
                     .values = std::string(ge::replay::kDemoNameValues)});
  const con::CvarLayer layer(c.cvars(), "classic");
  c.cvars().add({.name = "match_auto_record",
                 .fallback = "0",
                 .flags = con::kArchive,
                 .help = "Whether each match you play on a server is recorded on its own, from "
                         "its start to its end.",
                 .kind = con::CvarKind::integer,
                 .min = 0,
                 .max = 2,
                 .values = "0: never (the default); 1: recorded and kept when you type "
                           "match_save; 2: recorded and saved at the end"});
  c.cvars().add({.name = "match_auto_minlength",
                 .fallback = "30",
                 .flags = con::kArchive,
                 .help = "How long a match cut short must have been recorded to be saved, in "
                         "seconds.",
                 .min = 0,
                 .max = 3600,
                 .values = "30: the default; 0..3600: that many seconds"});
  c.cvars().add({.name = "match_auto_spectating",
                 .fallback = "0",
                 .flags = con::kArchive,
                 .help = "Whether matches you only watch are recorded on their own too.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: not recorded (the default); 1: recorded"});
}

}  // namespace shooters_edge::client
