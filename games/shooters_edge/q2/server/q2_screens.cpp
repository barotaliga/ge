// Quake II's screens (q2_screens.hpp states the rules; the facts are the clean-room note's,
// porting/shooters-edge/q2-hud.md § 6).
//
// ge:summary Quake II's scoreboard and help computer: their programs, commands and refreshes
// ge:keywords q2 scoreboard help-computer layout q2_scoreboard screens_command
// ge:skill shooter ui
// ge:test tests/shooters_edge_q2_screens_test.cpp
#include "shooters_edge/q2/server/q2_screens.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

#include "shooters_edge/q2/server/q2_bar.hpp"
#include "shooters_edge/q2/server/q2_campaign.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_gz.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/q2/server/q2_spectate.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

namespace {

constexpr int kRows = 12;     // the blocks shown
constexpr int kRefresh = 32;  // frames between a scoreboard's rewrites
constexpr int kMinuteFrames = 600;

bool deathmatch(const Q2Server& s) { return s.cvars.find("deathmatch")->on(); }
bool coop(const Q2Server& s) { return !deathmatch(s) && s.cvars.find("coop")->on(); }

// The items a selection command steps through: every usable one, the weapons (and the grenades),
// or the power-ups with a use.
enum class Steps : uint8_t { usable, weapons, powerups };

// Whether item `n` is one a kind of step stops at, by Steps' order.
bool in_steps(int n, Steps k, gc::Q2Pack pack) {
  using Stops = bool (*)(int n, gc::Q2Pack pack);
  static constexpr Stops kStops[] = {
      [](int item, gc::Q2Pack of) { return static_cast<bool>(sq_numbered(item, of).selects); },
      [](int item, gc::Q2Pack of) { return static_cast<bool>(sq_numbered(item, of).weapon); },
      [](int item, gc::Q2Pack of) { return static_cast<bool>(sq_numbered(item, of).powerup); },
  };
  const auto kind = static_cast<size_t>(k);
  return kind < std::size(kStops) && kStops[kind](n, pack);
}

// The selection stepped `way` (1 or -1) from where it is to the next held item of kind `k`,
// wrapping through the numbers; -1 when none is held.
void step_selection(Q2Player& p, int way, Steps k, gc::Q2Pack pack) {
  const int from = std::max(p.body.selected, 0);
  const int numbers = sq_numbers(pack);
  for (int i = 1; i <= numbers; i++) {
    const int n = ((from + way * i) % numbers + numbers) % numbers;
    if (in_steps(n, k, pack) && sq_count(p.body, n, pack) > 0) {
      p.body.selected = n;
      return;
    }
  }
  p.body.selected = -1;
}

// The check before using or dropping: the selection kept while he holds one, else stepped on.
void check_selection(Q2Player& p, gc::Q2Pack pack) {
  if (p.body.selected > 0 && sq_count(p.body, p.body.selected, pack) > 0) return;
  if (p.body.selected < 0) return;
  step_selection(p, 1, Steps::usable, pack);
}

// The counts the inventory message carries, by item number.
std::vector<int16_t> counts_of(const SqBody& b, gc::Q2Pack pack) {
  std::vector<int16_t> out(kSqInventorySlots, 0);
  const int numbers = std::min(sq_numbers(pack), kSqInventorySlots);
  for (int n = 1; n < numbers; n++)
    out[static_cast<size_t>(n)] = static_cast<int16_t>(std::min(sq_count(b, n, pack), 32767));
  return out;
}

void show_scores(Q2Server& s, int slot, int killer) {
  Q2Player& p = s.players[slot];
  p.screen = kScreenScores;
  p.layout = q2_scoreboard(s, slot, killer);
}

}  // namespace

std::string q2_scoreboard(const Q2Server& s, int viewer, int killer) {
  if (ctf_on(s)) return ctf_scoreboard(s);
  std::vector<int> order;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active && !s.clients[i].spectator) order.push_back(i);
  std::stable_sort(order.begin(), order.end(),
                   [&](int a, int b) { return s.players[a].frags > s.players[b].frags; });
  std::string out;
  for (int r = 0; r < static_cast<int>(order.size()) && r < kRows; r++) {
    const int i = order[static_cast<size_t>(r)];
    const int x = r >= 6 ? 160 : 0;
    const int y = 32 + 32 * (r % 6);
    char row[160];
    int n = 0;
    if (gz_tag_holder(s, i))  // Ground Zero's tag: the token's holder, over the others
      n = std::snprintf(row, sizeof row, "xv %d yv %d picn tag3 ", x + 32, y);
    else if (i == viewer || i == killer)
      n = std::snprintf(row, sizeof row, "xv %d yv %d picn %s ", x + 32, y,
                        i == viewer ? "tag1" : "tag2");
    const double in_game = std::max(0.0, s.level_time - s.clients[i].entered_at);
    const auto frames = static_cast<int64_t>(in_game * 10.0 + 1e-6);
    std::snprintf(row + n, sizeof row - size_t(n), "client %d %d %d %d %d %d ", x, y, i,
                  static_cast<int>(s.players[i].frags), std::min(s.clients[i].ping_ms, 9999),
                  static_cast<int>(frames / kMinuteFrames));
    if (out.size() + std::char_traits<char>::length(row) > kLayoutMost) break;
    out += row;
  }
  return out;
}

bool screens_command(Q2Server& s, int slot, const std::string& cmd) {
  Q2Player& p = s.players[slot];
  const bool help = cmd == "help" && !deathmatch(s);
  if (cmd == "putaway") {
    p.screen = kScreenNone;
    p.inven_open = false;
    return true;
  }
  if (ctf_menu_command(s, slot, cmd)) return true;
  if (cmd == "inven") {
    p.screen = kScreenNone;
    p.inven_open = !p.inven_open;
    if (p.inven_open) p.inventory = counts_of(p.body, s.opt.pack);
    return true;
  }
  static constexpr struct {
    const char* name;
    int way;
    Steps steps;
  } kSteps[] = {{"invnext", 1, Steps::usable},    {"invprev", -1, Steps::usable},
                {"invnextw", 1, Steps::weapons},  {"invprevw", -1, Steps::weapons},
                {"invnextp", 1, Steps::powerups}, {"invprevp", -1, Steps::powerups}};
  for (const auto& st : kSteps)
    if (cmd == st.name) {
      if (spectate_step(s, slot, st.way)) return true;  // a chaser steps to another player
      step_selection(p, st.way, st.steps, s.opt.pack);
      return true;
    }
  if (cmd == "invuse" || cmd == "invdrop") {
    const bool use = cmd == "invuse";
    check_selection(p, s.opt.pack);
    if (p.body.selected < 0)
      fight_print(s, slot, use ? "No item to use.\n" : "No item to drop.\n");
    else
      fight_command(s, slot, use ? "use" : "drop",
                    std::string(sq_numbered(p.body.selected, s.opt.pack).name));
    return true;
  }
  if (cmd == "score" || cmd == "help") p.inven_open = false;
  if (help) {
    if (p.screen == kScreenHelp) {  // open: closed, whatever came since
      p.screen = kScreenNone;
      return true;
    }
    p.screen = kScreenHelp;
    p.help_unread = 0;
    p.layout = campaign_help_screen(s);
    return true;
  }
  if (cmd != "score" && cmd != "help") return false;
  if (!deathmatch(s) && !coop(s)) {  // single player: only help closes
    p.screen = kScreenNone;
    return true;
  }
  if (p.screen == kScreenScores) {
    p.screen = kScreenNone;
    return true;
  }
  show_scores(s, slot, p.killer);
  return true;
}

void screens_frame(Q2Server& s) {
  for (int i = 0; i < sh::kMaxClients; i++)  // an open inventory's counts, every frame
    if (s.clients[i].active && s.players[i].inven_open)
      s.players[i].inventory = counts_of(s.players[i].body, s.opt.pack);
  if (s.frame_number % kRefresh != 0) return;
  for (int i = 0; i < sh::kMaxClients; i++) {
    Q2Player& p = s.players[i];
    if (!s.clients[i].active) continue;
    if (p.screen == kScreenScores)
      p.layout = q2_scoreboard(s, i, s.intermission_at > 0 ? -1 : p.killer);
    if (p.screen == kScreenMenu) ctf_menu_draw(s, i);
    if (p.screen == kScreenHelp) {  // the help computer's counts live, and its news read
      p.layout = campaign_help_screen(s);
      p.help_seen = s.help_changed;
      p.help_unread = 0;
    }
  }
}

void screens_died(Q2Server& s, int slot) {
  if (!deathmatch(s)) return;
  Q2Player& p = s.players[slot];
  if (p.screen == kScreenScores)
    p.screen = kScreenNone;
  else
    show_scores(s, slot, p.killer);
}

void screens_spawned(Q2Server& s, int slot) {
  s.players[slot].screen = kScreenNone;
  s.players[slot].inven_open = false;
  if (s.players[slot].ctf.asked && ctf_on(s) && ctf_side(s, slot) == CtfSide::none)
    ctf_menu_open(s, slot);
}

void screens_intermission(Q2Server& s) {
  if (!deathmatch(s) && !coop(s)) return;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active) show_scores(s, i, -1);
}

}  // namespace shooters_edge::server
