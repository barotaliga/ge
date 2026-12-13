// Quake III Arena's row of the bots' module table (bots/bot_module.hpp): its own rules' bots read
// its arsenal, walk its maps' nav with its move (top speed 320, friction 6, the air barely
// steered, its swim and water jump) and turn with the view its rules hold. `addbot` names a bot of
// the roster its rules read (bots.txt, or the list `g_botsFile` names) with a skill of 1 to 5 (4
// when none is given; 1 and 2 aim as novices, 3 as an average player, 4 and 5 as experts), then a
// team and a name to play under; it joins with the player info the roster makes for it, and none
// joins while `bot_enable` is 0. As guests in another game's match (classic remix's `cr_bots
// q3`), its own bots play the seats of a Quake or Quake II match: each mind on one guest match the
// match's bots share (q3/server/q3_guest.hpp), the roster's bots by slot.
//
// ge:summary Quake III Arena's row of the bots' module table: arsenal, nav move, view, addbot
// ge:keywords bot-module q3 module-row q3_bot_module seat_view nav_move q3_nav_move addbot
// ge:keywords bot-skill bot_enable bot_minplayers cr-bots guest-bots guest-match
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_bots_test.cpp
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "shooterbots/map_nav.hpp"
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/q3/bots/q3_arsenal.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_bot_fill.hpp"
#include "shooters_edge/q3/server/q3_brain.hpp"
#include "shooters_edge/q3/server/q3_guest.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"

namespace shooters_edge::bots {

namespace {

namespace gc = ge::classic;

bool runs(const server::RulesRunner& rules) { return server::q3_of(rules) != nullptr; }

const BotArsenal& arsenal(const server::RulesRunner&) { return q3_arsenal(); }

// The game's move as the nav plans with it: Quake II's ground and air (its friction, a jump's
// flight steered by an acceleration of 1 against the whole wish, its swim and water jump), at the
// game's own top speed.
ge::shooter::MoveSettings nav_move(const server::RulesRunner&) {
  ge::shooter::MoveSettings m = q2_nav_move(0);
  m.maxspeed = static_cast<float>(gc::kQ3DefaultSpeed);
  m.friction = gc::kQ3Friction;
  return m;
}

SeatView seat_view(const server::RulesRunner& rules, int slot) {
  const server::Q3Server& q = *server::q3_of(rules);
  SeatView v;
  v.takes_view = q.opt.clients_take_view;
  v.forced = q.hands[slot].forced;
  v.delta = q.hands[slot].delta;
  return v;
}

// The words split at spaces, a quoted run kept whole without its quotes.
std::vector<std::string> words_of(std::string_view line) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at < line.size()) {
    if (line[at] == ' ' || line[at] == '\t') {
      at++;
      continue;
    }
    const bool quoted = line[at] == '"';
    const size_t from = at + (quoted ? 1 : 0);
    size_t end = line.find_first_of(quoted ? "\"" : " \t", from);
    if (end == std::string_view::npos) end = line.size();
    out.emplace_back(line.substr(from, end - from));
    at = end + (quoted ? 1 : 0);
  }
  return out;
}

ge::shooterbots::AimSkill aim_of(float skill) {
  if (skill < 2.5f) return ge::shooterbots::AimSkill::novice;
  return skill < 3.5f ? ge::shooterbots::AimSkill::average : ge::shooterbots::AimSkill::expert;
}

// A skill as `addbot` takes it: a number from 1 to 5, or the menu's words for them (I CAN WIN,
// BRING IT ON, HURT ME PLENTY, HARDCORE, NIGHTMARE, and novice, average, expert); 0 for any other
// word, such as a bot's name.
float skill_of_word(const std::string& word) {
  struct Named {
    const char* word;
    float skill;
  };
  static constexpr Named kNamed[] = {{"novice", 2},   {"easy", 1},     {"average", 3},
                                     {"medium", 3},   {"hard", 4},     {"expert", 4},
                                     {"hardcore", 4}, {"nightmare", 5}};
  const auto same = [&word](std::string_view named) {
    return word.size() == named.size() &&
           std::equal(word.begin(), word.end(), named.begin(), [](char a, char b) {
             return std::tolower(static_cast<unsigned char>(a)) == b;
           });
  };
  for (const Named& n : kNamed)
    if (same(n.word)) return n.skill;
  char* end = nullptr;
  const float number = std::strtof(word.c_str(), &end);
  return end != word.c_str() && *end == '\0' && number >= 1 && number <= 5 ? number : 0.0f;
}

// `word` read as a number, any number; `otherwise` when it is not one.
float any_number(const std::string& word, float otherwise) {
  char* end = nullptr;
  const float number = std::strtof(word.c_str(), &end);
  return end != word.c_str() && *end == '\0' ? number : otherwise;
}

bool call(const server::RulesRunner& rules, std::string_view line, BotCall& out,
          std::string& error) {
  server::Q3Server& q = *server::q3_of(rules);
  std::vector<std::string> w = words_of(line);
  if (w.empty()) {
    error = "Usage: Addbot <botname> [skill 1-5] [team] [msec delay] [altname]";
    return false;
  }
  if (!server::q3_bots_enabled(q)) {  // with bot_enable 0 the line is passed over in silence
    error.clear();
    return false;
  }
  // A skill first, no name (`addbot expert`, `addbot 5`): a bot of the roster no one plays yet,
  // at that skill.
  if (skill_of_word(w[0]) != 0.0f) {
    std::string name = server::q3_bot_unseated(q, -1);
    if (name.empty()) {
      error = "Every bot in the bots' list is already playing.";
      return false;
    }
    w.insert(w.begin(), std::move(name));
  }
  const std::vector<server::Q3BotInfo> roster = server::q3_roster_of(q);
  const server::Q3BotInfo* bot = server::q3_bot_named(roster, w[0]);
  if (bot == nullptr) {
    error = "^1Error: Bot '" + w[0] + "' not defined";
    return false;
  }
  if (bot->aifile.empty()) {
    error = "^1Error: bot has no aifile specified";
    return false;
  }
  // Any number is the skill (0.5, 7: the character's blend and the handicap follow from it); the
  // menu's words for one too; nothing, 4.
  float skill = w.size() > 1 ? skill_of_word(w[1]) : 4.0f;
  if (skill == 0.0f) skill = any_number(w[1], 4.0f);
  // A delay in milliseconds: the bot waits in the rules' queue and joins when it is due.
  // A full queue (sixteen waiting) seats the bot at once, and says so.
  constexpr size_t kDelayQueue = 16;
  const int delay = w.size() > 3 ? std::atoi(w[3].c_str()) : 0;
  if (delay > 0 && q.arena_bots.size() >= kDelayQueue)
    q.game.printed += "^3Unable to delay spawn\n";
  if (delay > 0 && q.arena_bots.size() < kDelayQueue) {
    std::string words = w[0] + " " + w[1];
    for (size_t i = 2; i < w.size(); i++) words += " " + (i == 3 ? std::string("0") : w[i]);
    q.arena_bots.push_back({std::move(words), q.game.level.time + delay});
    out.later = true;
    return true;
  }
  out.skill = aim_of(skill);
  out.info = server::q3_bot_info(*bot, skill, w.size() > 4 ? std::string_view(w[4]) : "");
  if (w.size() > 2) out.info.emplace_back("team", w[2]);
  out.info.emplace_back("characterfile", bot->aifile);
  out.name = out.info.front().second;  // the name it plays under
  return true;
}

void seat(const server::RulesRunner& rules, int slot, const BotCall& c) {
  server::q3_seat_bot(*server::q3_of(rules), slot, c.name, c.info);
}

// The game's own bot brain for a seated bot: its mind lives in the match's brains, which may go
// before it does.
class OwnMind final : public BotBrain {
 public:
  OwnMind(std::weak_ptr<server::Q3Brains> brains, int slot)
      : brains_(std::move(brains)), slot_(slot) {}
  OwnMind(const OwnMind&) = delete;
  OwnMind& operator=(const OwnMind&) = delete;
  ~OwnMind() override { server::q3_brain_leave(brains_, slot_); }

  ge::shooter::MoveCmd think(const server::RulesRunner& rules, int slot, int msec,
                             const ge::shooter::Vec3f* turned) override {
    return server::q3_brain_think(*server::q3_of(rules), slot, msec, turned);
  }

 private:
  std::weak_ptr<server::Q3Brains> brains_;
  int slot_;
};

std::string info_of(const BotCall& c, std::string_view key) {
  for (const auto& [k, v] : c.info)
    if (k == key) return v;
  return {};
}

// The bot's own mind, made from its character at the skill asked for. A bot that cannot have one
// (no character named, no bot map for the map, its files unreadable) is turned away, as the game
// turns away a bot it cannot set up: the reason is told in red and the seat stays free. A set
// with no bot folder to read at all (not a full game) has the shared bots play its seats.
std::unique_ptr<BotBrain> brain(const server::RulesRunner& rules, int slot, const BotCall& c,
                                std::string& refused) {
  server::Q3Server& q = *server::q3_of(rules);
  const std::string character = info_of(c, "characterfile");
  const float skill = std::strtof(info_of(c, "skill").c_str(), nullptr);
  std::string why;
  if (server::q3_brain_seat(q, slot, character, skill > 0 ? skill : 4.0f, why))
    return std::make_unique<OwnMind>(server::q3_brains_of(q), slot);
  if (server::q3_brain_folder_missing(q)) return nullptr;
  if (character.empty()) why = "it names no character file";
  refused = "^1Fatal: couldn't set up " + c.name + ": " + why + ".";
  return nullptr;
}

// THE BOTS AS GUESTS IN ANOTHER GAME'S MATCH (classic remix's `cr_bots q3`, q3_guest.hpp): one
// guest match a host's match, shared by its guests' minds, mirrored once a host frame and made
// anew on each map the host plays (each mind then seated on it again).
struct GuestMatch {
  server::Q3Guest guest;
  const ge::shooterbots::BotArsenal* arsenal = nullptr;
  GuestFiles files;
  std::string map;          // the host's map the guest match plays ("" none yet)
  int generation = 0;       // one more each map made
  double mirrored_at = -1;  // the host's time last mirrored
};

std::mutex guests_lock;
std::map<const void*, std::weak_ptr<GuestMatch>> guests;  // by the host's rules

// The guest match on the host's map now; false with `why` when it cannot be played there.
bool on_host_map(GuestMatch& m, const server::RulesRunner& rules, std::string_view game,
                 std::string& why) {
  if (m.map == rules->map_name && m.guest.q != nullptr) return true;
  ge::shooter::MapSpec spec;
  server::Q3ServerOptions opt;
  opt.read = m.files.read;
  opt.folder = m.files.folder;
  m.map = rules->map_name;
  ++m.generation;
  m.mirrored_at = -1;
  if (!server::q3_guest_map(m.files.read, rules->map_name, spec, why) ||
      !server::q3_guest_open(m.guest, spec, game, opt, why)) {
    m.guest = server::Q3Guest{};
    return false;
  }
  return true;
}

class GuestMind final : public BotBrain {
 public:
  GuestMind(std::shared_ptr<GuestMatch> match, int slot, std::string character, float skill)
      : match_(std::move(match)), character_(std::move(character)), slot_(slot), skill_(skill) {
    seated_ = match_->generation;
  }
  GuestMind(const GuestMind&) = delete;
  GuestMind& operator=(const GuestMind&) = delete;
  ~GuestMind() override { server::q3_guest_leave(match_->guest, slot_); }

  ge::shooter::MoveCmd think(const server::RulesRunner& rules, int slot, int msec,
                             const ge::shooter::Vec3f* turned) override {
    GuestMatch& m = *match_;
    ge::shooter::MoveCmd idle;
    idle.msec = static_cast<uint8_t>(std::clamp(msec, 0, 255));
    std::string why;
    if (!on_host_map(m, rules, m.guest.game, why)) return idle;
    if (m.mirrored_at != rules->world.time) {
      server::q3_guest_mirror(m.guest, rules, *m.arsenal);
      m.mirrored_at = rules->world.time;
    }
    if (seated_ != m.generation) {  // a new map: seated on its guest match again
      seated_ = m.generation;
      ok_ = server::q3_guest_seat(m.guest, slot_, character_, skill_, why);
    }
    return ok_ ? server::q3_guest_think(m.guest, slot, msec, turned) : idle;
  }

 private:
  std::shared_ptr<GuestMatch> match_;
  std::string character_;
  int slot_;
  float skill_;
  int seated_ = 0;
  bool ok_ = true;
};

// A Quake III Arena bot of the roster, picked by slot, as a guest on another game's rules; named
// as the roster names it when the call names none.
std::unique_ptr<BotBrain> guest(const server::RulesRunner& rules, int slot, BotCall& c,
                                const ge::shooterbots::BotArsenal& host_arsenal,
                                const GuestFiles& files) {
  const BotModule* own = bot_module_of(rules);
  const std::string game = own != nullptr ? own->id : "q1";
  std::shared_ptr<GuestMatch> match;
  std::string why;
  {
    const std::lock_guard<std::mutex> hold(guests_lock);
    match = guests[&*rules].lock();
    if (!match) {
      match = std::make_shared<GuestMatch>();
      match->arsenal = &host_arsenal;
      match->files = files;
      match->guest.game = game;
      guests[&*rules] = match;
    }
  }
  if (!on_host_map(*match, rules, game, why)) {
    rules->console.push_back("Quake III Arena's bots cannot play here: " + why + ".");
    return nullptr;
  }
  const std::vector<server::Q3BotInfo> roster = server::q3_roster_of(*match->guest.q);
  if (roster.empty()) return nullptr;
  const server::Q3BotInfo& bot = roster[static_cast<size_t>(slot) % roster.size()];
  const float skill = c.skill == ge::shooterbots::AimSkill::novice   ? 2.0f
                      : c.skill == ge::shooterbots::AimSkill::expert ? 4.0f
                                                                     : 3.0f;
  if (!server::q3_guest_seat(match->guest, slot, bot.aifile, skill, why)) {
    rules->console.push_back("The bot " + bot.name +
                             " plays without Quake III Arena's mind: " + why + ".");
    return nullptr;
  }
  if (c.name.empty()) c.name = bot.name;
  return std::make_unique<GuestMind>(std::move(match), slot, bot.aifile, skill);
}

bool wanted(const server::RulesRunner& rules) {
  return server::q3_bots_wanted(*server::q3_of(rules));
}

void wish(const server::RulesRunner& rules, BotWish& out) {
  server::Q3BotWish w = server::q3_bot_wish(*server::q3_of(rules));
  out.add = std::move(w.add);
  out.remove = std::move(w.remove);
}

}  // namespace

extern const BotModule q3_bot_module;
const BotModule q3_bot_module{.id = "q3",
                              .runs = &runs,
                              .arsenal = &arsenal,
                              .nav_move = &nav_move,
                              .seat_view = &seat_view,
                              .call = &call,
                              .seat = &seat,
                              .wanted = &wanted,
                              .wish = &wish,
                              .brain = &brain,
                              .guest = &guest,
                              .full =
                                  "^1Unable to add bot.  All player slots are in use.\n"
                                  "^1Start server with more 'open' slots (or check setting "
                                  "of sv_maxclients cvar)."};

}  // namespace shooters_edge::bots
