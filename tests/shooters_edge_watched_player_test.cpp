// games/shooters_edge/client/tv/watched_player.hpp: what a hub's page shows of the player it
// follows: his weapon in the hand and his numbers in the bar, the other player's from the frame the
// watcher picks him, and neither a hand nor a bar in an intermission.
//
// ge:summary Test: a hub page's held weapon and status bar follow the player being watched
// ge:keywords test web watch watched-player held-weapon status-bar switch-player spectate
// ge:skill net shooter ui testing
#include "shooters_edge/client/tv/watched_player.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <cmath>
#include <string>

#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
using shooters_edge::view::Weapon;

// A game folder holding a palette and the eight held weapons, each the sample model.
cl::SearchPath weapons() {
  const cl::GameAdapter& game = cl::home_adapter();
  const std::vector<uint8_t> model = ge::morph::write_model(ge::morph::sample_model());
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"gfx/palette.lmp", std::vector<uint8_t>(768, 90)}};
  for (const std::string_view name : game.game->held_weapons)
    files.emplace_back(std::string(name), model);
  cl::SearchPath out;
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  CHECK_MSG(cl::add_archive(out, "pak0.pak", std::move(pak), error), error);
  return out;
}

// The frame seen through slot `player`: the rocket launcher in slot 0's hand, the shotgun in 1's.
cl::DemoState through(int player) {
  cl::DemoState s;
  s.format = cl::DemoFormat::multiview;
  s.player = player;
  s.stats[cl::kStatHealth] = player == 0 ? 100 : 40;
  s.stats[cl::kStatWeapon] = 1;
  s.stats[cl::kStatActiveWeapon] = player == 0 ? 32 : 1;
  return s;
}

// What the bar draws, piece by piece: each box's place and the piece of its picture, each text.
std::string bar_of(cl::WatchedPlayer& p, const cl::DemoState& s, float& px) {
  ge::ui::DrawList list;
  list.begin(640, 360);
  px = p.bar(list, s, s, 1, 640, 360);
  std::string out;
  for (const ge::ui::Cmd& c : list.cmds()) {
    for (const float v : {c.box.rect.x, c.box.rect.y, c.box.rect.w, c.box.uv.x, c.box.uv.y})
      out += std::to_string(v) + " ";
    out += c.text.text + "\n";
  }
  return out;
}

}  // namespace

TEST(the_page_shows_the_followed_players_weapon_and_bar_and_the_next_ones_when_he_is_picked) {
  const cl::SearchPath files = weapons();
  cl::WatchedPlayer p;
  p.open(files, cl::home_adapter());
  CHECK(p.weapons().size() >= 8);
  p.level();
  const ge::render::FrameView view;
  const auto held = [&](const cl::DemoState& s) {
    const shooters_edge::view::HandFrame* f = nullptr;
    for (int i = 0; i < 80; i++) f = p.hand(s, view, i * 0.013, 0.013);  // past the switch
    return f;
  };
  const auto* first = held(through(0));
  CHECK(first != nullptr && first->drawn && first->weapon == Weapon::rocket_launcher);
  float px = 0;
  const std::string his = bar_of(p, through(0), px);
  CHECK(!his.empty());
  const auto* next = held(through(1));  // the watcher picks the other one
  CHECK(next != nullptr && next->drawn && next->weapon == Weapon::shotgun);
  CHECK(bar_of(p, through(1), px) != his);
  cl::DemoState over = through(1);
  over.intermission = true;
  CHECK(!held(over)->drawn);
  CHECK(bar_of(p, over, px).empty() && px == 0);
}

// The world is shown half the bar's height up, so the middle his shots fly to is there too: the dot
// stands on it in every frame but a page's first.
TEST(the_crosshair_stands_where_the_view_over_the_bar_has_its_middle) {
  const cl::SearchPath files = weapons();
  cl::WatchedPlayer p;
  p.open(files, cl::home_adapter());
  p.hud().look = "classic";
  p.hud().crosshair.style = 1;
  const auto dot_y = [&](const cl::DemoState& s) {
    ge::ui::DrawList list;
    list.begin(640, 360);
    p.bar(list, s, s, 1, 640, 360);
    float y = -1;
    for (const ge::ui::Cmd& c : list.cmds()) {
      const auto& r = c.box.rect;
      if (r.w > 0 && r.w < 12 && r.h < 12 && std::abs(r.x + r.w / 2 - 320) < 1.01f &&
          std::abs(r.y + r.h / 2 - 180) < 60)
        y = r.y + r.h / 2;
    }
    return y;
  };
  dot_y(through(0));
  const float y = dot_y(through(0));
  CHECK(p.view_rise() > 0.05);  // the classic bar takes its share
  const float middle = 180 - static_cast<float>(p.view_rise()) * 180;
  CHECK_MSG(std::abs(y - middle) < 1.01f, std::to_string(y) + " for " + std::to_string(middle));
  cl::DemoState over = through(0);
  over.intermission = true;
  dot_y(over);
  CHECK(p.view_rise() == 0);  // no bar: the view stands in the whole picture again
}

// TAB on a hub's page: the game's own board in its own pictures, as the window draws it.
TEST(the_page_draws_the_games_own_scoreboard_while_tab_is_held) {
  cl::SearchPath files;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> art;
  for (auto& [name, bytes] : shooters_edge::menu::q1_menu_fixture_files())
    art.emplace_back(name, std::move(bytes));
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(art, &pak, &error), error);
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  const cl::ClassicPictures pictures =
      cl::load_classic_pictures(files, false, {}, &cl::home_adapter());
  CHECK(pictures.menu.pages != nullptr && pictures.menu.pages->board != nullptr);
  cl::WatchedPlayer p;
  p.open(files, cl::home_adapter());
  cl::DemoState s = through(0);
  s.map = "dm4";
  s.serverinfo = {{"deathmatch", "1"}};
  s.names[0] = "anna";
  s.names[1] = "bo";
  const auto drawn = [&] {
    ge::ui::DrawList list;
    list.begin(640, 480);
    p.bar(list, s, s, 1, 640, 480);
    return list.cmds().size();
  };
  const size_t bar = drawn();
  p.scores = true;
  const size_t with_board = drawn();
  CHECK_MSG(with_board > bar, std::to_string(bar) + " " + std::to_string(with_board));
  p.scores = false;
  CHECK(drawn() == bar);
}

TEST(the_page_is_told_whose_eyes_the_picture_is_by_his_raw_name) {
  cl::DemoState s = through(1);
  s.players.resize(32);
  CHECK(cl::followed_name(s).empty());  // a recording that names no one
  s.names[0] = "^1ruby";
  s.names[1] = "\xc2\xef\xe2";  // the classic games' second set of letters
  CHECK(cl::followed_name(s) == "\xc2\xef\xe2");
  s.player = 0;
  CHECK(cl::followed_name(s) == "^1ruby");
  s.spectator[0] = true;  // looking about on his own
  CHECK(cl::followed_name(s).empty());
  for (const int nobody : {-1, 32, 64}) {
    s.player = nobody;
    CHECK(cl::followed_name(s).empty());
  }
}
