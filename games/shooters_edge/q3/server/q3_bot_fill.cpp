// Quake III Arena's bots that fill the server (q3_bot_fill.hpp).
//
// ge:summary Quake III Arena's bot_minplayers count and the bots it asks for or lets go
// ge:keywords q3 bots bot_minplayers fill-server q3_bot_wish q3_bots_wanted q3_ladder_start
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_bots_test.cpp
#include "shooters_edge/q3/server/q3_bot_fill.hpp"

#include <algorithm>

#include "shooters_edge/q3/defs/q3_info_lists.hpp"
#include "shooters_edge/q3/server/q3_arenas.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;
namespace con = ge::console;

namespace {

constexpr int32_t kCountEveryMs = 10000;
constexpr int kAnySide = -1;

// A name in small letters without the game's colour marks.
std::string bare(std::string_view name) {
  std::string out;
  for (size_t i = 0; i < name.size(); ++i) {
    if (name[i] == '^' && i + 1 < name.size()) {
      ++i;
      continue;
    }
    out += name[i];
  }
  return gc::q3_small(out);
}

int setting(const Q3Server& s, const char* name) {
  const con::Cvar* c = q3_settings_of(s).find(name);
  return c != nullptr ? static_cast<int>(c->number) : 0;
}

// The slots playing on `side` (any side: -1), people or bots as asked, lowest first.
std::vector<int> playing(const Q3Server& s, int side, bool bots) {
  std::vector<int> out;
  for (int i = 0; i < sh::kMaxClients && i < s.game.set.max_clients; ++i) {
    const Q3Client& c = s.game.clients[i];
    // The match's own flag, so a server whose clients the rules never seat counts them too.
    if (c.pers.connected != Q3Connected::yes || q3_is_bot(s.game.ents[i]) != bots) continue;
    if (side == kAnySide || c.sess.team == side) out.push_back(i);
  }
  return out;
}

// A roster bot no bot on `side` plays yet, at random, as the words after `addbot`; empty when
// every one plays.
std::string pick(Q3Server& s, int side) {
  const std::string name = q3_bot_unseated(s, side);
  if (name.empty()) return {};
  const con::Cvar* skill = q3_settings_of(s).find("g_spSkill");
  std::string words = name + " " + (skill != nullptr ? skill->value : std::string("2"));
  if (side == gc::kQ3TeamRed) words += " red";
  if (side == gc::kQ3TeamBlue) words += " blue";
  return words;
}

// One side brought one step toward `most` players: a bot more, or its lowest bot let go.
void step(Q3Server& s, int side, int most, Q3BotWish& wish) {
  const std::vector<int> bots = playing(s, side, true);
  const int count = static_cast<int>(playing(s, side, false).size() + bots.size());
  if (count < most) {
    if (std::string words = pick(s, side); !words.empty()) wish.add.push_back(std::move(words));
  } else if (count > most && !bots.empty()) {
    wish.remove.push_back(bots.front());
  }
}

}  // namespace

std::string q3_bot_unseated(Q3Server& s, int side) {
  std::vector<std::string> free;
  const std::vector<int> bots = playing(s, side, true);
  for (const Q3BotInfo& bot : q3_roster_of(s)) {
    if (bot.name.empty() || bot.aifile.empty()) continue;  // addbot would refuse it
    const bool taken = std::any_of(bots.begin(), bots.end(), [&](int i) {
      const std::string now = bare(q3_info_get(s.game.user_info[i], "name"));
      return now == bare(bot.name) || (!bot.funname.empty() && now == bare(bot.funname));
    });
    if (!taken) free.push_back(bot.name);
  }
  if (free.empty()) return {};
  const auto at = std::min(
      free.size() - 1, static_cast<size_t>(q3_random(s.game) * static_cast<float>(free.size())));
  return free[at];
}

void q3_ladder_start(Q3Server& s, bool restart) {
  Q3Game& g = s.game;
  if (!restart) {
    s.arena_bots.clear();
    s.announce_due = 0;
  }
  if (g.set.game_type != gc::kQ3GameSinglePlayer) return;
  const con::Cvar* file = q3_settings_of(s).find("g_arenasFile");
  const std::vector<Q3Arena> arenas =
      q3_arenas(s.opt.read, s.opt.list, file != nullptr ? std::string_view(file->value) : "");
  const Q3Arena* arena = q3_arena_of(arenas, s.map_name);
  if (arena == nullptr) return;
  for (std::string& line : q3_arena_limits(*arena)) g.console.push_back(std::move(line));
  if (restart) return;
  const con::Cvar* asked = q3_settings_of(s).find("g_spSkill");
  const float wanted = asked != nullptr ? static_cast<float>(asked->number) : 2.0f;
  const float skill = q3_ladder_skill(wanted);
  if (skill != wanted) g.console.push_back("g_spSkill " + std::to_string(static_cast<int>(skill)));
  for (Q3ArenaBot& bot : q3_arena_bots(*arena, skill)) {
    bot.join_ms += g.level.time;
    s.arena_bots.push_back(std::move(bot));
  }
}

bool q3_bots_wanted(const Q3Server& s) {
  if (!q3_bots_enabled(s)) return false;
  return setting(s, "bot_minplayers") > 0 || !s.arena_bots.empty();
}

Q3BotWish q3_bot_wish(Q3Server& s) {
  Q3BotWish wish;
  const Q3Game& g = s.game;
  if (s.map == nullptr || !q3_bots_wanted(s)) return wish;
  // The bots held back (the arena's, `addbot`'s delay), each at its time.
  const auto due =
      std::stable_partition(s.arena_bots.begin(), s.arena_bots.end(),
                            [&](const Q3ArenaBot& b) { return b.join_ms > g.level.time; });
  for (auto it = due; it != s.arena_bots.end(); ++it) wish.add.push_back(std::move(it->words));
  if (g.set.game_type == gc::kQ3GameSinglePlayer)
    s.announce_due += static_cast<int>(s.arena_bots.end() - due);
  s.arena_bots.erase(due, s.arena_bots.end());
  if (g.set.game_type == gc::kQ3GameSinglePlayer) return wish;
  if (g.level.intermission_time != 0) return wish;
  if (s.bots_counted_at > g.level.time) s.bots_counted_at = 0;  // a new level's clock
  if (s.bots_counted_at > g.level.time - kCountEveryMs) return wish;
  s.bots_counted_at = g.level.time;
  const int most = setting(s, "bot_minplayers"), seats = g.set.max_clients;
  if (g.set.game_type >= gc::kQ3GameTeam) {
    const int side_most = std::min(most, seats / 2 - 1);
    step(s, gc::kQ3TeamRed, side_most, wish);
    step(s, gc::kQ3TeamBlue, side_most, wish);
  } else if (g.set.game_type == gc::kQ3GameTournament) {
    const std::vector<int> watching = playing(s, gc::kQ3TeamSpectator, true);
    step(s, kAnySide, std::min(most, seats - 1), wish);
    if (!wish.remove.empty() && !watching.empty()) {
      wish.remove.resize(1);
      wish.remove[0] = watching.front();
    }
  } else if (g.set.game_type == gc::kQ3GameFreeForAll) {
    step(s, gc::kQ3TeamFree, std::min(most, seats - 1), wish);
  }
  return wish;
}

}  // namespace shooters_edge::server
