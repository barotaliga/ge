// Capture the flag's screens (q2_ctf.hpp): the bar's flags, captures and the name of who is looked
// at, the scoreboard in two columns, and the menu a newcomer picks his side from. All are layout
// programs (q2/hud/q2_layout.hpp) every Quake II client draws; the stats' meanings are the ones
// clients and bots know the game by.
//
// ge:summary Capture the flag's bar, two-sided scoreboard, player names and join menu (Quake II)
// ge:keywords q2-ctf ctf-hud ctf_stats i_ctf1 i_ctf1d i_ctf1t ctfsb1 sbfctf1 ctf_scoreboard
// ge:keywords id-view team-menu join-menu captures-shown layout stat-17
// ge:skill shooter ui
// ge:test tests/shooters_edge_q2_ctf_test.cpp
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

#include "shooters_edge/q2/defs/q2_limits.hpp"
#include "shooters_edge/q2/server/q2_ctf.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_map.hpp"
#include "shooters_edge/q2/server/q2_screens.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/q2/server/q2_server_internal.hpp"
#include "shooters_edge/q2/server/q2_spectate.hpp"

namespace shooters_edge::server {

namespace rules = detail::q2_server;

namespace {

// The bar's slots, from 17 up. The match's text slot (28) and the warning's (30) say which side
// has too many players; 31 is a watcher's own flag (17 in the other games).
enum Slot : uint8_t {
  kRedFlag = 17,
  kRedCaptures,
  kBlueFlag,
  kBlueCaptures,
  kCarried,
  kInRed,
  kInBlue,
  kRedHeader,
  kBlueHeader,
  kTech = 26,
  kNamed = 27,
  kBlueCrowd = 28,
  kNamedColour = 29,
  kRedCrowd = 30,
};

// The pictures, by `Q2Ctf::pictures`. A side's three flag pictures stand in `CtfFlagAt`'s order.
constexpr const char* kPictures[kCtfPictures] = {"i_ctf1",  "i_ctf1d", "i_ctf1t", "i_ctf2",
                                                 "i_ctf2d", "i_ctf2t", "i_ctfj",  "ctfsb1",
                                                 "ctfsb2",  "sbfctf1", "sbfctf2"};
enum Picture : uint8_t { kFlags = 0, kJoined = 6, kHeaders = 7, kSmallFlags = 9 };

constexpr double kBlinks_s = 5;    // the scorers' flag, after a capture
constexpr int kLooksEvery = 3;     // frames between looks for a name
constexpr float kLooks = 1024;     // units along the view
constexpr double kNearView = 0.9;  // the cosine of the widest angle a name is told at
constexpr int kColumn = 160;
constexpr int kFirstRow = 42, kRowHeight = 8, kMostRows = 16;
constexpr size_t kBoardMost = 1000;  // letters, with room for the counts left out

bool lit(const Q2Server& s) { return (s.frame_number & 8) != 0; }

std::string text(const char* format, auto... values) {
  char line[160];
  const int n = std::snprintf(line, sizeof line, format, values...);
  return std::string(line, static_cast<size_t>(std::clamp(n, 0, int(sizeof line) - 1)));
}

sh::Vec3f place(const Q2Player& p) { return rules::unpack(p.move.origin); }

bool stands(const Q2Server& s, int slot) {
  return s.clients[slot].active && !s.clients[slot].spectator && s.players[slot].alive;
}

// Who player `slot` looks at: the one his view meets, else the one nearest its middle in sight.
int seen_by(const Q2Server& s, int slot) {
  const Q2Player& p = s.players[slot];
  const sh::Vec3f from = place(p), way = sh::angle_vectors(p.view_angles).forward;
  int best = -1;
  double most = kNearView;
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (i == slot || !stands(s, i)) continue;
    const sh::Vec3f at = place(s.players[i]), d = at - from;
    const double far = sh::length(d);
    if (far <= 0) continue;
    double facing = double(sh::dot(d, way)) / far;
    // The view goes through his body: before anyone it only passes by.
    const sh::Vec3f abreast = from + way * (float(far * facing));
    const bool met = facing > 0 && far < double(kLooks) && sh::length(abreast - at) < 16;
    if (met) facing = 2 - far / double(kLooks);
    if (facing <= most) continue;
    if (map_trace(s, from, {}, {}, at, sh::kSqSolid).fraction < 1) continue;
    most = facing;
    best = i;
  }
  return best;
}

// The side ahead: by captures, then by its players' points; none when level.
CtfSide ahead(const Q2Server& s) {
  int red = s.ctf.captures[0], blue = s.ctf.captures[1];
  if (red == blue) {
    red = ctf_frags(s, CtfSide::red);
    blue = ctf_frags(s, CtfSide::blue);
  }
  return red > blue ? CtfSide::red : blue > red ? CtfSide::blue : CtfSide::none;
}

// A side with two more than the other, which has two at least to be worth evening out.
bool crowded(const Q2Server& s, CtfSide side) {
  const int here = ctf_players(s, side), there = ctf_players(s, ctf_other(side));
  return here - there >= 2 && there >= 2;
}

// A column's players, best first (equal scores in slot order).
std::vector<int> column(const Q2Server& s, CtfSide side) {
  std::vector<int> out;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active && ctf_side(s, i) == side) out.push_back(i);
  std::stable_sort(out.begin(), out.end(),
                   [&](int a, int b) { return s.players[a].frags > s.players[b].frags; });
  return out;
}

std::string score_row(const Q2Server& s, int slot, int x, int y) {
  return text("ctf %d %d %d %d %d ", x, y, slot, static_cast<int>(s.players[slot].frags),
              std::min(s.clients[slot].ping_ms, 999));
}

// The menu's rows that can be picked.
constexpr CtfSide kChoices[] = {CtfSide::red, CtfSide::blue, CtfSide::none};
constexpr int kChoiceCount = static_cast<int>(std::size(kChoices));

}  // namespace

const char* tech_bar_program() { return "if 26 yb -129 xr -26 pic 26 endif "; }

std::string ctf_bar_program() {
  return std::string("xr -50 yt 2 num 3 14 ") + tech_bar_program() +
         "yb -102 if 17 xr -26 pic 17 endif xr -62 num 2 18 "
         "if 22 yb -104 xr -28 pic 22 endif "
         "yb -75 if 19 xr -26 pic 19 endif xr -62 num 2 20 "
         "if 23 yb -77 xr -28 pic 23 endif "
         "if 21 yt 26 xr -24 pic 21 endif "
         "if 29 xv 96 yb -58 pic 29 endif "
         "if 27 xv 112 yb -58 stat_string 27 endif "
         "if 30 xl 0 yb -88 string \"WARNING: Red has too many players\" endif "
         "if 28 xl 0 yb -88 string \"WARNING: Blue has too many players\" endif "
         "if 31 xv 0 yb -68 string2 \"SPECTATOR MODE\" endif "
         "if 16 xv 0 yb -78 string \"Chasing\" xv 64 stat_string 16 endif ";
}

void ctf_bar_start(Q2Server& s) {
  if (!s.ctf.on) return;
  std::vector<std::string>& images = s.world.images;
  for (int i = 0; i < kCtfPictures; i++) {
    const auto found = std::find(images.begin(), images.end(), kPictures[i]);
    s.ctf.pictures[size_t(i)] = static_cast<int16_t>(found - images.begin());
    if (found == images.end()) images.emplace_back(kPictures[i]);
  }
  s.world.names_apart = true;  // the bar names a player without his skin
}

void ctf_stats(const Q2Server& s, int slot, int16_t* stats) {
  if (const int tech = tech_item_of(s, slot); tech >= 0)
    stats[kTech] = s.item_images[size_t(sq_item_number(tech, s.things))];
  if (!s.ctf.on) return;
  const auto& pics = s.ctf.pictures;
  const Q2CtfSeat& me = s.players[slot].ctf;
  const bool blinks = s.level_time - s.ctf.scored_at < kBlinks_s;
  for (const CtfSide side : kCtfSides) {
    const auto k = static_cast<int>(ctf_index(side));
    const int flag = kFlags + 3 * k + static_cast<int>(s.ctf.flag[size_t(k)]);
    const bool out = blinks && s.ctf.scored == side && !lit(s);
    stats[kRedFlag + 2 * k] = out ? int16_t{0} : pics[size_t(flag)];
    stats[kRedCaptures + 2 * k] = static_cast<int16_t>(s.ctf.captures[size_t(k)]);
    stats[kInRed + k] = ctf_side(s, slot) == side ? pics[kJoined] : int16_t{0};
    // Between levels the winners' header blinks; both do when neither won.
    const CtfSide won = s.intermission_at > 0 && lit(s) ? ahead(s) : ctf_other(side);
    stats[kRedHeader + k] =
        won == side || won == CtfSide::none ? int16_t{0} : pics[kHeaders + size_t(k)];
  }
  if (me.carries != CtfSide::none && lit(s))
    stats[kCarried] = pics[size_t(kFlags) + 3 * ctf_index(me.carries)];
  stats[kRedCrowd] = crowded(s, CtfSide::red) ? 1 : 0;
  stats[kBlueCrowd] = crowded(s, CtfSide::blue) ? 1 : 0;
  if (me.names && me.looked_at >= 0 && s.clients[me.looked_at].active) {
    stats[kNamed] = static_cast<int16_t>(gc::protocol::kQ2Cs.general + me.looked_at);
    if (const CtfSide his = ctf_side(s, me.looked_at); his != CtfSide::none)
      stats[kNamedColour] = pics[size_t(kSmallFlags) + ctf_index(his)];
  }
}

void ctf_look_frame(Q2Server& s) {
  if (!s.ctf.on || s.frame_number % kLooksEvery != 0) return;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active)
      s.players[i].ctf.looked_at = s.players[i].ctf.names ? seen_by(s, i) : -1;
}

std::string ctf_scoreboard(const Q2Server& s) {
  std::string out;
  const auto fits = [&](const std::string& more) {
    if (out.size() + more.size() > kBoardMost) return false;
    out += more;
    return true;
  };
  std::vector<int> sides[2];
  int lowest = 0, shown[2] = {};
  for (const CtfSide side : kCtfSides) {
    const auto k = static_cast<int>(ctf_index(side));
    sides[k] = column(s, side);
    const int x = k * kColumn;
    const std::string points =
        text("%4d/%-3d", ctf_frags(s, side), static_cast<int>(sides[k].size()));
    fits(text("if %d xv %d yv 8 pic %d endif xv %d yv 28 string \"%s\" xv %d yv 12 num 2 %d ",
              kRedHeader + k, x + 8, kRedHeader + k, x + 40, points.c_str(), k == 0 ? 98 : 256,
              kRedCaptures + 2 * k));
  }
  // Row by row, so a full board shows both sides' best.
  for (int r = 0; r < kMostRows; r++)
    for (int k = 0; k < 2; k++) {
      if (r != shown[k] || r >= static_cast<int>(sides[k].size())) continue;
      const int slot = sides[k][size_t(r)], x = k * kColumn, y = kFirstRow + r * kRowHeight;
      std::string row = score_row(s, slot, x, y);
      if (const CtfSide has = s.players[slot].ctf.carries; has != CtfSide::none)
        row += text("xv %d yv %d picn sbfctf%d ", x + 56, y, static_cast<int>(ctf_index(has)) + 1);
      if (!fits(row)) continue;
      shown[k] = r + 1;
      lowest = r;
    }
  int y = kFirstRow + (lowest + 2) * kRowHeight;
  const std::vector<int> watching = column(s, CtfSide::none);
  if (!watching.empty() && fits(text("xv 0 yv %d string2 \"Spectators\" ", y))) {
    for (size_t n = 0; n < watching.size(); n++) {
      if (n % 2 == 0) y += kRowHeight;
      if (!fits(score_row(s, watching[n], n % 2 == 0 ? 0 : kColumn, y))) break;
    }
  }
  for (int k = 0; k < 2; k++) {  // past the limit kept for this: a client keeps a little more
    const int left = static_cast<int>(sides[k].size()) - shown[k];
    const std::string more = text("xv %d yv %d string \"..and %d more\" ", k * kColumn + 8,
                                  kFirstRow + shown[k] * kRowHeight, left);
    if (left > 0 && out.size() + more.size() <= kLayoutMost) out += more;
  }
  return out;
}

void ctf_menu_open(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  p.inven_open = false;
  p.screen = kScreenMenu;
  // The side in need first.
  p.ctf.menu_row = ctf_players(s, CtfSide::blue) < ctf_players(s, CtfSide::red) ? 1 : 0;
  ctf_menu_draw(s, slot);
}

bool ctf_menu_command(Q2Server& s, int slot, const std::string& word) {
  if (!s.ctf.on) return false;
  Q2Player& p = s.players[slot];
  if (p.screen != kScreenMenu) {
    if (word != "inven" || ctf_side(s, slot) != CtfSide::none) return false;
    ctf_menu_open(s, slot);  // a watcher has nothing to carry: his key opens the menu
    return true;
  }
  const int way = word == "invnext" ? 1 : word == "invprev" ? -1 : 0;
  if (way != 0) {
    p.ctf.menu_row = (p.ctf.menu_row + way + kChoiceCount) % kChoiceCount;
    ctf_menu_draw(s, slot);
    return true;
  }
  if (word == "inven") {
    p.screen = kScreenNone;
    return true;
  }
  if (word != "invuse") return false;
  const CtfSide side = kChoices[p.ctf.menu_row];
  p.screen = kScreenNone;
  if (side == CtfSide::none) {
    spectate_chase(s, slot);
  } else if (!ctf_join(s, slot, side)) {
    fight_print(s, slot, "The match is closed to new players.\n");
  }
  return true;
}

void ctf_menu_draw(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  std::string title = s.world.map_title.empty() ? s.map_name : s.world.map_title;
  std::replace(title.begin(), title.end(), '"', '\'');
  std::string out = "xv 32 yv 8 picn inventory ";
  const auto line = [&](int row, const std::string& words, bool bright) {
    out += "xv 0 yv " + std::to_string(32 + row * kRowHeight) +
           (bright ? " cstring2 \"" : " cstring \"") + words + "\" ";
  };
  const auto count = [&](CtfSide side) {
    const int n = ctf_players(s, side);
    return "(" + std::to_string(n) + (n == 1 ? " player)" : " players)");
  };
  line(0, "Quake II", true);
  line(1, "Capture the Flag", true);
  line(3, title.substr(0, 27), false);
  const char* const kWords[] = {"Join Red Team", "Join Blue Team", "Chase Camera"};
  for (int i = 0; i < kChoiceCount; i++) {
    const bool on = i == p.ctf.menu_row;
    line(5 + 3 * i, on ? "> " + std::string(kWords[i]) + " <" : kWords[i], on);
    if (kChoices[i] != CtfSide::none) line(6 + 3 * i, count(kChoices[i]), false);
  }
  line(14, "[ and ] move, ENTER picks,", false);
  line(15, "TAB closes", false);
  p.layout = std::move(out);
}

}  // namespace shooters_edge::server
