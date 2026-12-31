// Return to Castle Wolfenstein's match pages: a side, a class and a weapon picked by the pages' own
// buttons, what the server is asked for, the goals read, the lists of things to say.
//
// ge:summary Tests of Return to Castle Wolfenstein's side, class and weapon page and its messages
// ge:keywords test rtcw multiplayer match-pages limbo class-setup spawn-list voice-menu limbo-chat
// ge:skill testing ui
#include "shooters_edge/games/rtcw/menu/rtcw_match_pages.hpp"

#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "gen3/keys.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_window.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace {

namespace gn = ge::gen3;
namespace menu = shooters_edge::menu;
namespace hud = shooters_edge::hud;

constexpr const char* kFile = R"({
  menuDef { name "wm_limboView" visible 0 rect 0 0 640 480
    onOpen { uiScript update "ui_GetName"; uiScript setObjective 0; uiScript setWeaponPics;
             uiScript showObjectiveView }
    onClose { uiScript update "ui_SetName" }
    itemDef { name allies type 1 rect 0 0 20 20 visible 1 style 1
      action { uiScript wm_pickitem2 1 2; uiScript setLimboOptionMenu 1 } }
    itemDef { name watch type 1 rect 20 0 20 20 visible 1 style 1
      action { uiScript wm_pickitem2 1 3 } }
    itemDef { name engineer type 1 rect 40 0 20 20 visible 1 style 1
      action { uiScript wm_pickitem2 2 4 } }
    itemDef { name lieutenant type 1 rect 60 0 20 20 visible 1 style 1
      action { uiScript wm_pickitem2 2 3 } }
    itemDef { name goal type 1 rect 80 0 20 20 visible 1 style 1
      action { uiScript setObjective 1 } }
    itemDef { name spawns type 1 rect 100 0 20 20 visible 1 style 1
      action { uiScript showSpawnWindow 1 } }
    itemDef { name back type 1 rect 120 0 20 20 visible 1 style 1
      action { uiScript showSpawnWindow 0 } }
    itemDef { name done type 1 rect 140 0 20 20 visible 1 style 1
      action { uiScript startMultiplayer } }
    itemDef { name window_weapon_pic rect 0 100 60 20 visible 1 style 3 background "x" decoration }
    itemDef { name window_objectivePic rect 0 200 60 20 visible 0 style 3 decoration }
    itemDef { name window_objectiveButton0 rect 200 0 9 9 visible 1 style 3 decoration }
    itemDef { name window_objectiveButton2 rect 210 0 9 9 visible 1 style 3 decoration }
    itemDef { name said rect 5 300 419 104 visible 1 style 1 ownerdraw 259 textfont 1
      textscale .25 forecolor 1 1 1 1 decoration }
    itemDef { name window_feeder_lieutweap type 6 rect 200 100 200 40 visible 0 style 1
      feeder 0x13 horizontalscroll elementwidth 50 elementheight 20 elementtype 1 } }
  menuDef { name "wm_quickmessage" visible 0 rect 0 0 640 480
    execKey "f" { uiScript wm_sayPlayerClass; close wm_quickmessage } }
})";

bool page_file(const std::string& path, std::string& out) {
  const bool list = path == menu::kRtcwMatchPages;
  if (!list && path != "ui_mp/one.menu") return false;
  out = list ? R"({ loadMenu { "ui_mp/one.menu" } })" : kFile;
  return true;
}

struct Match {
  std::vector<std::string> asked;
  std::string name = "one";
  menu::RtcwMatchPages pages;
  bool read = false;

  Match() : pages(host()) {
    read = pages.read(page_file, nullptr);
    auto texts = std::make_shared<hud::RtcwMatchTexts>();
    texts->about = "what it is about";
    texts->picture = "a.roq";
    texts->goals.push_back({.full = {"hold*it", "take*it"}, .brief = {}, .picture = "goal.tga"});
    texts->spawns = {"the beach"};
    pages.tell(texts, {});
  }
  menu::RtcwMatchPagesHost host() {
    menu::RtcwMatchPagesHost h;
    h.menus.command = [this](const std::string& line) { asked.push_back(line); };
    h.frame.setting = [this](std::string_view which) {
      return which == "name" ? name : std::string();
    };
    h.film = [](const std::string&) { return true; };
    return h;
  }
  void click(float x) {
    pages.pointer(x, 10);
    for (const bool down : {true, false}) pages.key(gn::kKeyyMouse1, down);
  }
  std::vector<gn::MenuPiece> drawn() {
    std::vector<gn::MenuPiece> out;
    pages.draw(out);
    return out;
  }
  bool shows(std::string_view picture) {
    for (const gn::MenuPiece& p : drawn())
      if (p.picture == picture) return true;
    return false;
  }
};

constexpr float kAllies = 10, kWatch = 30, kEngineer = 50, kLieutenant = 70, kGoal = 90,
                kDone = 150;

TEST(a_side_and_a_class_picked_ask_the_server_once_the_page_is_put_away) {
  Match m;
  CHECK(m.read && !m.pages.up());
  CHECK(m.pages.open_sides(hud::kRtcwWatchers) && m.pages.sides_up());
  m.click(kAllies);
  m.click(kLieutenant);
  CHECK(m.asked.empty());
  CHECK(m.shows("ui_mp/assets/weapon_thompson.tga"));
  m.click(kDone);
  CHECK(!m.pages.up());
  CHECK(m.asked == std::vector<std::string>({R"(limbomessage "Allied" "lieutenant" "Thompson")",
                                             "cmd team blue 3 4 0 0 1"}));
  CHECK(uint8_t(m.pages.pick.setup()) == (4 | 3 << 4 | 1 << 6));
}

TEST(what_waiting_players_say_stands_at_the_foot_of_its_place) {
  Match m;
  CHECK(m.pages.open_sides(hud::kRtcwWatchers));
  const std::vector<hud::RtcwSaidLine> said = {{"Anna: first", 1}, {"Bo: second", 2}};
  m.pages.tell(nullptr, said);
  const auto row_of = [&](std::string_view text) {
    for (const gn::MenuPiece& p : m.drawn())
      if (p.text.text == text) return p.text.y;
    return 0.0f;
  };
  CHECK(row_of("Bo: second") == 300 + 6 * 9);
  CHECK(row_of("Anna: first") == 300 + 5 * 9);
}

TEST(the_game_is_seen_in_the_pages_own_place_while_it_is_up) {
  gn::PictureBook art;
  shooters_edge::client::RtcwMatchWindow window(art, nullptr);
  window.read(page_file);
  CHECK(window.view_box(1280, 960).w == 0);
  CHECK(window.pages.open_sides(hud::kRtcwWatchers));
  const shooters_edge::client::ViewRect box = window.view_box(1280, 960);
  CHECK(box.x == 20 && box.y == 316 && box.w == 840 && box.h == 624);
  // On a wide screen the page stands in the middle, and the place with it.
  CHECK(window.view_box(1280, 720).x == 175);
  window.close();
  CHECK(window.view_box(1280, 960).w == 0);
}

// The side, class and weapon he plays are three settings: a recording of his controls joins with
// them.
TEST(what_he_plays_is_kept_in_settings_and_the_page_opens_on_it) {
  gn::PictureBook art;
  ge::console::Console console;
  shooters_edge::client::RtcwOwnView own;
  shooters_edge::client::add_rtcw_view_cvars(console.cvars(), own);
  const auto kept = [&](const char* name) { return console.cvars().find(name)->value; };
  console.execute("mp_team 1; mp_playerType 3; mp_weapon 5");
  shooters_edge::client::RtcwDemoView view;
  {
    shooters_edge::client::RtcwMatchWindow window(art, &console);
    window.read(page_file);
    view.player.persistant[3] = hud::kRtcwWatchers;
    window.follow(view, 0);
    CHECK(window.pages.pick.play_as == menu::RtcwPlayAs::lieutenant);
    CHECK(window.pages.pick.gun == 5);
    CHECK(kept("mp_team") == "1");  // watching keeps the side he last fought on
    // He is put on the other side as a medic without the page: a typed word.
    window.pages.close();
    view.player.persistant[3] = hud::kRtcwAxis;
    view.player.stats[ge::classic::kRtcwStatPlayerClass] = 1;
    window.follow(view, 0);
    CHECK(kept("mp_team") == "0" && kept("mp_playerType") == "1" && kept("mp_weapon") == "0");
  }
  CHECK(menu::RtcwMatchPick::kept("1", "0", "8").asks() == "team blue 0 8 0 0 1");
  CHECK(menu::RtcwMatchPick::kept("", "9", "7").asks() == "team red 3 0 0 0 1");
}

TEST(one_who_joined_to_watch_is_not_asked_for_a_side_until_he_has_played) {
  gn::PictureBook art;
  shooters_edge::client::RtcwMatchWindow window(art, nullptr);
  window.read(page_file);
  shooters_edge::client::RtcwDemoView view;
  constexpr size_t kSide = 3;  // where a player's kept counts hold his side
  const auto opens_for = [&](int32_t side) {
    view.player.persistant[kSide] = side;
    window.follow(view, 0);
    return window.pages.sides_up();
  };
  view.watches = true;
  CHECK(!opens_for(hud::kRtcwWatchers));
  CHECK(!opens_for(hud::kRtcwAxis));
  CHECK(opens_for(hud::kRtcwWatchers));
  window.close();
  view.watches = false;
  CHECK(opens_for(hud::kRtcwWatchers));
}

TEST(a_side_kept_is_not_asked_for_again_and_escape_asks_for_nothing) {
  Match m;
  m.pages.open_sides(hud::kRtcwAxis);
  m.click(kEngineer);
  CHECK(m.shows("ui_mp/assets/weapon_mp40.tga"));
  m.click(kDone);
  CHECK(m.asked == std::vector<std::string>({R"(limbomessage "Axis" "engineer" "MP 40")"}));
  m.pages.open_sides(hud::kRtcwAxis);
  m.click(kAllies);
  m.pages.key(gn::kKeyyEscape, true);
  CHECK(!m.pages.up() && m.asked.size() == 1);
}

TEST(one_who_goes_to_watch_is_told_of_no_class) {
  Match m;
  m.pages.open_sides(hud::kRtcwAxis);
  m.click(kWatch);
  m.click(kDone);
  CHECK(m.asked == std::vector<std::string>({"cmd team s 0 4 0 0 1"}));
}

TEST(the_goals_are_read_with_their_pictures_and_only_those_there_are_have_a_button) {
  Match m;
  m.pages.open_sides(hud::kRtcwWatchers);
  bool film = false;
  for (const gn::MenuPiece& p : m.drawn())
    film = film || (p.kind == gn::MenuPieceKind::film && p.picture == "a.roq");
  CHECK(film);
  m.click(kGoal);
  CHECK(m.shows("goal.tga"));
  int buttons = 0;
  for (const gn::MenuPiece& p : m.drawn())
    if (p.picture.starts_with("ui_mp/assets/button")) ++buttons;
  CHECK(buttons == 1);
}

TEST(the_list_of_things_to_say_calls_out_the_class_and_goes) {
  Match m;
  m.pages.pick.play_as = menu::RtcwPlayAs::medic;
  CHECK(m.pages.open_messages(menu::kRtcwSayList) && !m.pages.sides_up());
  for (const bool down : {true, false}) m.pages.key('f', down);
  CHECK(!m.pages.up());
  CHECK(m.asked == std::vector<std::string>({"VoiceTeamChat IamMedic"}));
}

}  // namespace
