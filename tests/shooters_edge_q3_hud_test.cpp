// Tests: Quake III Arena's HUD as a list (games/shooters_edge/games/q3/hud/q3_hud.cpp): the bar's
// three numbers with their colours and figures, the number field's clamp and place, the corners'
// rows, the weapon bar and its fade, the crosshair's swell and tint, the centred message's lines,
// the warm-up, text as letters with colour marks and a shadow, and what the switches turn off.
//
// ge:summary Tests: Quake III Arena's HUD layout: bar, corners, weapon bar, messages, letters
// ge:keywords test q3 hud q3_hud_layout number-field weapon-bar crosshair centre-print colour-marks
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_hud_test.cpp
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/hud/q3_hud.hpp"

namespace {

namespace hud = shooters_edge::hud;
using Op = hud::Q3HudOp;
using Kind = hud::Q3HudOp::Kind;

std::vector<Op> lay(const hud::Q3HudInput& in) {
  std::vector<Op> ops;
  hud::q3_hud_layout(in, ops);
  return ops;
}

// A player alive in a free for all with a machine gun, nothing else on the screen.
hud::Q3HudInput plain() {
  hud::Q3HudInput in;
  in.time = 10000;
  in.health = 100;
  in.weapon = 2;
  in.weapon_bits = (1 << 1) | (1 << 2);
  in.ammo[1] = -1;
  in.ammo[2] = 50;
  in.weapon_icon[1] = "icons/iconw_gauntlet";
  in.weapon_icon[2] = "icons/iconw_machinegun";
  in.weapon_name[2] = "Machinegun";
  in.ammo_model[2] = "models/powerups/ammo/machinegunam.md3";
  in.faces.push_back(
      {"^1Sarge", "models/players/sarge/head.md3", "models/players/sarge/icon_default", true});
  in.on.crosshair = 0;
  return in;
}

// The first op of `kind` drawing `what`; one that is not there reads as a blank far off the
// field, so a check of its place fails without a null to step through.
const Op* find_or_null(const std::vector<Op>& ops, Kind kind, std::string_view what) {
  for (const Op& op : ops)
    if (op.kind == kind && (kind == Kind::text ? op.text == what : op.name == what)) return &op;
  return nullptr;
}
bool has(const std::vector<Op>& ops, Kind kind, std::string_view what) {
  return find_or_null(ops, kind, what) != nullptr;
}
const Op* find(const std::vector<Op>& ops, Kind kind, std::string_view what) {
  static const Op blank = [] {
    Op o;
    o.x = o.y = -1e9F;
    o.tint = {-1, -1, -1, -1};
    return o;
  }();
  const Op* found = find_or_null(ops, kind, what);
  return found != nullptr ? found : &blank;
}

int count(const std::vector<Op>& ops, std::string_view name) {
  int n = 0;
  for (const Op& op : ops) n += op.name == name;
  return n;
}

TEST(the_bar_writes_ammunition_health_and_the_head_and_no_armour_at_none) {
  const auto ops = lay(plain());
  // 50 in three cells from x 0: two digits pushed right, amber.
  const Op* five = find(ops, Kind::picture, "gfx/2d/numbers/five_32b");
  CHECK(five->x == 34 && five->y == 432 && five->w == 32 && five->h == 48);
  CHECK(five->tint == (hud::Q3Tint{1, 0.69F, 0, 1}));
  // 100 at 185, amber at exactly 100.
  const Op* one = find(ops, Kind::picture, "gfx/2d/numbers/one_32b");
  CHECK(one->x == 187 && one->tint.g == 0.69F);
  const Op* box = find(ops, Kind::figure, "models/powerups/ammo/machinegunam.md3");
  CHECK(box->x == 100 && box->y == 432 && box->w == 48 && box->away == 70);
  CHECK(box->fallback == "icons/iconw_machinegun");
  const Op* head = find(ops, Kind::figure, "models/players/sarge/head.md3");
  CHECK(head->x == 285 && head->y == 420 && head->w == 60 && head->yaw == 180);
  CHECK(!has(ops, Kind::figure, "models/powerups/armor/armor_yel.md3"));
}

TEST(health_is_white_above_100_flashes_at_25_and_armour_shows_when_worn) {
  auto in = plain();
  in.health = 125;
  in.armour = 50;
  auto ops = lay(in);
  CHECK(find(ops, Kind::picture, "gfx/2d/numbers/one_32b")->tint == hud::Q3Tint{});
  CHECK(find(ops, Kind::picture, "gfx/2d/numbers/five_32b")->tint.g == 0.69F);  // amber always
  const Op* armour = find(ops, Kind::figure, "models/powerups/armor/armor_yel.md3");
  CHECK(armour->x == 470 && armour->away == 90 && armour->lift == -10);
  in.health = 20;
  in.time = 0x100;  // the odd beat: red
  ops = lay(in);
  CHECK(find(ops, Kind::picture, "gfx/2d/numbers/two_32b")->tint.g == 0.2F);
  in.time = 0x200;
  ops = lay(in);
  CHECK(find(ops, Kind::picture, "gfx/2d/numbers/two_32b")->tint.g == 0.69F);
}

TEST(a_number_too_big_for_its_cells_shows_the_most_they_hold_and_firing_greys_the_ammunition) {
  auto in = plain();
  in.ammo[2] = 1234;
  in.firing = true;
  const auto ops = lay(in);
  CHECK(count(ops, "gfx/2d/numbers/nine_32b") == 3);
  CHECK(find(ops, Kind::picture, "gfx/2d/numbers/nine_32b")->x == 2);
  CHECK(find(ops, Kind::picture, "gfx/2d/numbers/nine_32b")->tint.r == 0.5F);
}

TEST(flat_icons_stand_for_figures_when_asked_and_nothing_when_icons_are_off) {
  auto in = plain();
  in.on.icons_3d = false;
  auto ops = lay(in);
  CHECK(has(ops, Kind::picture, "icons/iconw_machinegun"));
  CHECK(has(ops, Kind::picture, "models/players/sarge/icon_default"));
  for (const Op& op : ops) CHECK(op.kind != Kind::figure);
  in.on.icons = false;
  ops = lay(in);
  CHECK(!has(ops, Kind::picture, "icons/iconw_machinegun"));
}

TEST(a_blow_swells_the_head_and_pushes_it_from_the_side_it_came) {
  auto in = plain();
  in.hurt_since = in.time;  // this instant: half as big again
  in.hurt_side = 1;
  const auto ops = lay(in);
  const Op* head = find(ops, Kind::figure, "models/players/sarge/head.md3");
  CHECK(head->w == 90 && head->y == 390 && head->x == 255);
}

TEST(the_weapon_bar_shows_after_a_change_frames_the_chosen_and_fades_at_its_end) {
  auto in = plain();
  CHECK(!has(lay(in), Kind::picture, "icons/iconw_machinegun"));
  in.select_since = in.time - 100;
  in.selected = 2;
  in.ammo[2] = 0;
  auto ops = lay(in);
  const Op* gauntlet = find(ops, Kind::picture, "icons/iconw_gauntlet");
  const Op* gun = find(ops, Kind::picture, "icons/iconw_machinegun");
  CHECK(gauntlet->x == 280 && gauntlet->y == 380 && gauntlet->w == 32);
  CHECK(gun->x == 320 && gun->tint.a == 1);
  const Op* frame = find(ops, Kind::picture, "gfx/2d/select");
  CHECK(frame->x == 316 && frame->y == 376 && frame->w == 40);
  CHECK(count(ops, "icons/noammo") == 1);
  const Op* name = find(ops, Kind::text, "Machinegun");
  CHECK(name->y == 358 && name->x == 240 && name->one_colour);
  in.select_since = in.time - 1300;  // 100 ms left
  CHECK(find(lay(in), Kind::picture, "icons/iconw_machinegun")->tint.a == 0.5F);
  in.select_since = in.time - 1400;
  CHECK(!has(lay(in), Kind::picture, "icons/iconw_machinegun"));
}

TEST(the_crosshair_sits_on_the_middle_takes_health_s_tint_and_swells_on_a_pickup) {
  auto in = plain();
  in.on.crosshair = 4;
  const Op* cross = nullptr;
  auto ops = lay(in);
  cross = find(ops, Kind::picture, "gfx/2d/crosshaire");
  CHECK(cross->x == 308 && cross->y == 228 && cross->w == 24);
  CHECK(cross->square);           // round on a wide window too
  in.on.crosshair_styled = true;  // r_crosshair: the style's op in the picture's place
  ops = lay(in);
  CHECK(!has(ops, Kind::picture, "gfx/2d/crosshaire"));
  CHECK(find(ops, Kind::picture, hud::kQ3StyledCrosshair)->x == 308);
  in.on.crosshair = 0;  // none is none
  CHECK(!has(lay(in), Kind::picture, hud::kQ3StyledCrosshair));
  in.on.crosshair = 4;
  in.on.crosshair_styled = false;
  ops = lay(in);
  cross = find(ops, Kind::picture, "gfx/2d/crosshaire");
  CHECK(cross->tint == hud::Q3Tint{});
  in.pickup_swell_since = in.time - 100;
  in.on.crosshair_x = 10;
  ops = lay(in);
  cross = find(ops, Kind::picture, "gfx/2d/crosshaire");
  CHECK(cross->w == 36 && cross->x == 312);
  CHECK(hud::q3_health_tint(0, 0) == (hud::Q3Tint{0, 0, 0, 1}));
  CHECK(hud::q3_health_tint(100, 0) == hud::Q3Tint{});
  CHECK(hud::q3_health_tint(45, 0) == (hud::Q3Tint{1, 0.5F, 0, 1}));
  CHECK(hud::q3_health_tint(20, 200) ==
        (hud::Q3Tint{1, 28.0F / 30.0F, 0, 1}));  // 20 + 38 of armour
}

TEST(the_name_of_the_player_under_the_crosshair_shows_at_half_and_fades_a_second_after) {
  auto in = plain();
  in.on.crosshair = 4;
  in.faces.push_back({"Visor", "", "", true});
  in.aimed_at = 1, in.aimed_since = in.time;
  auto ops = lay(in);
  const Op* name = find(ops, Kind::text, "Visor");
  CHECK(name->x == 280 && name->y == 170 && name->w == 16 && name->h == 16);
  CHECK(name->tint == (hud::Q3Tint{1, 1, 1, 0.5F}) && name->shadow);
  in.aimed_since = in.time - 900;  // the last tenth of its second: half way through the fade
  ops = lay(in);
  CHECK(find(ops, Kind::text, "Visor")->tint.a == 0.25F);
  in.aimed_since = in.time - 1000;
  CHECK(!has(lay(in), Kind::text, "Visor"));
  // Not without the crosshair, with the switch off, or for a slot nobody is in.
  in.aimed_since = in.time;
  in.on.crosshair = 0;
  CHECK(!has(lay(in), Kind::text, "Visor"));
  in.on.crosshair = 4, in.on.crosshair_names = false;
  CHECK(!has(lay(in), Kind::text, "Visor"));
  in.on.crosshair_names = true, in.aimed_at = 9;
  CHECK(lay(in).size() == [&] {
    in.aimed_at = -1;
    return lay(in).size();
  }());
  // A watcher sees it too.
  in.aimed_at = 1, in.watching = true;
  CHECK(has(lay(in), Kind::text, "Visor"));
}

TEST(the_upper_right_stacks_the_frame_rate_the_clock_and_the_attacker) {
  auto in = plain();
  in.on.fps = 125;
  in.on.timer = true;
  in.level_start = in.time - 754000;
  in.faces.push_back({"Visor", "models/players/visor/head.md3", "visor_icon", true});
  in.attacker = 1;
  in.attacker_since = in.time - 9000;
  auto ops = lay(in);
  const Op* fps = find(ops, Kind::text, "125fps");
  const Op* clock = find(ops, Kind::text, "12:34");
  CHECK(fps->y == 2 && fps->x == 635 - 6 * 16);
  CHECK(clock->y == 22 && clock->x == 635 - 5 * 16);
  const Op* head = find(ops, Kind::figure, "models/players/visor/head.md3");
  CHECK(head->x == 580 && head->y == 40 && head->w == 60);
  const Op* name = find(ops, Kind::text, "Visor");
  CHECK(name->y == 100 && name->x == 560 && name->tint.a == 0.5F);
  in.attacker_since = in.time - 10000;
  CHECK(!has(lay(in), Kind::text, "Visor"));
}

// The snapshot's line stands above the frame rate when both are on.
TEST(the_snapshot_line_tells_its_time_number_and_commands_first) {
  auto in = plain();
  in.on.fps = 125;
  in.on.snapshot = true;
  in.snapshot_time = 51250, in.snapshot_message = 812, in.server_commands = 37;
  const auto ops = lay(in);
  const std::string line = "time:51250 snap:812 cmd:37";
  const Op* snap = find(ops, Kind::text, line);
  const Op* fps = find(ops, Kind::text, "125fps");
  CHECK(snap != nullptr && fps != nullptr);
  if (snap != nullptr && fps != nullptr) {
    CHECK(snap->y == 2 && snap->x == 635 - static_cast<float>(line.size()) * 16);
    CHECK(fps->y == 22);
  }
  in.on.snapshot = false;
  CHECK(!has(lay(in), Kind::text, line));
}

TEST(the_scores_row_frames_the_player_s_own_and_prints_the_limit_left_of_them) {
  auto in = plain();
  in.score = 7;
  in.leader = 12;
  in.runner_up = 9;
  in.frag_limit = 20;
  const auto ops = lay(in);
  // The player is not the leader, so their 7 takes the second box, red and framed.
  const Op* mine = find(ops, Kind::text, " 7");
  const Op* first = find(ops, Kind::text, "12");
  const Op* limit = find(ops, Kind::text, "20");
  CHECK(mine->x == 604 && mine->y == 408);
  CHECK(first->x == 564 && limit->x == 524);
  CHECK(!has(ops, Kind::text, " 9"));
  int fills = 0;
  for (const Op& op : ops)
    if (op.kind == Kind::fill) {
      CHECK(op.y == 404 && op.h == 24 && op.w == 40 && op.tint.a == 0.33F);
      fills++;
    }
  CHECK(fills == 2 && count(ops, "gfx/2d/select") == 1);
}

TEST(a_flag_game_shows_both_flags_states_over_the_teams_boxes_and_the_capture_limit) {
  auto in = plain();
  in.game_type = 4;
  in.team = 2;
  in.leader = 3;
  in.runner_up = 1;
  in.capture_limit = 8;
  in.red_flag = 1;
  in.blue_flag = 0;
  const auto ops = lay(in);
  const Op* blue = find(ops, Kind::picture, "icons/iconf_blu1");
  const Op* red = find(ops, Kind::picture, "icons/iconf_red2");
  CHECK(blue->x == 600 && blue->y == 380 && blue->w == 40 && blue->h == 24);
  CHECK(red->x == 560);
  CHECK(has(ops, Kind::text, " 8") && find(ops, Kind::text, " 8")->x == 524);
  CHECK(find(ops, Kind::picture, "gfx/2d/colorbar.tga")->tint.b == 1);
}

TEST(powers_stack_above_the_scores_the_soonest_to_end_lowest_blinking_in_their_last_seconds) {
  auto in = plain();
  in.power_icon[1] = "icons/quad";
  in.power_icon[3] = "icons/haste";
  in.power_until[1] = in.time + 20500;
  in.power_until[3] = in.time + 2250;
  in.power_until[7] = in.time + 5000;  // no item gives it: not shown
  in.power_gained = 1;
  in.power_gained_since = in.time - 100;
  const auto ops = lay(in);
  const Op* haste = find(ops, Kind::picture, "icons/haste");
  const Op* quad = find(ops, Kind::picture, "icons/quad");
  // No scores are held, yet their row still takes its room: 432 - 24 - 8 = 400.
  CHECK(haste->y == 352 && haste->x == 592 && haste->tint.a == 0.25F);
  CHECK(quad->w == 60 && quad->x == 580 && quad->y == 298 && quad->tint.a == 1);
  const Op* two = find(ops, Kind::picture, "gfx/2d/numbers/two_32b");
  CHECK(two->y == 352 && two->x == 640 - 48 - 64 + 2 + 32);
}

TEST(a_pickup_s_icon_fades_and_its_name_does_not) {
  auto in = plain();
  in.pickup_since = in.time - 2900;
  in.pickup_icon = "icons/iconh_mega";
  in.pickup_name = "Mega Health";
  const auto ops = lay(in);
  const Op* icon = find(ops, Kind::picture, "icons/iconh_mega");
  const Op* name = find(ops, Kind::text, "Mega Health");
  CHECK(icon->x == 8 && icon->y == 384 && icon->tint.a == 0.5F);
  CHECK(name->x == 64 && name->y == 400 && name->tint.a == 1);
}

TEST(the_centred_message_stacks_its_lines_round_its_height_and_cuts_a_long_one) {
  auto in = plain();
  const std::string message = "You fragged ^1Sarge\n" + std::string(60, 'x');
  const std::string kept(50, 'x');
  in.centre = message;
  in.centre_since = in.time - 1000;
  in.centre_y = 144;
  auto ops = lay(in);
  const Op* first = find(ops, Kind::text, "You fragged ^1Sarge");
  const Op* second = find(ops, Kind::text, kept);
  // Two lines: the first 16 above the height; 17 letters (the mark takes no room) of 16.
  CHECK(first->y == 128 && first->x == 184 && first->h == 24);
  CHECK(second->y == 152 && second->x == -80);
  in.centre_since = in.time - 2950;
  CHECK(find(lay(in), Kind::text, kept)->tint.a == 0.25F);
  in.centre_since = in.time - 3000;
  CHECK(!has(lay(in), Kind::text, kept));
}

TEST(warm_up_names_the_game_and_counts_down_in_letters_that_grow) {
  auto in = plain();
  in.warm_up = -1;
  CHECK(find(lay(in), Kind::text, "Waiting for players")->y == 24);
  in.warm_up = in.time + 1500;
  auto ops = lay(in);
  const Op* kind = find(ops, Kind::text, "Free For All");
  const Op* count_down = find(ops, Kind::text, "Starts in: 2");
  CHECK(kind->w == 32 && kind->h == 35 && kind->y == 25);
  CHECK(count_down->w == 24 && count_down->h == 36 && count_down->y == 70);
  in.game_type = 1;
  in.faces.push_back({"Visor", "", "", true});
  ops = lay(in);
  const Op* pair = find(ops, Kind::text, "^1Sarge vs Visor");
  CHECK(pair->w == 32 && pair->x == 320 - 14 * 16 && pair->y == 20);
}

TEST(a_vote_the_ammunition_warning_and_the_held_item_take_their_places) {
  auto in = plain();
  in.vote_since = in.time - 12500;
  in.vote_text = "map q3dm6";
  in.vote_yes = 2;
  in.vote_no = 1;
  in.low_ammo = 2;
  in.holdable_icon = "icons/medkit";
  const auto ops = lay(in);
  const Op* vote = find(ops, Kind::text, "VOTE(17):map q3dm6 yes:2 no:1");
  CHECK(vote->x == 0 && vote->y == 58 && vote->w == 8 && !vote->shadow);
  CHECK(find(ops, Kind::text, "OUT OF AMMO")->y == 64);
  const Op* held = find(ops, Kind::picture, "icons/medkit");
  CHECK(held->x == 592 && held->y == 216);
}

TEST(a_blows_blood_lies_toward_it_as_large_as_its_kick_and_fades) {
  auto in = plain();
  in.hurt_since = in.time - 125;
  in.hurt_side = 0.5F;
  in.hurt_up = -0.25F;
  in.hurt_kick = 6;
  auto ops = lay(in);
  CHECK(!ops.empty() && ops.front().kind == Kind::picture && ops.front().name == "viewBloodBlend");
  const Op& splash = ops.front();  // under everything else
  CHECK(splash.w == 2 * 6 * 3 * 40 && splash.h == splash.w);
  CHECK(splash.x + splash.w / 2 == 320 + 160 && splash.y + splash.h / 2 == 240 + 80);
  CHECK(std::fabs(splash.tint.a - 200.0F / 255.0F * 0.75F) < 1e-6F);
  in.hurt_since = in.time - 500;
  CHECK(!has(lay(in), Kind::picture, "viewBloodBlend"));
  in.hurt_since = in.time - 10;
  in.hurt_kick = 0;
  CHECK(!has(lay(in), Kind::picture, "viewBloodBlend"));
}

TEST(a_team_vote_sits_under_the_vote) {
  auto in = plain();
  in.team_vote_since = in.time - 3200;
  in.team_vote_text = "leader Visor";
  in.team_vote_yes = 3;
  const auto ops = lay(in);
  const Op* line = find(ops, Kind::text, "TEAMVOTE(26):leader Visor yes:3 no:0");
  CHECK(line->x == 0 && line->y == 90 && line->w == 8 && line->h == 16 && !line->shadow);
  CHECK(!has(ops, Kind::text, "VOTE(26):leader Visor yes:3 no:0"));
}

TEST(the_team_chat_box_shows_the_newest_lines_in_their_time_over_the_bar) {
  auto in = plain();
  in.game_type = 3;
  in.team = 2;
  const std::vector<hud::Q3ChatLine> said{
      {"(Ann): one", 5000}, {"(Bo): two", 6500}, {"(Cy): three", 9000}, {"(Di): four", 9500}};
  in.team_chat = said;
  CHECK(!has(lay(in), Kind::text, "(Di): four"));  // off by default
  in.on.team_chat_lines = 3;
  const auto ops = lay(in);
  // "one" is past the newest three; "two" is past its three seconds.
  CHECK(!has(ops, Kind::text, "(Ann): one") && !has(ops, Kind::text, "(Bo): two"));
  const Op* newest = find(ops, Kind::text, "(Di): four");
  CHECK(newest->x == 8 && newest->y == 412 && newest->w == 8 && newest->h == 8 && !newest->shadow);
  CHECK(find(ops, Kind::text, "(Cy): three")->y == 404);
  int bands = 0;
  for (const Op& op : ops)
    if (op.kind == Kind::picture && op.name == "gfx/2d/colorbar.tga" && op.h == 16) {
      CHECK(op.x == 0 && op.y == 404 && op.w == 640);
      CHECK((op.tint == hud::Q3Tint{0, 0, 1, 0.33F}));
      ++bands;
    }
  CHECK(bands == 1);
  // Dead, the box stays; watching, or outside a team game, there is none.
  in.health = 0;
  CHECK(has(lay(in), Kind::text, "(Di): four"));
  in.watching = true;
  CHECK(!has(lay(in), Kind::text, "(Di): four"));
  in.watching = false, in.game_type = 0;
  CHECK(!has(lay(in), Kind::text, "(Di): four"));
}

TEST(the_team_overlay_lists_the_mates_in_the_corner_asked_for) {
  auto in = plain();
  in.game_type = 3;
  in.team = 1;
  in.faces.resize(6);
  in.faces[2] = {"^1Ann", "", "", true, 1};
  in.faces[4] = {"Bo the much too long", "", "", true, 1};
  in.faces[5] = {"Cy", "", "", true, 2};  // the other side: never listed
  in.power_icon[1] = "icons/quad";
  const std::vector<hud::Q3HudMate> mates{
      {2, 1, 85, 30, 2, 1 << 1}, {4, 7, 0, 0, 9, 0}, {5, 1, 100, 0, 2, 0}};
  const std::vector<std::string> places{"", "Red Base", "a much longer place name"};
  in.mates = mates;
  in.places = places;
  CHECK(!has(lay(in), Kind::text, "^1Ann"));  // off by default
  in.on.team_overlay = 1;
  auto ops = lay(in);
  // Names 12 letters at most, places 16: the band is (12 + 16 + 11) cells wide.
  const float w = (12 + 16 + 11) * 8;
  const Op* ann = find(ops, Kind::text, "^1Ann");
  CHECK(ann->x == 640 - w + 8 && ann->y == 0 && ann->w == 8 && !ann->shadow);
  CHECK(find(ops, Kind::text, "Bo the much ")->y == 8);
  CHECK(!has(ops, Kind::text, "Cy"));
  CHECK(find(ops, Kind::text, "Red Base")->x == 640 - w + 16 + 12 * 8);
  CHECK(has(ops, Kind::text, "unknown"));  // place 7 has no name
  const Op* standing = find(ops, Kind::text, " 85  30");
  CHECK(standing->x == 640 - w + 24 + 28 * 8);
  CHECK((find(ops, Kind::text, "  0   0")->tint == hud::Q3Tint{0, 0, 0, 1}));  // dead: black
  bool weapon_shown = false;  // among the bar's own pictures, the small one
  for (const Op& op : ops)
    weapon_shown =
        weapon_shown || (op.kind == Kind::picture && op.name == "icons/iconw_machinegun" &&
                         op.w == 8 && op.x == standing->x + 24 && op.y == 0);
  CHECK(weapon_shown);
  CHECK(has(ops, Kind::picture, "gfx/2d/defer"));  // a weapon with no icon
  const Op* quad = find(ops, Kind::picture, "icons/quad");
  CHECK(quad->x == 640 - w && quad->y == 0 && quad->w == 8);
  // Lower left, it ends above the bar and the pickup sits over it.
  in.on.team_overlay = 3;
  in.pickup_since = in.time - 100;
  in.pickup_icon = "icons/iconr_red";
  ops = lay(in);
  CHECK(find(ops, Kind::text, "^1Ann")->x == 8 && find(ops, Kind::text, "^1Ann")->y == 432 - 16);
  CHECK(find(ops, Kind::picture, "icons/iconr_red")->y == 432 - 16 - 48);
  CHECK(find(ops, Kind::picture, "icons/quad")->x == w - 8);
  // Off a team there is none.
  in.team = 3;
  CHECK(!has(lay(in), Kind::text, "^1Ann"));
}

TEST(following_names_the_player_watched_in_place_of_the_warm_up) {
  auto in = plain();
  in.faces.resize(4);
  in.faces[3] = {"^4Doom", "", "", true};
  in.client = 3;
  in.warm_up = -1;
  CHECK(has(lay(in), Kind::text, "Waiting for players"));
  in.following = true;
  const auto ops = lay(in);
  CHECK(!has(ops, Kind::text, "Waiting for players"));
  const Op* over = find(ops, Kind::text, "following");
  CHECK(over->x == 320 - 9 * 8 && over->y == 24 && over->w == 16 && over->shadow);
  const Op* name = find(ops, Kind::text, "^4Doom");
  CHECK(name->x == 320 - 2 * 32 && name->y == 40 && name->w == 32 && name->h == 48);
  CHECK(name->one_colour && name->shadow);
}

TEST(the_dead_the_watching_the_intermission_and_the_switches_drop_their_parts) {
  auto in = plain();
  in.health = 0;
  CHECK(!has(lay(in), Kind::picture, "gfx/2d/numbers/zero_32b"));
  in = plain();
  in.watching = true;
  in.game_type = 3;
  auto ops = lay(in);
  CHECK(find(ops, Kind::text, "SPECTATOR")->y == 440);
  CHECK(has(ops, Kind::text, "press ESC and use the JOIN menu to play"));
  CHECK(!has(ops, Kind::picture, "gfx/2d/numbers/five_32b"));
  in = plain();
  in.on.status = false;
  CHECK(!has(lay(in), Kind::picture, "gfx/2d/numbers/five_32b"));
  in.intermission = true;
  CHECK(lay(in).empty());
  in = plain();
  in.on.draw_2d = false;
  CHECK(lay(in).empty());
}

TEST(a_line_becomes_letters_the_shadow_first_marks_recolouring_and_taking_no_room) {
  CHECK(hud::q3_hud_text_length("^1Sarge^7!") == 6);
  CHECK(hud::q3_hud_text_length("a^^b") == 2);  // a caret before a caret is a letter, then a mark
  Op line;
  line.kind = Kind::text;
  line.x = 100, line.y = 50, line.w = 16, line.h = 16;
  line.text = "a ^1b";
  line.tint = {1, 1, 1, 0.5F};
  line.shadow = true;
  std::vector<hud::Q3Letter> letters;
  hud::q3_hud_letters(line, letters);
  CHECK(letters.size() == 4);
  CHECK(letters[0].letter == 'a' && letters[0].x == 102 && letters[0].y == 52);
  CHECK(letters[0].tint == (hud::Q3Tint{0, 0, 0, 0.5F}));
  CHECK(letters[1].letter == 'b' && letters[1].x == 134 && letters[1].tint.r == 0);
  CHECK(letters[2].letter == 'a' && letters[2].x == 100 && letters[2].tint.g == 1);
  CHECK(letters[3].letter == 'b' && letters[3].x == 132);
  CHECK(letters[3].tint == (hud::Q3Tint{1, 0, 0, 0.5F}));
  line.one_colour = true;
  letters.clear();
  hud::q3_hud_letters(line, letters);
  CHECK(letters[3].tint == (hud::Q3Tint{1, 1, 1, 0.5F}));
}

TEST(a_reward_is_a_row_of_medals_or_one_with_its_count_and_fades_with_its_three_seconds) {
  hud::Q3HudInput in = plain();
  in.reward_icon = "medal_excellent";
  in.reward_count = 3;
  in.reward_since = 9000;
  auto ops = lay(in);
  CHECK(count(ops, "medal_excellent") == 3);
  const Op* first = find(ops, Kind::picture, "medal_excellent");
  CHECK(first->x == 320 - 72 && first->y == 56 && first->w == 44 && first->tint.a == 1);
  in.reward_count = 12;
  ops = lay(in);
  CHECK(count(ops, "medal_excellent") == 1);
  CHECK(find(ops, Kind::picture, "medal_excellent")->x == 296);
  const Op* number = find(ops, Kind::text, "12");
  CHECK(number->x == 312 && number->y == 104 && number->w == 8 && number->h == 16);
  in.time = 11900;  // its last tenth of a second
  ops = lay(in);
  CHECK(find(ops, Kind::picture, "medal_excellent")->tint.a == 0.5F);
  in.time = 12000;
  CHECK(!has(lay(in), Kind::picture, "medal_excellent"));
  // Not when turned off, nor under the scoreboard.
  in.time = 10000;
  in.on.rewards = false;
  CHECK(!has(lay(in), Kind::picture, "medal_excellent"));
  in.on.rewards = true;
  in.scores_up = true;
  CHECK(!has(lay(in), Kind::picture, "medal_excellent"));
}

}  // namespace
