// The bots of a match this server holds (rtcw_match_roster.hpp).
//
// ge:summary Return to Castle Wolfenstein's served bots: names, sides, classes and their bot map
// ge:keywords rtcw match bots addbot bot-names even-sides bot-map-build
// ge:skill net bots
// ge:test tests/rtcw_match_dedicated_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_match_roster.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <thread>
#include <utility>

#include "gen3/botmap.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_bot_map.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace g3 = ge::gen3;
namespace sv = shooters_edge::server;

namespace {

constexpr int32_t kLooksMs = 500;
constexpr int32_t kMostSkill = 4;

constexpr std::string_view kAxisNames[] = {"Albrecht", "Dieter", "Emil",   "Friedrich",
                                           "Gunther",  "Heinz",  "Jurgen", "Konrad",
                                           "Lothar",   "Otto",   "Rainer", "Werner"};
constexpr std::string_view kAlliedNames[] = {"Arthur", "Benny",  "Calvin", "Douglas",
                                             "Eddie",  "Frank",  "George", "Harold",
                                             "Leo",    "Murray", "Norman", "Walter"};

struct ClassName {
  std::string_view word;
  int32_t play_as, gun;
};
// In the order a side wants them.
constexpr ClassName kClasses[] = {{"engineer", gc::kRtcwMpEngineer, gc::kRtcwMpGunMp40},
                                  {"medic", gc::kRtcwMpMedic, gc::kRtcwMpGunMp40},
                                  {"soldier", gc::kRtcwMpSoldier, gc::kRtcwMpGunMp40},
                                  {"lieutenant", gc::kRtcwMpLieutenant, gc::kRtcwMpGunMp40}};

bool playing(const sv::RtcwSeat& s) {
  return s.state != sv::RtcwSeatState::kEmpty && s.team != sv::kRtcwTeamSpectator;
}

bool is_bot(const RtcwMpServe& serve, size_t slot) {
  return serve.bots && slot < serve.bots->all.size() && serve.bots->all[slot].in;
}

int32_t team_of(std::string_view side) {
  return side == "r" ? sv::kRtcwTeamAxis : sv::kRtcwTeamAllies;
}

struct Sides {
  int axis = 0, allies = 0;
};
Sides sides_of(const RtcwMpServe& serve) {
  Sides n;
  for (const sv::RtcwSeat& s : serve.rules.seats) {
    if (!playing(s)) continue;
    n.axis += s.team == sv::kRtcwTeamAxis ? 1 : 0;
    n.allies += s.team == sv::kRtcwTeamAllies ? 1 : 0;
  }
  return n;
}

// The class the fewest bots of `side` play, the first a side wants among equals.
const ClassName& class_wanted(const RtcwMpServe& serve, std::string_view side) {
  std::array<int, std::size(kClasses)> had{};
  if (serve.bots)
    for (const sv::RtcwBot& b : serve.bots->all)
      for (size_t i = 0; i < had.size(); ++i)
        had[i] += b.in && b.side == side && b.play_as == kClasses[i].play_as ? 1 : 0;
  return kClasses[std::ranges::min_element(had) - had.begin()];
}

bool taken(const RtcwMpServe& serve, std::string_view name) {
  return std::ranges::any_of(serve.rules.seats, [&](const sv::RtcwSeat& s) {
    return s.state != sv::RtcwSeatState::kEmpty && g3::same_word(g3::clean_text(s.name), name);
  });
}

std::string name_wanted(const RtcwMpServe& serve, std::string_view side) {
  const bool axis = side == "r";
  for (const std::string_view name : axis ? std::span(kAxisNames) : std::span(kAlliedNames))
    if (!taken(serve, name)) return std::string(name);
  std::string name;
  for (int n = 1; name.empty() || taken(serve, name); ++n)
    name = (axis ? "Axis " : "Ally ") + std::to_string(n);
  return name;
}

// What the build reads is read here, on the server's own thread; the rest needs nothing of it.
std::unique_ptr<RtcwBotMapBuild> bot_map_for(const RtcwRoster& roster) {
  using Read = std::map<std::string, std::string>;
  Read held;
  for (const char* ext : {".bsp", ".aas", ".script", "_cp.script"}) {
    std::string path = "maps/";
    path.append(roster.map).append(ext);
    std::vector<uint8_t> store;
    const auto bytes = gc::content::find_file(*roster.files, path, store);
    if (!bytes.empty()) held[path] = std::string(bytes.begin(), bytes.end());
  }
  const std::string file = "maps/" + roster.map + ".bsp";
  std::vector<uint8_t> theirs;
  const bool foreign = !held.contains(file) && roster.other && roster.other(roster.map, theirs);
  if (foreign) held[file] = std::string(theirs.begin(), theirs.end());
  auto build = std::make_unique<RtcwBotMapBuild>();
  std::packaged_task<RtcwBotMapMade()> make(
      [held = std::move(held), keep = roster.keep, map = roster.map, job = build->job, foreign] {
        RtcwBotMapMade out;
        const auto read = [&held](const std::string& path, std::string& bytes) {
          const auto it = held.find(path);
          if (it == held.end()) return false;
          bytes = it->second;
          return true;
        };
        out.aas = std::make_unique<g3::Aas>();
        std::string why;
        if (sv::rtcw_bot_map_for(map, read, keep, *out.aas, out.said, why, job.get(), foreign) ==
            g3::BotMapFrom::none) {
          out.aas.reset();
          out.said.push_back("The bots stay where they are on " + map + ": " + why + ".");
        }
        return out;
      });
  build->made = make.get_future();
  // Nobody waits for the thread: once its map is given up it ends within a moment, by itself.
  if (roster.waits)
    make();
  else
    std::thread([make = std::move(make)]() mutable {
      ge::core::give_way();  // a match runs beside it
      make();
    }).detach();
  return build;
}

void hand_over(RtcwRoster& roster, RtcwMpServe& serve, std::vector<std::string>& said) {
  RtcwBotMapMade made = std::exchange(roster.coming, nullptr)->made.get();
  for (std::string& line : made.said) said.push_back(std::move(line));
  if (made.aas) rtcw_serve_bot_map(serve, std::move(made.aas));
}

void ask_bot_map(RtcwRoster& roster, RtcwMpServe& serve, std::vector<std::string>& said) {
  if (std::exchange(roster.asked, true)) return;
  roster.coming = bot_map_for(roster);
  if (roster.waits) hand_over(roster, serve, said);
}

bool let_in(RtcwRoster& roster, RtcwMpServe& serve, const sv::RtcwBotJoin& how,
            std::vector<std::string>& said) {
  if (rtcw_serve_bot_joins(serve, how) < 0) return false;
  serve.serve_carry();
  ask_bot_map(roster, serve, said);
  return true;
}

sv::RtcwBotJoin chosen(const RtcwRoster& roster, const RtcwMpServe& serve) {
  const Sides n = sides_of(serve);
  sv::RtcwBotJoin how;
  how.side = n.axis <= n.allies ? "r" : "b";
  how.name = name_wanted(serve, how.side);
  const ClassName& as = class_wanted(serve, how.side);
  how.play_as = as.play_as;
  how.gun = as.gun;
  how.skill = roster.skill;
  return how;
}

// The bot in the last seat of the fuller side, -1 with none.
int one_too_many(const RtcwMpServe& serve) {
  const Sides n = sides_of(serve);
  const int32_t fuller = n.axis > n.allies ? sv::kRtcwTeamAxis : sv::kRtcwTeamAllies;
  int any = -1, there = -1;
  for (size_t slot = 0; slot < serve.rules.seats.size(); ++slot) {
    if (!is_bot(serve, slot)) continue;
    any = int(slot);
    if (serve.rules.seats[slot].team == fuller) there = int(slot);
  }
  return there >= 0 ? there : any;
}

void keep_number(RtcwRoster& roster, RtcwMpServe& serve, std::vector<std::string>& said) {
  const int32_t now = serve.time;
  const int32_t least = roster.set.enabled ? roster.set.fill_to : 0;
  if (least <= 0 || (now < roster.looks_ms && roster.looks_ms - now <= kLooksMs)) return;
  roster.looks_ms = now + kLooksMs;
  const auto in = int32_t(std::ranges::count_if(serve.rules.seats, playing));
  if (in < least) {
    let_in(roster, serve, chosen(roster, serve), said);
  } else if (in > least) {
    if (rtcw_serve_bot_leaves(serve, one_too_many(serve))) serve.serve_carry();
  }
}

const ClassName* class_named(std::string_view word) {
  const auto* const it = std::ranges::find_if(
      kClasses, [&](const ClassName& c) { return g3::same_word(c.word, word); });
  return it != std::end(kClasses) ? it : nullptr;
}

std::optional<std::string> side_named(std::string_view word) {
  if (g3::same_word(word, "axis") || g3::same_word(word, "red") || g3::same_word(word, "r"))
    return "r";
  if (g3::same_word(word, "allies") || g3::same_word(word, "blue") || g3::same_word(word, "b"))
    return "b";
  return std::nullopt;
}

}  // namespace

void rtcw_roster_level(RtcwRoster& roster, RtcwMpServe& serve, const std::string& map,
                       std::vector<std::string>& said) {
  roster.map = map;
  roster.looks_ms = 0;
  roster.asked = false;
  roster.coming = {};
  if (!serve.bots) rtcw_serve_bot_map(serve, nullptr);
  if (!roster.set.enabled)
    for (int slot = 0; slot < int(serve.rules.seats.size()); ++slot)
      rtcw_serve_bot_leaves(serve, slot);
  if (std::ranges::any_of(serve.bots->all, &sv::RtcwBot::in)) ask_bot_map(roster, serve, said);
}

void rtcw_roster_frame(RtcwRoster& roster, RtcwMpServe& serve, std::vector<std::string>& said) {
  const auto ready = [](const std::future<RtcwBotMapMade>& f) {
    return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
  };
  if (roster.coming && ready(roster.coming->made)) hand_over(roster, serve, said);
  if (serve.running) keep_number(roster, serve, said);
}

void rtcw_roster_add(RtcwRoster& roster, RtcwMpServe& serve, const std::vector<std::string>& words,
                     std::vector<std::string>& said) {
  if (!roster.set.enabled) {
    said.emplace_back("Bots are not allowed here. Set bot_enable to 1 and start a map.");
    return;
  }
  sv::RtcwBotJoin how = chosen(roster, serve);
  const ClassName* as = nullptr;
  bool named_side = false;
  for (size_t i = 2; i < words.size(); ++i) {
    const std::string& word = words[i];
    if (const auto side = side_named(word)) {
      how.side = *side;
      named_side = true;
    } else if (const ClassName* c = class_named(word)) {
      as = c;
    } else if (const int skill = std::atoi(word.c_str()); skill >= 1 && skill <= kMostSkill) {
      how.skill = skill;
    } else {
      said.push_back("\"" + word +
                     "\" is no skill (1 to 4), side (axis, allies) or class (soldier, medic, "
                     "engineer, lieutenant). No bot was added.");
      return;
    }
  }
  const bool nameless = words.size() < 2 || g3::same_word(words[1], "random");
  how.name = nameless ? name_wanted(serve, how.side) : words[1];
  if (how.name.find_first_of("\\\";") != std::string::npos) {
    said.emplace_back("A bot's name may not hold a backslash, a quote or a semicolon.");
    return;
  }
  if (as == nullptr) as = &class_wanted(serve, how.side);
  how.play_as = as->play_as;
  how.gun = as->gun;
  if (!let_in(roster, serve, how, said)) {
    said.push_back("There is no seat free for " + how.name + ".");
    return;
  }
  const auto& seats = serve.rules.seats;
  const auto it =
      std::ranges::find_if(seats, [&](const sv::RtcwSeat& s) { return s.name == how.name; });
  if (named_side && it != seats.end() && it->team != team_of(how.side))
    said.push_back(how.name + " could not join that side: it has more players already.");
}

void rtcw_roster_fill(RtcwRoster& roster, RtcwMpServe& serve, int count,
                      std::vector<std::string>& said) {
  while (roster.set.enabled && count-- > 0 && let_in(roster, serve, chosen(roster, serve), said)) {
  }
}

}  // namespace shooters_edge::net
