// Quake III Arena's scoreboard for the hub: q3_hub_board.hpp.
//
// ge:summary Quake III Arena's scoreboard for the hub: a record's rows laid out, turned to items
// ge:keywords q3 hub scoreboard column-heads team-bands hub_board
// ge:skill net ui
// ge:test tests/shooters_edge_q3_hub_board_test.cpp
#include "shooters_edge/games/q3/client/q3_hub_board.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "shooters_edge/games/q3/hud/q3_scoreboard.hpp"

namespace shooters_edge::client {

namespace gn = ge::net;

namespace {

constexpr int kTeamGame = 3;
constexpr int kFree = 0, kRed = 1, kBlue = 2, kWatching = 3;

constexpr HubBoardPicture kPictures[] = {{"tab_score", "menu/tab/score.tga"},
                                         {"tab_ping", "menu/tab/ping.tga"},
                                         {"tab_time", "menu/tab/time.tga"},
                                         {"tab_name", "menu/tab/name.tga"}};

uint32_t rgb_of(const hud::Q3Tint& t) {
  const auto byte = [](float v) {
    return static_cast<uint32_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255));
  };
  return byte(t.r) << 16 | byte(t.g) << 8 | byte(t.b);
}

bool layout(const gn::Status& s, const HubBoardArt& /*art*/, ge::hub::BoardSheet& out) {
  hud::Q3BoardInput in;
  in.key = in.whole = true;
  in.client = -1;
  in.own_team = kWatching;
  in.icons = in.icons_3d = false;
  in.tells_minutes = says_minutes(s);
  bool playing = false, sides = !s.teams.empty();
  for (const gn::StatusPlayer& p : s.players) {
    if ((p.flags & gn::kPlayerViewer) != 0) continue;
    hud::Q3BoardRow r;
    r.client = static_cast<int>(in.rows.size());
    r.name = p.name;
    r.score = p.score, r.ping = p.ping_ms, r.minutes = p.minutes;
    r.team = (p.flags & gn::kPlayerSpectator) != 0 ? kWatching
             : p.team == "red"                     ? kRed
             : p.team == "blue"                    ? kBlue
                                                   : kFree;
    if (r.team == kWatching && r.ping == 0) r.ping = -2;  // a record without his ping
    playing = playing || r.team != kWatching;
    sides = sides && r.team != kFree;
    in.rows.push_back(std::move(r));
  }
  if (!playing) return false;
  std::stable_sort(in.rows.begin(), in.rows.end(),
                   [](const auto& a, const auto& b) { return a.score > b.score; });
  if (sides) {
    in.game_type = kTeamGame;
    for (const gn::StatusTeam& t : s.teams) {
      if (t.name == "red") in.red = t.score;
      if (t.name == "blue") in.blue = t.score;
    }
  } else {
    for (hud::Q3BoardRow& r : in.rows)
      if (r.team != kWatching) r.team = kFree;
  }

  std::vector<hud::Q3HudOp> ops;
  if (!hud::q3_scoreboard_layout(in, ops)) return false;
  for (hud::Q3HudOp& op : ops) {
    ge::hub::BoardItem i;
    i.x = op.x, i.y = op.y, i.w = op.w, i.h = op.h;
    i.alpha = op.tint.a;
    if (op.kind == hud::Q3HudOp::Kind::text) {
      i.coloured = true;
      i.rgb = rgb_of(op.tint);
      i.shadow = op.shadow;
      i.text = std::move(op.text);
    } else if (op.name == "gfx/2d/colorbar") {  // a white picture: the band is its tint
      i.kind = ge::hub::BoardItem::Kind::fill;
      i.rgb = rgb_of(op.tint);
    } else {
      const std::string file = op.name + ".tga";
      const auto* known = std::find_if(std::begin(kPictures), std::end(kPictures),
                                       [&](const HubBoardPicture& p) { return p.file == file; });
      if (known == std::end(kPictures)) continue;
      i.kind = ge::hub::BoardItem::Kind::picture;
      i.text = known->name;
    }
    out.items.push_back(std::move(i));
  }
  cut_sheet(out, 8, 640);
  // A band runs from edge to edge, as on the screen.
  for (ge::hub::BoardItem& i : out.items)
    if (i.kind == ge::hub::BoardItem::Kind::fill) i.x = 0, i.w = static_cast<float>(out.width);
  return true;
}

}  // namespace

const HubBoard kQ3HubBoard{.layout = layout, .pictures = kPictures, .sheet = "gfx/2d/bigchars.tga"};

}  // namespace shooters_edge::client
