// Quake's scoreboard for the hub: q1_hub_board.hpp.
//
// ge:summary Quake's scoreboard for the hub: the record's rows drawn by its own board, read back
// ge:keywords q1 qw hub scoreboard hub_board
// ge:skill net ui
// ge:test tests/shooters_edge_q1_hub_board_test.cpp
#include "shooters_edge/games/q1/client/q1_hub_board.hpp"

#include "shooters_edge/games/q1/menu/q1_scoreboard.hpp"
#include "shooters_edge/menu/classic_art.hpp"

namespace shooters_edge::client {

namespace {

constexpr HubBoardPicture kPictures[] = {{"ranking", "gfx/ranking.lmp"}};

bool layout(const ge::net::Status& s, const HubBoardArt& art, ge::hub::BoardSheet& out) {
  menu::Scoreboard b;
  b.teamplay = !s.teams.empty();
  b.tells_loss = false;
  b.tells_minutes = says_minutes(s);
  for (const ge::net::StatusPlayer& p : s.players) {
    if ((p.flags & ge::net::kPlayerViewer) != 0) continue;
    const auto colour = [](uint8_t c) { return c == ge::net::kNoColourRow ? 0 : int{c}; };
    b.add({.name = p.name,
           .score = p.score,
           .ping_ms = int{p.ping_ms},
           .minutes = int{p.minutes},
           .team = p.team,
           .spectator = (p.flags & ge::net::kPlayerSpectator) != 0},
          {.top = colour(p.top), .bottom = colour(p.bottom)});
  }
  if (b.rows.empty()) return false;

  // The board draws with pictures of the right size and nothing in them: only where they stand
  // is read back.
  menu::ClassicArt set;
  set.glyphs.width = set.glyphs.height = 128;
  set.palette = art.palette;
  std::map<const ge::ui::Image*, std::string> names;
  for (const auto& [name, size] : art.pictures) {
    ge::ui::Image& picture = set.pictures[name];
    picture.width = static_cast<int>(size.w);
    picture.height = static_cast<int>(size.h);
    names[&picture] = name;
  }
  ge::ui::DrawList list;
  list.begin(4096, 4096);
  menu::q1_board_whole(list, set, b);
  sheet_of_list(list, set.glyphs, names, out);
  cut_sheet(out, 8, 320);
  return true;
}

}  // namespace

const HubBoard kQ1HubBoard{.layout = layout, .pictures = kPictures};

}  // namespace shooters_edge::client
