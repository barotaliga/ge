// games/shooters_edge/hud: the free set has every picture; hud_style picks a look and only its
// elements show; the classic bar's figures turn to the alarm sheet when low and the shield shows
// 666; the portrait follows the health bands, winces when hurt and takes a powerup's look; a gun
// picked up flashes for a second; every look lays out clean at a desktop and an upright phone;
// the classic set loads from a folder of PNGs by the pack's names and a missing one is named.
//
// ge:summary Tests Shooter's Edge's HUDs: looks, the classic bar's figures, portrait, flash, art
// ge:keywords test hud shooter looks hud_style classic modern compact free-art classic-art
// ge:keywords portrait flash low-figures shield layout-problems
// ge:skill ui testing
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "hud/layout.hpp"
#include "lab/png.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/crosshair.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/q1/hud/q1_hud_art.hpp"
#include "temp_dir.hpp"
#include "vfs/wad.hpp"

namespace se = shooters_edge::hud;
namespace gh = ge::hud;
namespace ui = ge::ui;

namespace {

// The HUD in the classic look (the status bar), as a classic game opens it.
se::Hud classic_hud() {
  se::Hud hud = se::make_hud();
  hud.look = "classic";
  return hud;
}

const se::HudArt& art() {
  static const se::HudArt kArt = [] {
    se::HudArt a = se::free_art();
    a.finish();
    return a;
  }();
  return kArt;
}

const gh::Content& content(se::Hud& hud, const char* id) {
  return hud.layout.content(hud.layout.find(id));
}

std::vector<gh::Placed> draw(se::Hud& hud, int w, int h) {
  const gh::Style st = se::hud_style();
  ui::DrawList dl;
  dl.begin(w, h);
  return hud.layout.draw(dl, hud.layout.frame(w, h, st), st);
}

se::Status armed() {
  se::Status s;
  s.t = 10;
  s.health = 64, s.armour = 87, s.armour_class = se::ArmourClass::medium;
  s.ammo = {34, 112, 23, 45};
  s.weapon = se::Weapon::rocket_launcher;
  s.owned = 0x7f;
  s.key_gold = true;
  s.power_s[3] = 12;
  s.frags = 3;
  return s;
}

// Every picture name of the classic set, as the pack names them.
std::vector<std::string> classic_names() {
  std::vector<std::string> names = {"sbar",        "ibar",      "disc",      "face_invis",
                                    "face_invul2", "face_inv2", "face_quad", "conchars",
                                    "sb_shells",   "sb_nails",  "sb_rocket", "sb_cells"};
  for (int k = 1; k <= 3; ++k) names.push_back("sb_armor" + std::to_string(k));
  for (int k = 1; k <= 5; ++k) {
    names.push_back("face" + std::to_string(k));
    names.push_back("face_p" + std::to_string(k));
  }
  for (const char* g :
       {"shotgun", "sshotgun", "nailgun", "snailgun", "rlaunch", "srlaunch", "lightng"}) {
    names.push_back(std::string("inv_") + g);
    names.push_back(std::string("inv2_") + g);
    for (int f = 1; f <= 5; ++f) names.push_back("inva" + std::to_string(f) + "_" + g);
  }
  for (const char* n : {"sb_key1", "sb_key2", "sb_invis", "sb_invuln", "sb_suit", "sb_quad"})
    names.emplace_back(n);
  for (int k = 1; k <= 4; ++k) names.push_back("sb_sigil" + std::to_string(k));
  for (const char* d : {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "minus"}) {
    names.push_back(std::string("num_") + d);
    names.push_back(std::string("anum_") + d);
  }
  return names;
}

}  // namespace

TEST(the_free_set_has_every_picture) {
  const se::HudArt& a = art();
  CHECK(a.density == 4);
  CHECK(a.bar.width == 320 * 4 && a.bar.height == 24 * 4);
  CHECK(a.gun[6].width == 48 * 4);  // the beam gun is the wide one
  for (const auto& band : a.face)
    for (const ui::Image& f : band) CHECK(f.width == 24 * 4);
  for (size_t k = 0; k < 11; ++k) {
    CHECK(a.sheet.glyph[k] == &a.digit[k]);
    CHECK(a.sheet.alt[k] == &a.digit_low[k]);
  }
  CHECK(!a.crosshair.empty() && !a.health.empty());
}

TEST(a_classic_game_opens_in_its_own_hud_and_the_shell_in_the_corners) {
  se::Hud hud = se::make_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  CHECK(hud.look == "modern");
  {
    ge::console::CvarLayer game(con.cvars(), "game:q1");
    se::add_game_look(con.cvars(), "Quake");
    CHECK(hud.look == "classic");
    CHECK(con.cvars().clashes().empty());
  }
  con.cvars().drop_layer("game:q1");
  CHECK(hud.look == "modern");
}

TEST(a_game_that_only_draws_its_own_hud_says_so_in_the_help) {
  se::Hud hud = se::make_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  ge::console::CvarLayer game(con.cvars(), "game:q2");
  se::add_game_look(con.cvars(), "Quake II", true);
  const ge::console::Cvar* look = con.cvars().find("hud_style");
  std::vector<ge::console::ValueEntry> values;
  CHECK(ge::console::parse_values(look->values, values));  // a table `help` can print
  CHECK(values.size() == 2 && values[1].meaning.find("nothing changes here") != std::string::npos);
  CHECK(ge::console::value_fits(*look, "compact"));  // kept for Quake, no complaint
}

TEST(hud_style_picks_a_look_and_only_its_elements_show) {
  se::Hud hud = se::make_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  se::fill_hud(hud, armed(), art());  // the shell's own look: the corners
  CHECK(!content(hud, "sbar").on && content(hud, "health").on && !content(hud, "ring_health").on);
  con.execute("hud_style classic");
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "sbar").on && !content(hud, "health").on && !content(hud, "ring_health").on);
  con.execute("hud_style compact");
  se::fill_hud(hud, armed(), art());
  CHECK(!content(hud, "sbar").on && !content(hud, "health").on && content(hud, "ring_health").on);
  con.execute("hud_style nonsense");  // a word it doesn't list is refused: compact stands
  se::fill_hud(hud, armed(), art());
  CHECK(!content(hud, "health").on && content(hud, "ring_health").on);
  con.cvars().set("hud_style", "nonsense", ge::console::Source::code);  // unknown: the shell's own
  se::fill_hud(hud, armed(), art());
  CHECK(!content(hud, "sbar").on && content(hud, "health").on);
  con.execute("hud_style arena");
  se::fill_hud(hud, armed(), art());
  CHECK(!content(hud, "sbar").on && content(hud, "arena_health").on && !content(hud, "health").on);
  con.execute("hud_style tactical");
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "tac_health_bar").on && content(hud, "tac_gun").on &&
        !content(hud, "arena_health").on);
  con.execute("hud_style minimal");
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "min_health").on && !content(hud, "frags").on && !content(hud, "guns").on);
}

// Under Quake II's own bar the HUD keeps only the chat lines on screen.
// A spectator following nobody shows no figures of his own (his strip takes the bar's place,
// client/scores.hpp): only the crosshair and the words stay.
TEST(a_free_spectator_shows_no_figures_of_his_own) {
  se::Hud hud = classic_hud();
  se::Status s = armed();
  s.free_spectator = true;
  se::fill_hud(hud, s, art());
  CHECK(!content(hud, "sbar").on && !content(hud, "sbar_health").on && !content(hud, "ibar").on);
  CHECK(content(hud, "crosshair").on);
  s.free_spectator = false;  // following a player: his figures again
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "sbar").on && content(hud, "sbar_health").on);
}

TEST(keep_overlays_only_leaves_the_chat_lines_and_overlays_on) {
  se::Hud hud = classic_hud();
  gh::Feed feed{4, -1, 1, 0.15};
  feed.push("Ranger: hello", ui::Color{1, 1, 1, 1}, 0);
  hud.chat = &feed;
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "sbar").on && content(hud, "chat").on);
  se::keep_overlays_only(hud);
  CHECK(!content(hud, "sbar").on && !content(hud, "crosshair").on && content(hud, "chat").on);
}

// hud_sbar between 0 and 1: the panels that see-through under the row (no column), the view the
// whole screen's height.
TEST(hud_sbar_half_draws_the_panels_see_through_and_lifts_nothing) {
  se::Hud hud = classic_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  con.execute("hud_sbar 0.5");
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "sbar").color.a == 0.5f && content(hud, "ibar").color.a == 0.5f);
  CHECK(content(hud, "ibar_guns").on && !content(hud, "sbar_column").on);
  draw(hud, 1280, 720);
  CHECK(se::status_lift(hud, 720) == 0.0f);  // the world shows through: nothing to stand over
  CHECK(se::status_bar_unit(hud) >= 1);      // the bar is still there for the score strip
  con.execute("hud_sbar 3");                 // held to its range
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "sbar").color.a == 1.0f);
}

// cl_sbar_fill: the strips beside a centred status bar tiled with the game's backtile, on in the
// classic picture by default (1), always at 2, never at 0; nothing without the picture or the bar.
TEST(sbar_fill_tiles_beside_the_bar_in_the_classic_picture) {
  se::Hud hud = classic_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  con.execute("hud_style classic");
  se::HudArt a = se::free_art();
  a.finish();
  se::fill_hud(hud, armed(), a);
  draw(hud, 1280, 720);
  const auto fills = [&] {
    ui::DrawList dl;
    dl.begin(1280, 720);
    return se::draw_bar_fill(dl, hud, a, 1280, 720);
  };
  hud.sbar_fill = 2;
  CHECK(!fills());  // no backtile picture: nothing to tile
  a.backtile = ui::make_image(64, 64, {0.3f, 0.3f, 0.3f, 1});
  CHECK(fills());
  hud.sbar_fill = 1;
  hud.classic_picture = false;
  CHECK(!fills());
  hud.classic_picture = true;
  CHECK(fills());
  hud.sbar_fill = 0;
  CHECK(!fills());
}

// The frag feed: off until asked for, so a death's line stays in the notify feed; on, the line is
// read into killer, weapon picture and victim and the caller is told to keep it out of the notify.
TEST(the_frag_feed_is_opt_in_and_reads_the_games_death_lines) {
  se::Hud hud = classic_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  hud.obituaries.add("obit_rl", "%1 rides %2's rocket%n");
  hud.obituaries.add("world_fall_1", "%1 cratered%n");
  const std::array<std::string, 3> names{"anna", "bo", "cy"}, teams{"red", "blue", "red"};
  se::set_roster(hud, names, teams, 0, true);
  CHECK(!se::told_frag(hud, "bo rides anna's rocket\n", 1));  // read, but the feed is hidden
  CHECK(!se::told_frag(hud, "anna picked up the rocket launcher\n", 1));
  se::Status s = armed();
  s.t = 2;
  se::fill_hud(hud, s, art());
  CHECK(!content(hud, "fragfeed").on && !content(hud, "team").on);  // the classic look untouched
  con.execute("hud_element fragfeed show 1");
  CHECK(se::told_frag(hud, "cy cratered\n", 2));
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "fragfeed").on);
  // A watcher's two lines: off with no words, on with them, each hidden by its own setting.
  CHECK(!content(hud, "watching").on && !content(hud, "teamscores").on);
  hud.watching = "watching anna, 3 frags", hud.teamscores = "red 3  blue 1";
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "watching").on && content(hud, "teamscores").on);
  CHECK(content(hud, "watching").cells.size() == 1);
  con.execute("hud_element watching show 0");
  const gh::Element& w = hud.layout[static_cast<size_t>(hud.layout.find("watching"))];
  CHECK(!w.place.show && content(hud, "teamscores").on);
  hud.watching.clear(), hud.teamscores.clear();
  const std::vector<gh::Cell>& cells = content(hud, "fragfeed").cells;
  CHECK(cells.size() == 5);
  CHECK(cells[0].text == "anna" && cells[1].image == &art().gun[5] && cells[2].text == "bo");
  CHECK(cells[3].text == "cy" && cells[3].breaks && cells[4].text == "FALL");
  const auto placed = draw(hud, 1280, 720);
  const gh::Element& e = hud.layout[static_cast<size_t>(hud.layout.find("fragfeed"))];
  CHECK(e.shown && e.drawn.x < 200 && e.drawn.y < 300);  // top left
  CHECK(e.under == hud.layout.find("notify"));           // kept under all the notify lines
  {  // kept under a recording's corner words for one draw, the player's place put back after
    const gh::Frame f = hud.layout.frame(1280, 720, se::hud_style());
    const gh::ElementPlace kept = se::feed_below(hud, f, 400);
    draw(hud, 1280, 720);
    CHECK(e.drawn.y >= 400);
    se::restore_feed(hud, kept);
    draw(hud, 1280, 720);
    CHECK(e.drawn.y < 300 && e.place.y == kept.y);
  }
  // The lines fade and the element goes; viewsize 120 and a game's own bar keep it.
  con.execute("viewsize 120");
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "fragfeed").on && !content(hud, "sbar").on);
  se::keep_overlays_only(hud);
  CHECK(content(hud, "fragfeed").on);
  s.t = 30;
  se::fill_hud(hud, s, art());
  CHECK(!content(hud, "fragfeed").on);
}

// The team overlay: the client's rows as a table at the bottom right, its lines flush right; on
// the left of the screen they are flush left.
TEST(the_team_overlay_is_opt_in_and_stands_bottom_right) {
  se::Hud hud = classic_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  hud.team_rows.resize(2);
  hud.team_rows[0].name = "anna", hud.team_rows[0].place = "quad", hud.team_rows[0].health = 108;
  hud.team_rows[0].armour = 79, hud.team_rows[0].weapons = "RLG", hud.team_rows[0].ammo = 9;
  hud.team_rows[1].name = "cy", hud.team_rows[1].health = 100;
  se::fill_hud(hud, armed(), art());
  CHECK(!se::team_overlay_on(hud) && !content(hud, "team").on);
  con.execute("hud_element team show 1");
  CHECK(se::team_overlay_on(hud));
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "team").on && content(hud, "team").cells.size() == 12);
  draw(hud, 1280, 720);
  const gh::Element& e = hud.layout[static_cast<size_t>(hud.layout.find("team"))];
  CHECK(e.shown && e.drawn.x + e.drawn.w > 1280 - 60 && e.drawn.y > 360);
  CHECK(e.spec.strip.align == 2);
  con.execute("hud_element team anchor bottom_left");
  se::fill_hud(hud, armed(), art());
  draw(hud, 1280, 720);
  CHECK(e.drawn.x < 60 && e.spec.strip.align == 0);
  hud.team_rows.clear();  // nobody to show: the element is off
  se::fill_hud(hud, armed(), art());
  CHECK(!content(hud, "team").on);
}

// Quake II's scr_chathud_x and _y place its chat lines by its 2D pixels, then the player's
// hud_chat_* place comes back for every other game.
TEST(quake_iis_chat_lines_sit_at_its_pixels_and_the_players_place_comes_back) {
  se::Hud hud = classic_hud();
  gh::Feed feed{4, -1, 1, 0.15};
  feed.push("Ranger: hello", ui::Color{1, 1, 1, 1}, 0);
  hud.chat = &feed;
  se::fill_hud(hud, armed(), art());
  se::keep_overlays_only(hud);
  const gh::Element& chat = hud.layout[static_cast<size_t>(hud.layout.find("chat"))];
  const gh::ElementPlace before = chat.place;
  const gh::Style st = se::hud_style();
  const gh::Frame f = hud.layout.frame(1280, 960, st);
  ui::DrawList dl;
  dl.begin(1280, 960);
  const gh::ElementPlace kept = se::place_chat_px(hud, f, 8, -64, 2);  // the defaults, scale 2
  hud.layout.draw(dl, f, st);
  CHECK_MSG(std::abs(chat.drawn.x - 16) < 0.5f, std::to_string(chat.drawn.x));
  CHECK_MSG(std::abs(chat.drawn.y + chat.drawn.h - (960 - 128)) < 0.5f,
            std::to_string(chat.drawn.y + chat.drawn.h));
  se::restore_chat(hud, kept);
  CHECK(chat.place.x == before.x && chat.place.y == before.y && chat.place.anchor == before.anchor);
  se::place_chat_px(hud, f, 8, 40, 1);  // 0 or more: the top that far down
  hud.layout.draw(dl, f, st);
  CHECK_MSG(std::abs(chat.drawn.y - 40) < 0.5f, std::to_string(chat.drawn.y));
}

TEST(hud_sbar_0_draws_the_classic_pieces_without_either_panel) {
  se::Hud hud = classic_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "sbar").color.a == 1.0f && content(hud, "ibar").color.a == 1.0f);
  con.execute("hud_sbar 0");
  se::fill_hud(hud, armed(), art());
  // The panels still lay out (their pieces hang from them) but draw nothing.
  CHECK(content(hud, "sbar").on && content(hud, "sbar").color.a == 0.0f);
  CHECK(content(hud, "ibar").on && content(hud, "ibar").color.a == 0.0f);
  CHECK(content(hud, "sbar_health").on && content(hud, "ibar_items").on);
  CHECK(content(hud, "sbar_health").color.a == 1.0f);
  // The guns and the counts leave the row for the column over its right end (hud_swap 1: left):
  // seven gun slots and four ammunition boxes with their counts.
  CHECK(!content(hud, "ibar_guns").on && !content(hud, "ibar_ammo").on);
  CHECK(content(hud, "sbar_column").on && !content(hud, "sbar_column_left").on);
  CHECK(content(hud, "sbar_column").cells.size() == 7 + 4);
  CHECK(content(hud, "sbar_column").cells[7].text == std::to_string(armed().ammo[0]));
  draw(hud, 1280, 720);
  const gh::Element& col = hud.layout[static_cast<size_t>(hud.layout.find("sbar_column"))];
  const gh::Element& inv = hud.layout[static_cast<size_t>(hud.layout.find("ibar"))];
  CHECK(col.drawn.x + col.drawn.w == inv.drawn.x + inv.drawn.w);  // on the row's right end
  CHECK(col.drawn.y + col.drawn.h == inv.drawn.y);
  con.execute("hud_swap 1");
  se::fill_hud(hud, armed(), art());
  CHECK(!content(hud, "sbar_column").on && content(hud, "sbar_column_left").on);
  con.execute("viewsize 110");  // no inventory: no column
  se::fill_hud(hud, armed(), art());
  CHECK(!content(hud, "sbar_column_left").on);
  con.execute("viewsize 100; hud_sbar 1");
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "ibar_guns").on && !content(hud, "sbar_column").on &&
        !content(hud, "sbar_column_left").on);
}

TEST(the_classic_bar_sits_flush_on_the_bottom_and_lifts_the_gun_only_while_drawn) {
  se::Hud hud = classic_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  se::fill_hud(hud, armed(), art());
  for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}, std::pair{844, 390}}) {
    const auto placed = draw(hud, w, h);
    const gh::Element& bar = hud.layout[static_cast<size_t>(hud.layout.find("sbar"))];
    CHECK(bar.drawn.y + bar.drawn.h == static_cast<float>(h));  // no row of the world below it
    const float lift = se::status_lift(hud, h);
    CHECK(lift > 0.05f && lift < 0.5f);
    // The score strip's size: the bar's own, a whole number of px a pixel.
    const float unit = se::status_bar_unit(hud);
    CHECK(unit >= 1 && unit == static_cast<float>(static_cast<int>(unit)));
  }
  con.execute("hud_sbar 0");
  se::fill_hud(hud, armed(), art());
  draw(hud, 1280, 720);
  CHECK(se::status_lift(hud, 720) == 0.0f);
  CHECK(se::status_bar_unit(hud) == 0.0f);
  con.execute("hud_sbar 1; hud_style arena");
  se::fill_hud(hud, armed(), art());
  draw(hud, 1280, 720);
  CHECK(se::status_lift(hud, 720) == 0.0f);
  CHECK(se::status_bar_unit(hud) == 0.0f);
}

TEST(hud_vitals_right_mirrors_every_look_but_the_classic_bars) {
  for (const char* look : {"classic", "modern", "arena", "tactical", "minimal"}) {
    se::Hud hud = classic_hud();
    ge::console::Console con;
    se::add_cvars(con, hud);
    con.execute("hud_style classic");  // as a classic game opens it
    con.execute(std::string("hud_style ") + look);
    se::fill_hud(hud, armed(), art());
    const auto before = draw(hud, 1280, 720);
    CHECK(hud.vitals == "left");
    con.execute("hud_vitals right");
    se::fill_hud(hud, armed(), art());
    const auto after = draw(hud, 1280, 720);
    CHECK(before.size() == after.size());
    const bool classic = std::string_view(look) == "classic";
    int moved = 0;
    for (size_t i = 0; i < before.size() && i < after.size(); ++i) {
      const auto& a = before[i].rect;
      const auto& b = after[i].rect;
      if (classic) {
        CHECK(a.x == b.x && a.y == b.y);
        continue;
      }
      // Each box mirrored about the screen's middle, its height kept.
      CHECK(std::abs((a.x + a.w / 2) + (b.x + b.w / 2) - 1280.0f) < 1.0f);
      CHECK(a.y == b.y);
      if (std::abs(a.x - b.x) > 1) ++moved;
    }
    if (!classic) CHECK(moved > 0);
  }
}

TEST(hud_guns_groups_the_guns_2_2_2_1_by_ammunition_or_in_one_row) {
  se::Hud hud = classic_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  con.execute("hud_style arena");
  se::fill_hud(hud, armed(), art());
  // arena's own: each line led by its ammunition's count and icon, then its guns.
  const auto& cells = content(hud, "arena_guns").cells;
  CHECK(cells.size() == 4 * 2 + 7);
  CHECK(cells[0].text == "34" && cells[1].image == &art().ammo[0]);
  CHECK(cells[2].image == &art().gun[0] && cells[3].image == &art().gun[1]);
  CHECK(cells[4].breaks && cells[4].text == "112");
  CHECK(cells[12].breaks && cells[14].image == &art().gun[6] && cells.size() == 15);
  CHECK(!content(hud, "arena_stock").on);
  con.execute("hud_guns pairs");
  se::fill_hud(hud, armed(), art());
  const auto& pairs = content(hud, "arena_guns").cells;
  CHECK(pairs.size() == 7 && pairs[2].breaks && pairs[4].breaks && pairs[6].breaks);
  CHECK(!pairs[1].breaks && !pairs[3].breaks && !pairs[5].breaks);
  CHECK(content(hud, "arena_stock").on);
  con.execute("hud_guns row");
  se::fill_hud(hud, armed(), art());
  CHECK(content(hud, "arena_guns").cells.size() == 7);
}

TEST(hud_guns_all_and_hud_ammo_all_0_keep_only_what_is_held) {
  se::Hud hud = classic_hud();
  ge::console::Console con;
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  con.execute("hud_style arena; hud_guns pairs");
  se::Status s = armed();
  s.owned = 0x01 | 0x20;  // the shotgun and the rocket launcher
  se::fill_hud(hud, s, art());
  const auto& all = content(hud, "arena_guns").cells;
  CHECK(all[1].show && all[1].alpha < 1.0f);  // not held: dim
  CHECK(content(hud, "arena_stock").cells.size() == 8);
  con.execute("hud_guns_all 0; hud_ammo_all 0");
  se::fill_hud(hud, s, art());
  const auto& held = content(hud, "arena_guns").cells;
  CHECK(held[0].show && !held[1].show && held[5].show);
  CHECK(content(hud, "arena_stock").cells.size() == 2);  // the rockets in hand alone
}

TEST(every_look_shows_the_armours_type) {
  for (const char* look : {"classic", "modern", "arena", "tactical", "minimal"}) {
    se::Hud hud = classic_hud();
    ge::console::Console con;
    se::add_cvars(con, hud);
    con.execute("hud_style classic");  // as a classic game opens it
    con.execute(std::string("hud_style ") + look);
    se::fill_hud(hud, armed(), art());
    bool shown = false;
    for (size_t i = 0; i < hud.layout.size(); ++i) {
      const gh::Content& c = hud.layout[i].content;
      if (c.on && c.image == &art().armour[1]) shown = true;
    }
    CHECK(shown);
  }
}

TEST(the_classic_figures_turn_to_the_alarm_sheet_when_low_and_the_shield_shows_666) {
  se::Hud hud = classic_hud();
  se::Status s = armed();
  se::fill_hud(hud, s, art());
  CHECK(!content(hud, "sbar_health").alt && !content(hud, "sbar_ammo").alt);
  s.health = 25, s.armour = 10, s.ammo[2] = 10;
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "sbar_health").alt && content(hud, "sbar_armor").alt);
  CHECK(content(hud, "sbar_ammo").alt);
  s.power_s[1] = 20;  // the shield
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "sbar_armor").value == "666" && content(hud, "sbar_armor").alt);
  CHECK(content(hud, "sbar_armor_icon").image == &art().armour_shield);
}

TEST(the_portrait_follows_the_health_bands_winces_and_takes_a_powerups_look) {
  se::Hud hud = classic_hud();
  se::Status s = armed();
  s.power_s = {};
  s.health = 100;
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "sbar_face").image == &art().face[4][0]);
  s.health = 19;
  s.hurt_at = s.t - 0.1;
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "sbar_face").image == &art().face[0][1]);
  s.power_s[0] = 5;  // the cloak
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "sbar_face").image == &art().face_cloak);
}

TEST(a_gun_picked_up_flashes_for_a_second) {
  se::Hud hud = classic_hud();
  se::Status s = armed();
  s.picked_at[2] = s.t - 0.25;
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "ibar_guns").cells[2].image == &art().gun_flash[2][2]);
  CHECK(content(hud, "ibar_guns").cells[5].image == &art().gun_lit[5]);  // the one in hand
  s.picked_at[2] = s.t - 1.5;
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "ibar_guns").cells[2].image == &art().gun[2]);
}

TEST(every_look_lays_out_on_the_screen_at_a_desktop_and_an_upright_phone) {
  for (const char* look : {"classic", "modern", "compact", "arena", "tactical", "minimal"}) {
    se::Hud hud = classic_hud();
    ge::console::Console con;
    se::add_cvars(con, hud);
    con.execute("hud_style classic");  // as a classic game opens it
    con.execute(std::string("hud_style ") + look);
    se::fill_hud(hud, armed(), art());
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{390, 844}}) {
      const auto placed = draw(hud, w, h);
      CHECK(!placed.empty());
      const gh::Frame f = hud.layout.frame(w, h, se::hud_style());
      for (const gh::Placed& p : placed) CHECK(gh::layout_problems(f, {p}).empty());
    }
  }
}

TEST(no_look_draws_a_count_over_the_picture_beside_it_in_a_packs_wide_letters) {
  // A glyph sheet's letters are as wide as they are high, twice a charset's: three figures of
  // them are the widest count.
  se::HudArt wide = se::free_art();
  wide.glyphs = ui::make_image(128, 128, {1, 1, 1, 1});
  wide.digits_at = 18;
  wide.finish();
  // The figures' sheet holds them alone: nothing over a figure to bleed into it.
  CHECK(wide.figures.rgba[3] == 0);
  CHECK(wide.figures.rgba[(size_t{8} * 128 + 2 * 8) * 4 + 3] == 255);
  se::Status s = armed();
  s.ammo = {100, 200, 100, 999};
  for (const se::HudArt* set : {&art(), static_cast<const se::HudArt*>(&wide)})
    for (const char* look : {"modern", "arena", "tactical", "compact"})
      for (const char* guns : {"look", "ammo"}) {
        se::Hud hud = se::make_hud();
        ge::console::Console con;
        se::add_cvars(con, hud);
        con.execute(std::string("hud_style ") + look + "; hud_guns " + guns);
        se::fill_hud(hud, s, *set);
        int counts = 0;
        for (size_t i = 0; i < hud.layout.size(); ++i) {
          const gh::Content& c = hud.layout[i].content;
          if (!c.on || c.face != &set->count_face) continue;
          for (const gh::Cell& cell : c.cells) {
            if (cell.text != "100" && cell.text != "200" && cell.text != "999") continue;
            ++counts;
            CHECK(gh::text_width(*c.face, hud.layout[i].spec.strip.text_size, cell.text) <= cell.w);
          }
        }
        CHECK(std::string_view(guns) != "ammo" || counts == 4);
        // Everything stays on the screen with the wider counts.
        const gh::Style st = se::hud_style(*set);
        for (const auto& [w, h] :
             {std::pair{1280, 720}, std::pair{390, 844}, std::pair{480, 270}}) {
          ui::DrawList dl;
          dl.begin(w, h);
          const gh::Frame f = hud.layout.frame(w, h, st);
          for (const gh::Placed& p : hud.layout.draw(dl, f, st))
            CHECK_MSG(gh::layout_problems(f, {p}).empty(),
                      std::string(look) + " " + std::to_string(w));
        }
      }
}

TEST(the_modern_looks_big_figures_are_the_packs_own_numbers) {
  se::HudArt pack = se::free_art();
  pack.glyphs = ui::make_image(128, 128, {1, 1, 1, 1});
  pack.finish();
  se::Hud hud = se::make_hud();
  se::Status s = armed();
  s.health = 20;
  se::fill_hud(hud, s, pack);
  const auto& health = hud.layout[static_cast<size_t>(hud.layout.find("health"))];
  CHECK(health.spec.kind == gh::Kind::digits && health.content.sheet == &pack.sheet);
  CHECK(health.content.value == "20" && health.content.alt);  // low: the alarm numbers
  se::fill_hud(hud, s, art());                                // the free set's again
  CHECK(health.spec.kind == gh::Kind::big);
}

TEST(the_classic_set_loads_by_the_packs_names_and_a_missing_one_is_named) {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "ge_se_hud_classic_art_test";
  ge::test::clear_dir(dir);
  std::filesystem::create_directories(dir);
  ge::lab::Picture tiny;
  tiny.width = 24, tiny.height = 24;
  tiny.rgba.assign(size_t{24} * 24 * 4, 200);
  const std::vector<std::string> names = classic_names();
  for (const std::string& n : names) {
    ge::lab::Picture p = tiny;
    if (n == "conchars") {
      p.width = p.height = 128;
      p.rgba.assign(size_t{128} * 128 * 4, 255);
    }
    CHECK(ge::lab::write_png((dir / (n + ".png")).string(), p));
  }
  se::HudArt a;
  std::string error;
  CHECK(se::classic_art(dir, &a, &error));
  CHECK(a.density == 1 && a.digits_at == 18);
  CHECK(a.crosshair.width == 8 && a.crosshair.height == 8);  // the sheet's '+' cell
  CHECK(a.count_face.sheet == &a.figures);
  std::filesystem::remove(dir / "face_p3.png");
  CHECK(!se::classic_art(dir, &a, &error));
  CHECK(error.find("face_p3") != std::string::npos);
  ge::test::clear_dir(dir);
}

TEST(the_classic_set_reads_straight_from_the_packs_wad_in_the_palettes_colours) {
  // A palette whose index k is (k, 255 - k, 7), a wad of every picture (index 255 see-through,
  // index 0 in the glyph sheet), and a find over the two files.
  std::vector<uint8_t> palette(768);
  for (size_t k = 0; k < 256; ++k) {
    palette[k * 3] = static_cast<uint8_t>(k);
    palette[k * 3 + 1] = static_cast<uint8_t>(255 - k);
    palette[k * 3 + 2] = 7;
  }
  std::vector<ge::vfs::WadLump> lumps;
  for (const std::string& n : classic_names()) {
    ge::vfs::IndexedPicture p;
    if (n == "conchars") {
      ge::vfs::WadLump raw{.name = n, .type = ge::vfs::kRawLump, .bytes = {}};
      raw.bytes.assign(size_t{128} * 128, 0);
      raw.bytes[size_t{43} / 16 * 8 * 128 + size_t{43} % 16 * 8] = 9;  // the '+' cell's first pixel
      lumps.push_back(std::move(raw));
      continue;
    }
    p.width = n == "sbar" || n == "ibar" ? 320 : 24;
    p.height = 24;
    p.indices.assign(static_cast<size_t>(p.width) * 24, 40);
    p.indices[1] = 255;
    lumps.push_back({.name = n, .type = ge::vfs::kPictureLump, .bytes = ge::vfs::write_picture(p)});
  }
  std::vector<uint8_t> wad;
  std::string error;
  CHECK(ge::vfs::write_wad(lumps, &wad, &error));
  bool has_wad = true;
  const se::FileFind find = [&](std::string_view path, std::vector<uint8_t>&) {
    if (path == "gfx/palette.lmp") return std::span<const uint8_t>(palette);
    if (path == "gfx.wad" && has_wad) return std::span<const uint8_t>(wad);
    return std::span<const uint8_t>();
  };
  se::HudArt a;
  CHECK(se::classic_art_from_packs(find, &a, &error));
  CHECK(a.bar.width == 320 && a.bar.height == 24);
  CHECK(a.bar.rgba[0] == 40 && a.bar.rgba[1] == 215 && a.bar.rgba[2] == 7 && a.bar.rgba[3] == 255);
  CHECK(a.bar.rgba[7] == 0);                              // index 255 see-through
  CHECK(a.glyphs.width == 128 && a.glyphs.rgba[3] == 0);  // index 0 see-through in the sheet
  CHECK(a.crosshair.rgba[0] == 9 && a.crosshair.rgba[3] == 255);
  CHECK(a.count_face.sheet == &a.figures);

  // Enhanced: the bar and the glyph sheet from the upgrade at four times the pixels, the rest the
  // pack's scaled up nearest to the same density, every picture the same size in art pixels.
  {
    const se::PictureUpgrade upgrade = [](std::string_view name, int w, int h, ge::ui::Image* out) {
      if (name != "sbar" && name != "conchars") return uint32_t{0};
      *out = ge::ui::make_image(w * 4, h * 4, {0.5f, 0.5f, 0.5f, 1});
      return uint32_t{4};
    };
    se::HudArt big;
    CHECK_MSG(se::classic_art_from_packs(find, &big, &error, upgrade), error);
    CHECK(big.density == 4 && big.sheet.density == 4);
    CHECK(big.bar.width == 1280 && big.bar.rgba[0] == 128);                     // the upgrade's
    CHECK(big.inventory_bar.width == 1280 && big.inventory_bar.rgba[0] == 40);  // the pack's, x4
    CHECK(big.glyphs.width == 512 && big.crosshair.width == 32);
    CHECK(big.digit[0].width == 96 && big.count_face.sheet == &big.figures);
  }

  // The letters and the numbers alone drawn large (a hub's page): each at its own density, the
  // rest as the pack has it, and the crosshair, cut from the letters, at theirs.
  {
    const se::PictureUpgrade upgrade = [](std::string_view name, int w, int h, ge::ui::Image* out) {
      if (name != "conchars" && name.find("num_") == std::string_view::npos) return uint32_t{0};
      *out = ge::ui::make_image(w * 4, h * 4, {0.5f, 0.5f, 0.5f, 1});
      return uint32_t{4};
    };
    se::HudArt sharp;
    CHECK_MSG(se::classic_art_from_packs(find, &sharp, &error, upgrade), error);
    CHECK(sharp.density == 1 && sharp.bar.width == 320);
    CHECK(sharp.glyphs.width == 512 && sharp.glyphs.rgba[0] == 128);
    CHECK(sharp.crosshair.width == 32 && sharp.crosshair_density == 4);
    CHECK(sharp.digit[0].width == 96 && sharp.sheet.density == 4);
  }

  // hud_art: auto and classic draw the packs' set, free the game's own; a pack with no set
  // leaves the free art whatever is asked.
  se::HudArt free = se::free_art();
  CHECK(&se::pick_art("auto", a, free) == &a);
  CHECK(&se::pick_art("classic", a, free) == &a);
  CHECK(&se::pick_art("free", a, free) == &free);
  const se::HudArt none;
  CHECK(&se::pick_art("auto", none, free) == &free);
  CHECK(&se::pick_art("classic", none, free) == &free);

  // A missing picture is named; no archive is said.
  lumps.erase(lumps.begin() + 2);
  CHECK(ge::vfs::write_wad(lumps, &wad, &error));
  CHECK(!se::classic_art_from_packs(find, &a, &error));
  CHECK(error.find("`disc`") != std::string::npos);
  has_wad = false;
  CHECK(!se::classic_art_from_packs(find, &a, &error));
  CHECK(error.find("gfx.wad") != std::string::npos);
}

TEST(viewsize_drops_the_inventory_bar_at_110_and_every_bar_at_120) {
  ge::console::Console con;
  se::Hud hud = classic_hud();
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  CHECK(hud.viewsize == 100);
  se::Status s = armed();
  s.board = {{.frags = 3, .me = true}};
  const auto on = [&](const char* id) { return content(hud, id).on; };
  se::fill_hud(hud, s, art());
  CHECK(on("sbar") && on("sbar_face") && on("ibar") && on("ibar_guns") && on("ibar_frags"));
  con.execute("viewsize 110");
  se::fill_hud(hud, s, art());
  CHECK(on("sbar") && on("sbar_face") && on("sbar_ammo"));
  CHECK(!on("ibar") && !on("ibar_ammo") && !on("ibar_guns") && !on("ibar_items") &&
        !on("ibar_runes") && !on("ibar_frags"));
  con.execute("viewsize 120");
  se::fill_hud(hud, s, art());
  CHECK(!on("sbar") && !on("sbar_face") && !on("sbar_health") && !on("ibar"));
  CHECK(on("crosshair"));
  con.execute("hud_style modern");
  se::fill_hud(hud, s, art());
  CHECK(!on("health") && !on("ammo") && !on("guns") && on("crosshair"));
  con.execute("viewsize 30");  // clamped to 100: every bar back
  se::fill_hud(hud, s, art());
  CHECK(hud.viewsize == 100 && on("health") && on("guns"));
}

TEST(the_crosshair_cvars_pick_its_mark_colour_size_and_opacity) {
  ge::console::Console con;
  se::Hud hud = classic_hud();
  se::add_cvars(con, hud);
  con.execute("hud_style classic");  // as a classic game opens it
  se::fill_hud(hud, armed(), art());
  const gh::Content& c = content(hud, "crosshair");
  CHECK(c.on && c.image == &art().crosshair);  // the set's own, untinted, by default
  CHECK(c.color.r == 1 && c.color.g == 1 && c.color.b == 1 && c.color.a == 1);
  CHECK(c.density == art().density);
  con.execute("r_crosshair 4; crosshair_color \"255 0 51\"; crosshair_size 2; crosshair_alpha 0.5");
  se::fill_hud(hud, armed(), art());
  CHECK(c.on && se::styled_crosshair(c));  // placed by the layout, drawn as the style
  CHECK(c.color.r == 1 && c.color.g == 0 && std::fabs(c.color.b - 0.2f) < 1e-6f);
  ge::ui::DrawList dl;
  se::draw_placed_crosshair(dl, hud.crosshair, c.color, {639, 359, 2, 2}, 1280, 720);
  CHECK(dl.size() > 0);
  con.execute("crosshair 0");  // no crosshair is none, whatever the style
  se::fill_hud(hud, armed(), art());
  CHECK(!c.on);
  con.execute("crosshair 1; r_crosshair 0; crosshair_size 2");
  se::fill_hud(hud, armed(), art());
  CHECK(c.on && c.image == &art().crosshair && c.color.a == 0.5f);
  // One number: a colour of the set's palette (the classic set's), else a grey (the free set's).
  se::HudArt pal = art();
  pal.palette.assign(768, 0);
  pal.palette[size_t{12} * 3] = 255;
  con.execute("crosshair 1; crosshair_color 12");
  se::fill_hud(hud, armed(), pal);
  const gh::Content& red = content(hud, "crosshair");
  CHECK(red.on && red.color.r == 1 && red.color.g == 0 && red.color.b == 0);
}

namespace {

// The pictures of a classic set with one mission pack's own pictures too (`pack`: "armagon",
// "eternity" or none), less the one named `without`.
std::vector<std::string> pack_names(std::string_view pack, std::string_view without = {}) {
  std::vector<std::string> names = classic_names();
  if (pack == "armagon") {
    for (const char* g : {"laser", "mjolnir", "gren_prox", "prox_gren", "prox"}) {
      names.push_back(std::string("inv_") + g);
      names.push_back(std::string("inv2_") + g);
      for (int f = 1; f <= 5; ++f) names.push_back("inva" + std::to_string(f) + "_" + g);
    }
    names.insert(names.end(), {"sb_wsuit", "sb_eshld"});
  }
  if (pack == "eternity")
    names.insert(names.end(), {"r_invbar1", "r_invbar2", "r_teambord", "r_lava", "r_superlava",
                               "r_gren", "r_multirock", "r_plasma", "r_ammolava", "r_ammomulti",
                               "r_ammoplasma", "r_shield1", "r_agrav1"});
  std::erase(names, std::string(without));
  return names;
}

// A picture of the size the packs' is, a solid colour of its own (its place among every name a
// pack set may hold).
ui::Image pack_picture(std::string_view name) {
  static const std::vector<std::string> every = [] {
    std::vector<std::string> all = pack_names("armagon");
    for (const std::string& n : pack_names("eternity"))
      if (std::find(all.begin(), all.end(), n) == all.end()) all.push_back(n);
    return all;
  }();
  const auto at = std::find(every.begin(), every.end(), name) - every.begin();
  const int w = name == "conchars"                                                 ? 128
                : name == "sbar" || name == "ibar" || name.starts_with("r_invbar") ? 320
                : name.ends_with("lightng") || name == "r_plasma"                  ? 48
                                                                                   : 24;
  const int h = name == "conchars" ? 128 : 24;
  return ui::make_image(
      w, h, {static_cast<float>(name.size()) / 16, static_cast<float>(at) / 255, 0.5f, 1});
}

// Whether `img` is the pack's picture `name`.
bool is_picture(const ui::Image* img, std::string_view name) {
  const ui::Image want = pack_picture(name);
  return img != nullptr && img->width == want.width && img->height == want.height &&
         img->rgba == want.rgba;
}

// A classic set read from `names` (pack_names).
se::HudArt set_of(const std::vector<std::string>& names) {
  const se::PictureFind find = [names](std::string_view name, ui::Image* out) {
    if (std::find(names.begin(), names.end(), name) == names.end()) return false;
    *out = pack_picture(name);
    return true;
  };
  se::HudArt a;
  std::string error;
  CHECK_MSG(se::classic_art(find, "the test's pictures", &a, &error), error);
  a.palette.assign(768, 0);
  for (size_t k = 0; k < 768; ++k) a.palette[k] = static_cast<uint8_t>(k / 3);  // grey by index
  a.finish();
  return a;
}

se::HudArt pack_set(std::string_view pack) { return set_of(pack_names(pack)); }

// The guns the inventory bar shows for a word with Scourge of Armagon's laser cannon in it.
size_t guns_drawn(const se::HudArt& a) {
  se::Hud hud = classic_hud();
  se::Status s = armed();
  s.items = 0x7fu | 1u << 23;
  s.in_hand = 1u << 23;
  se::fill_hud(hud, s, a);
  return content(hud, "ibar_guns").cells.size();
}

}  // namespace

TEST(a_mission_packs_set_loads_only_whole) {
  CHECK(guns_drawn(pack_set("")) == 7);
  CHECK(guns_drawn(pack_set("armagon")) == 9);
  CHECK(guns_drawn(set_of(pack_names("armagon", "sb_eshld"))) == 7);  // one missing: the base bar
}

TEST(scourge_of_armagon_draws_its_guns_items_and_keys_off_the_items_word) {
  const se::HudArt a = pack_set("armagon");
  se::Hud hud = classic_hud();
  se::Status s = armed();
  s.t = 50;
  // Every base gun, the laser cannon (bit 23) in hand, Mjolnir (7), the launcher (4) with the
  // proximity gun (16), the wetsuit (bit 24), the silver key.
  s.items = 0x7fu | 1u << 23 | 1u << 7 | 1u << 16 | 1u << 24 | 1u << 17;
  s.in_hand = 1u << 23;
  s.weapon = se::Weapon::melee;
  s.key_silver = true, s.key_gold = false;
  se::fill_hud(hud, s, a);  // the first word: every bit rose now, every gun flashing
  s.t = 52;
  se::fill_hud(hud, s, a);
  const auto& gun = [&](size_t k) { return content(hud, "ibar_guns").cells[k]; };
  CHECK(content(hud, "ibar_guns").cells.size() == 9);
  CHECK(gun(7).show && is_picture(gun(7).image, "inv2_laser"));   // the laser cannon in hand
  CHECK(gun(8).show && is_picture(gun(8).image, "inv_mjolnir"));  // Mjolnir
  CHECK(is_picture(gun(4).image, "inv_prox_gren"));  // the launcher and the prox gun, neither out
  s.in_hand = 1u << 16;
  se::fill_hud(hud, s, a);
  CHECK(is_picture(gun(4).image, "inv2_prox_gren"));  // the prox gun out over the launcher
  s.in_hand = 16;
  se::fill_hud(hud, s, a);
  CHECK(is_picture(gun(4).image, "inv2_gren_prox"));  // the launcher out over the prox gun
  const auto& items = content(hud, "ibar_items").cells;
  CHECK(items.size() == 8 && items[6].show && !items[7].show);  // the wetsuit, no shields
  CHECK(!items[0].show);                                        // the keys left the inventory bar
  const gh::Content& keys = content(hud, "sbar_keys");
  CHECK(keys.on && keys.cells.size() == 2 && keys.cells[0].show && !keys.cells[1].show);
  CHECK(!content(hud, "sbar_team").on);
  // A pickup flashes off its bit's rise: Mjolnir's taken away and picked up again.
  s.items &= ~(1u << 7);
  se::fill_hud(hud, s, a);
  s.items |= 1u << 7;
  s.t = 52.25;
  se::fill_hud(hud, s, a);
  s.t = 52.5;
  se::fill_hud(hud, s, a);
  CHECK(is_picture(gun(8).image, "inva3_mjolnir"));
  // The ammunition's icon by the word: shells 256, nails 512, rockets 1024, cells 2048.
  for (size_t k = 0; k < se::kAmmoKinds; ++k) {
    s.items = 1u << 7 | 256u << k;
    se::fill_hud(hud, s, a);
    CHECK(content(hud, "sbar_ammo_icon").image == &a.ammo[k]);
  }
}

TEST(dissolution_of_eternity_draws_its_guns_bars_ammo_items_and_team_border) {
  const se::HudArt a = pack_set("eternity");
  se::Hud hud = classic_hud();
  se::Status s = armed();
  s.t = 50;
  // The base guns, the lava nailgun (4096) in hand, armour 2 (bit 24), lava nails (bit 26) and no
  // base ammunition bit, the power shield (bit 29).
  s.items = 0x7fu | 4096u | 1u << 24 | 1u << 26 | 1u << 29;
  s.in_hand = 4096;
  s.weapon = se::Weapon::melee;
  s.armour_class = se::ArmourClass::none;
  s.current_ammo = 7;
  se::fill_hud(hud, s, a);
  CHECK(is_picture(content(hud, "ibar").image, "r_invbar1"));
  CHECK(content(hud, "ibar_guns").cells.size() == 7);
  CHECK(is_picture(content(hud, "ibar_guns").cells[2].image, "r_lava"));
  CHECK(content(hud, "sbar_armor_icon").image == &a.armour[1]);
  CHECK(is_picture(content(hud, "sbar_ammo_icon").image, "r_ammolava"));
  CHECK(content(hud, "sbar_ammo").value == "7" && content(hud, "sbar_ammo").alt);
  const auto& items = content(hud, "ibar_items").cells;
  CHECK(items.size() == 8 && items[6].show && !items[7].show);
  CHECK(is_picture(items[6].image, "r_shield1"));
  CHECK(!content(hud, "sbar_keys").on && !content(hud, "sbar_team").on);
  // A base gun in hand: the other bar, the base slot's own picture.
  s.in_hand = 2;
  s.weapon = se::Weapon::double_shotgun;
  se::fill_hud(hud, s, a);
  CHECK(is_picture(content(hud, "ibar").image, "r_invbar2"));
  CHECK(!is_picture(content(hud, "ibar_guns").cells[2].image, "r_lava"));
  // Capture the flag: the border in the portrait's place, the colours and the frags on it.
  s.multiplayer = true, s.teamplay = 4, s.shirt = 4, s.pants = 12, s.frags = 17;
  se::fill_hud(hud, s, a);
  CHECK(content(hud, "sbar_team").on && !content(hud, "sbar_face").on);
  const gh::Content& f = content(hud, "sbar_team_frags");
  CHECK(f.on && f.cells.size() == 1 && f.cells[0].text == "17");
  CHECK(f.face == &a.plain_face);
  CHECK(std::fabs(f.cells[0].plate.r - 72.0f / 255) < 1e-6f);  // palette 16 x 4 + 8
  CHECK(std::fabs(f.cells[0].plate_low.r - 200.0f / 255) < 1e-6f);
  s.teamplay = 1;
  se::fill_hud(hud, s, a);
  CHECK(!content(hud, "sbar_team").on && content(hud, "sbar_face").on);
}

TEST(the_base_game_flashes_a_gun_off_its_bits_rise_and_ignores_a_packs_bits) {
  se::Hud hud = classic_hud();
  se::Status s = armed();
  s.items = 0x7fu;
  s.in_hand = 32;
  se::fill_hud(hud, s, art());
  s.t += 2;
  s.items = 0x7fu | 1u << 23;  // a pack's bit with the base pictures: nothing new drawn
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "ibar_guns").cells.size() == 7);
  CHECK(content(hud, "ibar_guns").cells[2].image == &art().gun[2]);
  s.items &= ~4u;
  se::fill_hud(hud, s, art());
  s.items |= 4u;
  se::fill_hud(hud, s, art());
  CHECK(content(hud, "ibar_guns").cells[2].image == &art().gun_flash[2][0]);
  CHECK(content(hud, "ibar_items").cells.size() == 6);
}
