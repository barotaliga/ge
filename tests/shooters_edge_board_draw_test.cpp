// games/shooters_edge/client/hud/board_draw.hpp: a game's scoreboard laid out from a server's
// record and drawn into a box of the menu: inside the box with its shape kept, in the menu's
// letters, the rows the best first; nothing drawn for an empty server or a game without a board.
//
// ge:summary Test: a game's scoreboard drawn in the menu from a server's record
// ge:keywords test scoreboard server-preview draw_board board-pack join-a-game
// ge:skill ui classic testing
#include "shooters_edge/client/hud/board_draw.hpp"

#include <algorithm>

#include "check.hpp"
#include "shooters_edge/games/q1/client/q1_hub_board.hpp"

namespace cl = shooters_edge::client;
namespace gn = ge::net;
namespace ui = ge::ui;

namespace {

gn::StatusPlayer player(const char* name, int score, uint16_t ping) {
  gn::StatusPlayer p;
  p.name = name;
  p.score = score;
  p.ping_ms = ping;
  return p;
}

cl::BoardPack pack() {
  cl::BoardPack p;
  p.board = &cl::kQ1HubBoard;
  p.letters = ui::make_image(128, 128, ui::hex(0xffffff));
  return p;
}

}  // namespace

TEST(a_servers_board_is_drawn_inside_its_box_in_the_menus_letters) {
  const cl::BoardPack p = pack();
  gn::Status s;
  s.players = {player("ada", 3, 40), player("brisk", 21, 66)};
  ui::DrawList list;
  list.begin(1280, 720);
  const ui::Rect box{160, 100, 960, 500};
  CHECK(cl::draw_board(list, p, s, box));
  int letters = 0;
  float ada = 0, brisk = 0;
  for (const ui::Cmd& c : list.cmds()) {
    if (c.kind != ui::CmdKind::box) continue;
    const ui::Rect& r = c.box.rect;
    CHECK(r.x >= box.x - 1 && r.right() <= box.right() + 1);
    CHECK(r.y >= box.y - 1 && r.bottom() <= box.bottom() + 1);
    if (c.box.image != &p.letters) continue;
    letters++;
    CHECK(c.box.rect.w > 0 && std::abs(c.box.rect.w - c.box.rect.h) < 0.01f);
    const int code = static_cast<int>(c.box.uv.y / 8) * 16 + static_cast<int>(c.box.uv.x / 8);
    if ((code & 0x7f) == 'k') brisk = r.y;  // in one name alone
    if ((code & 0x7f) == 'd') ada = r.y;
  }
  CHECK(letters > 10);
  CHECK(brisk > 0 && brisk < ada);
}

TEST(colour_marks_paint_a_name_and_are_never_drawn) {
  cl::HubBoard tinted;
  tinted.layout = [](const gn::Status& s, const cl::HubBoardArt&, ge::hub::BoardSheet& out) {
    ge::hub::BoardItem i;
    i.text = s.players[0].name;
    i.coloured = true, i.rgb = 0xffffff;
    out.items.push_back(i);
    return true;
  };
  cl::BoardPack p = pack();
  p.board = &tinted;
  gn::Status s;
  s.players = {player("^2F^7red", 3, 40)};
  ui::DrawList list;
  list.begin(1280, 720);
  CHECK(cl::draw_board(list, p, s, {0, 0, 1280, 720}));
  int carets = 0, green = 0, white = 0;
  for (const ui::Cmd& c : list.cmds()) {
    if (c.kind != ui::CmdKind::box || c.box.image != &p.letters) continue;
    const int code = static_cast<int>(c.box.uv.y / 8) * 16 + static_cast<int>(c.box.uv.x / 8);
    const ui::Color ink = c.box.fill.at(0, 0);
    carets += code == '^';
    green += code == 'F' && ink.r == 0 && ink.g == 1 && ink.b == 0;
    white += code == 'e' && ink.r == 1 && ink.g == 1 && ink.b == 1;
  }
  CHECK(carets == 0 && green == 1 && white == 1);
}

TEST(no_board_is_drawn_for_an_empty_server_or_a_game_without_one) {
  cl::BoardPack p = pack();
  gn::Status s;
  ui::DrawList list;
  list.begin(1280, 720);
  CHECK(!cl::draw_board(list, p, s, {0, 0, 1280, 720}));
  s.players = {player("ada", 3, 40)};
  p.board = nullptr;
  CHECK(!cl::draw_board(list, p, s, {0, 0, 1280, 720}));
  CHECK(list.cmds().empty());
}
