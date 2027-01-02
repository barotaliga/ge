// What a client's entities become on the frame: the look each player is drawn by, what lies
// about, the map's own parts and what flies.
//
// ge:summary Tests: a server's entities as the figures, models and brushes of one frame
// ge:keywords rtcw rtcw_scene rtcw_scene_book rtcw_scene_held entities figures items movers wire
// ge:skill shooter testing

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#endif

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

constexpr int32_t kBrush = 0xffffff;

std::vector<std::string> level_texts() {
  std::vector<std::string> t(2048);
  t[32 + 1] = "*1";
  t[32 + 2] = "models/furniture/chair/hiback5.md3";
  t[544] = "n\\BJ\\t\\0\\model\\multi\\head\\default";
  t[544 + 3] = "n\\guard\\t\\0\\model\\infantryss/escape2\\head\\escape3";
  t[544 + 4] = "n\\guard two\\t\\0\\model\\infantryss/escape2\\head\\escape3";
  return t;
}

gc::RtcwEntityState told(int32_t number, int32_t type) {
  gc::RtcwEntityState s{};
  s.number = number;
  s.type = type;
  return s;
}

cl::RtcwScene drawn(const cl::RtcwSceneBook& book, const std::vector<gc::RtcwEntityState>& all,
                    int32_t own = -1) {
  cl::RtcwScene out;
  cl::RtcwSceneIn in;
  in.entities = all;
  in.time_ms = 1000;
  in.own_client = own;
  cl::rtcw_scene(book, in, &out);
  return out;
}

int32_t item_row(const char* name) {
  const auto rows = gc::rtcw_sp_items();
  for (size_t i = 0; i < rows.size(); ++i)
    if (std::string(rows[i].class_name) == name) return int32_t(i);
  return 0;
}

const std::string& name_of(const cl::RtcwSceneBook& book, const cl::RtcwSceneModel& m) {
  return book.models[size_t(m.model)];
}

}  // namespace

TEST(a_books_figures_are_the_looks_told_each_once) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  const std::vector<std::string> looks = {"single", "multi/default/default",
                                          "infantryss/escape2/escape3"};
  CHECK(book.figures == looks);
  // Two seats told alike share a row; an empty one has none.
  constexpr int32_t kRow[5] = {1, 0, 0, 2, 2};
  for (const size_t seat : {0, 1, 3, 4})
    CHECK_MSG(book.look_of[seat] == kRow[seat], "seat " + std::to_string(seat));
  CHECK(book.brushes == std::vector<std::string>({"", "*1"}));
  CHECK(book.models[1].empty());  // a brush model is no file
}

TEST(a_player_is_drawn_by_its_look_unless_it_is_hidden_or_unknown) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState guard = told(3, 1), hidden = told(4, 1), nobody = told(9, 1), me = told(0, 1);
  guard.client = 3;
  guard.weapon = 5;
  guard.pos.base[0] = 64;
  guard.apos.base[1] = 90;
  hidden.client = 4;
  hidden.flags = gc::kRtcwFlagNoDraw;
  nobody.client = 9;
  me.client = 0;
  const cl::RtcwScene s = drawn(book, {me, guard, hidden, nobody}, 0);
  CHECK(s.looks == 3);  // those not met are told too, so that they are read before they are
  CHECK(s.figures.size() == size_t{2});
  if (s.figures.size() != 2) return;
  CHECK(s.figures[0].own);
  CHECK(!s.figures[1].own);
  CHECK(s.figures[1].look == 2);
  CHECK(s.figures[1].weapon == 5);
  CHECK(s.figures[1].origin[0] == 64.0f);
  CHECK(s.figures[1].angles[1] == 90.0f);
}

#if SE_BUILT_Q2
TEST(a_lent_hook_is_known_by_the_number_the_server_gave_it) {
  std::vector<std::string> texts = level_texts();
  constexpr int32_t kHook = 7, kText = gc::rtcw_mp_text(32) + kHook;
  texts[size_t{kText}] = gc::kQ2HookFiles.hook;
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(texts, gc::RtcwRelease::kMulti, 2);
  gc::RtcwEntityState hook = told(90, 0);
  hook.model = kHook;
  hook.other_entity = 3;
  hook.pos.base[2] = 40;
  const cl::RtcwScene s = drawn(book, {hook});
  CHECK(s.hooks.size() == size_t{1});
  if (s.hooks.empty()) return;
  CHECK(s.hooks[0].entity == 90);
  CHECK(s.hooks[0].owner == 3);
  CHECK(s.hooks[0].at[2] == 40.0f);
}
#endif

TEST(a_shot_told_is_the_figures_and_not_another_event) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState guard = told(3, 1);
  guard.client = 3;
  guard.event_sequence = 258;  // sent as a byte
  guard.events[0] = 39 | 0x100;
  guard.events[1] = 38;
  const cl::RtcwScene s = drawn(book, {guard});
  CHECK(s.figures.size() == size_t{1});
  if (s.figures.empty()) return;
  CHECK(s.figures[0].events == 2);
  CHECK(s.figures[0].shots == 1);
}

TEST(a_rifle_flashes_a_sten_only_lights_and_a_knife_does_neither) {
  const std::vector<cl::RtcwSceneHeld> held = cl::rtcw_scene_held(gc::RtcwRelease::kSingle);
  // Which light up as they fire, and which of those show a flame.
  std::vector<int32_t> lit, flaming;
  for (const int32_t weapon : {gc::kRtcwWeaponKnife, gc::kRtcwWeaponMauser, gc::kRtcwWeaponSten}) {
    const cl::RtcwSceneHeld& row = held[size_t(weapon)];
    if (row.light[0] == 1) lit.push_back(weapon);
    if (row.flashes) flaming.push_back(weapon);
  }
  CHECK(lit == std::vector<int32_t>({gc::kRtcwWeaponMauser, gc::kRtcwWeaponSten}));
  CHECK(flaming == std::vector<int32_t>({gc::kRtcwWeaponMauser}));
  CHECK(held[gc::kRtcwWeaponTesla].steady);
}

TEST(a_gun_lies_larger_on_its_side_and_other_items_stand) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState gun = told(70, 2), food = told(71, 2);
  gun.model = item_row("weapon_luger");
  food.model = item_row("item_health");
  CHECK(gun.model > 0 && food.model > 0);
  const cl::RtcwScene s = drawn(book, {gun, food});
  CHECK(s.models.size() == size_t{2});
  if (s.models.size() != 2) return;
  const auto length = [](const std::array<float, 3>& a) {
    return a[0] * a[0] + a[1] * a[1] + a[2] * a[2];
  };
  CHECK(length(s.models[0].axes[0]) > 2.2f && length(s.models[0].axes[0]) < 2.3f);
  CHECK(length(s.models[1].axes[0]) > 0.99f && length(s.models[1].axes[0]) < 1.01f);
  CHECK(!name_of(book, s.models[0]).empty());
  CHECK(!name_of(book, s.models[1]).empty());
  CHECK(s.models[0].shone && s.models[1].shone);
  // The packs hold no luger made to lie about: the one that is held lies on its side.
  CHECK(book.models[size_t(s.models[0].instead)] == "models/weapons2/luger/luger.md3");
  CHECK(std::fabs(s.models[0].instead_axes[2][2]) < 0.01f);
  CHECK(s.models[1].instead == 0);
  // Ours in its place keeps its own size and way up, and neither of them flies.
  CHECK(length(s.models[0].upright[0]) > 0.99f && length(s.models[0].upright[0]) < 1.01f);
  CHECK(s.models[0].upright[2][2] > 0.99f);
  CHECK(!s.models[0].flies && !s.models[1].flies);
}

TEST(a_gun_is_told_the_stand_named_after_it_and_the_tag_of_its_word) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState gun = told(70, 2), food = told(71, 2);
  gun.model = item_row("weapon_mp40");
  gun.frame = 2;
  food.model = item_row("item_health");
  const cl::RtcwScene s = drawn(book, {gun, food});
  CHECK(s.models.size() == size_t{2});
  if (s.models.size() != 2) return;
  const cl::RtcwSceneStand& stand = s.models[0].stand;
  CHECK(book.models[size_t(stand.model)] == "models/weapons2/mp40/mp40_stand.md3");
  CHECK(stand.word == 2);
  CHECK(stand.axes[2][2] > 1.49f && stand.axes[2][2] < 1.51f);  // upright, not on its side
  CHECK(s.models[1].stand.model == 0);
}

TEST(a_mover_is_its_brushes_or_the_model_it_names) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState door = told(80, 4), chair = told(81, 4);
  door.solid = chair.solid = kBrush;
  door.model = 1;
  door.pos.base[2] = 32;
  chair.model = 1;
  chair.model2 = 2;
  const cl::RtcwScene s = drawn(book, {door, chair});
  CHECK(s.brushes.size() == size_t{1});
  CHECK(s.models.size() == size_t{1});
  if (s.brushes.empty() || s.models.empty()) return;
  CHECK(s.brushes[0].brush == 1);
  CHECK(s.brushes[0].origin[2] == 32.0f);
  CHECK(s.standins.size() == size_t{1});  // the chair's brushes still stand in the way
  CHECK(name_of(book, s.models[0]) == "models/furniture/chair/hiback5.md3");
}

TEST(what_is_thrown_points_the_way_it_flies) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState rocket = told(90, 3);
  rocket.weapon = gc::kRtcwWeaponPanzerfaust;
  rocket.pos.kind = 2;  // along a line
  rocket.pos.time = 1000;
  rocket.pos.delta[1] = 900;
  const cl::RtcwScene s = drawn(book, {rocket});
  CHECK(s.models.size() == size_t{1});
  if (s.models.empty()) return;
  CHECK(s.models[0].axes[0][1] > 0.999f);
  CHECK(name_of(book, s.models[0]) == "models/ammo/rocket/rocket.md3");
  CHECK(s.models[0].flies);
  rocket.weapon = gc::kRtcwWeaponGrenadeSmoke;  // no thing of ours takes a smoke's place
  for (const cl::RtcwSceneModel& m : drawn(book, {rocket}).models) CHECK(!m.flies);
}

TEST(what_is_solid_and_upright_is_a_body_but_not_the_viewer) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState crate = told(95, 0), brush = told(96, 0), ghost = told(97, 0);
  crate.solid = 18 | (24 << 8) | (80 << 16);
  crate.pos.base[0] = 100;
  brush.solid = 0xffffff;
  const cl::RtcwScene s = drawn(book, {crate, brush, ghost});
  CHECK(s.bodies.size() == size_t{1});
  if (s.bodies.empty()) return;
  CHECK(s.bodies[0].least[0] == 82 && s.bodies[0].most[0] == 118);
  CHECK(s.bodies[0].least[2] == -24 && s.bodies[0].most[2] == 48);
  std::vector<gc::RtcwEntityState> all{crate};
  cl::RtcwSceneIn in;
  in.entities = all, in.own_client = 95;
  cl::RtcwScene own;
  cl::rtcw_scene(book, in, &own);
  CHECK(own.bodies.empty());
}

TEST(a_glow_keeps_its_colour_and_size) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState lamp = told(95, 17);
  lamp.light_intensity = 255 | (128 << 8) | (64 << 16);
  lamp.density = 510;
  const cl::RtcwScene s = drawn(book, {lamp});
  CHECK(s.glows.size() == size_t{1});
  if (s.glows.empty()) return;
  CHECK(s.glows[0].colour[0] == 255 && s.glows[0].colour[1] == 128 && s.glows[0].colour[2] == 64);
  CHECK(s.glows[0].size == 2);
}

TEST(a_multiplayer_clients_types_are_read_by_its_own_numbers) {
  std::vector<std::string> texts(2048);
  texts[size_t(gc::rtcw_mp_text(544))] =
      "n\\one\\t\\1\\model\\multi/redsoldier1\\head\\redsoldier1";
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(texts, gc::RtcwRelease::kMulti, 1);
  CHECK(book.figures[0] == "multi");
  CHECK(book.look_of[0] == 1);
  // The same body and the same standing gun, told by each side's number.
  constexpr int32_t kGun = 22;
  gc::RtcwEntityState body = told(0, gc::rtcw_mp_type(1)), gun = told(70, gc::rtcw_mp_type(kGun));
  gun.model = 1;
  cl::RtcwSceneBook named = book;
  named.models[1] = "models/a_gun.md3";
  const std::vector<gc::RtcwEntityState> all{body, gun};
  cl::RtcwSceneIn in;
  in.entities = all;
  in.wire = true;
  cl::RtcwScene s;
  cl::rtcw_scene(named, in, &s);
  CHECK(s.figures.size() == size_t{1});
  CHECK(s.models.size() == size_t{1});
}

TEST(a_matchs_mounted_gun_turns_with_the_viewer_at_it) {
  std::vector<std::string> texts(2048);
  texts[size_t(gc::rtcw_mp_text(544))] = "n\\one\\t\\1\\model\\multi\\head\\redsoldier1";
  cl::RtcwSceneBook book = cl::rtcw_scene_book(texts, gc::RtcwRelease::kMulti, 1);
  book.models[1] = "models/a_gun.md3";
  constexpr int32_t kGun = 39;
  gc::RtcwEntityState body = told(0, 1), gun = told(70, kGun);
  body.flags = gc::kRtcwFlagMountedGun;
  body.apos.base[1] = 90;
  gun.model = 1, gun.other_entity = 0;
  std::vector<gc::RtcwEntityState> all{body, gun};
  cl::RtcwSceneIn in;
  in.wire = true;
  const auto seen = [&](int32_t own) {
    in.entities = all, in.own_client = own;
    cl::RtcwScene s;
    cl::rtcw_scene(book, in, &s);
    CHECK(s.models.size() == 1);
    return s.models.empty() ? cl::RtcwSceneModel{} : s.models[0];
  };
  CHECK(seen(5).gunner == 0 && seen(5).axes[0][1] == 0);
  CHECK(seen(0).axes[0][1] > 0.99f);
  all[1].other_entity = 70;  // no one is at it
  CHECK(seen(0).gunner == -1);
}

TEST(what_burnt_in_a_match_smokes_and_the_campaigns_does_not) {
  std::vector<std::string> texts(2048);
  gc::RtcwEntityState gun = told(70, 39), lid = told(71, 0);
  gun.flags = gc::kRtcwMpFlagSmokes, lid.flags = gc::kRtcwMpFlagSmokesBlack;
  const std::vector<gc::RtcwEntityState> all{gun, lid};
  cl::RtcwSceneIn in;
  in.entities = all;
  cl::RtcwScene s;
  cl::rtcw_scene(cl::rtcw_scene_book(texts, gc::RtcwRelease::kSingle, 1), in, &s);
  CHECK(s.fumes.empty());
  in.wire = true;
  cl::rtcw_scene(cl::rtcw_scene_book(texts, gc::RtcwRelease::kMulti, 1), in, &s);
  CHECK(s.fumes.size() == 2);
  if (s.fumes.size() != 2) return;
  CHECK(s.fumes[0].entity == 70 && !s.fumes[0].black && s.fumes[1].black);
}

TEST(a_matchs_mounted_gun_strikes_as_any_other) {
  std::vector<std::string> texts(2048);
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(texts, gc::RtcwRelease::kMulti, 1);
  constexpr int32_t kEvents = 40, kFlesh = 141, kWall = 142;
  const std::vector<gc::RtcwEntityState> all{told(200, kEvents + kFlesh),
                                             told(201, kEvents + kWall)};
  cl::RtcwSceneIn in;
  in.entities = all;
  in.wire = true;
  cl::RtcwScene s;
  cl::rtcw_scene(book, in, &s);
  CHECK(s.hits.size() == 2);
  if (s.hits.size() != 2) return;
  CHECK(s.hits[0].kind == cl::RtcwHitKind::kInBody);
  CHECK(s.hits[1].kind == cl::RtcwHitKind::kRound);
}

TEST(every_weapon_a_figure_may_hold_has_a_model) {
  const std::vector<cl::RtcwSceneHeld> held = cl::rtcw_scene_held(gc::RtcwRelease::kSingle);
  CHECK(!held[size_t(gc::kRtcwWeaponMp40)].gun.empty());
  CHECK(!held[size_t(gc::kRtcwWeaponMp40)].spun_barrel);
  CHECK(held[size_t(gc::kRtcwWeaponVenom)].spun_barrel);
  CHECK(held[0].gun.empty());
}

TEST(a_figure_holds_the_gun_and_not_the_one_that_lies_about) {
  const std::vector<cl::RtcwSceneHeld> alone = cl::rtcw_scene_held(gc::RtcwRelease::kSingle);
  const std::vector<cl::RtcwSceneHeld> match = cl::rtcw_scene_held(gc::RtcwRelease::kMulti);
  for (const cl::RtcwSceneHeld& h : alone) CHECK_MSG(h.skeletal.empty(), h.skeletal);
  // A match's figures hold guns made for their hand; none is the model a map lays out.
  for (const cl::RtcwSceneHeld& h : match)
    CHECK_MSG(h.skeletal.find("pu_") == std::string::npos &&
                  h.skeletal.find("pickup") == std::string::npos,
              h.skeletal);
  CHECK(match[size_t(gc::kRtcwMpWeaponMp40)].skeletal == "models/weapons2/mp40/ss_mp40.md3");
  CHECK(match[size_t(gc::kRtcwMpWeaponPanzerfaust)].skeletal ==
        "models/multiplayer/panzerfaust/multi_pf.md3");
  CHECK(match[size_t(gc::kRtcwMpWeaponKnife)].skeletal.empty());
}

TEST(a_lamp_flickers_by_its_levels_and_the_last_letter_is_never_shown) {
  std::vector<std::string> texts = level_texts();
  texts[880 + 1] = "151 mzaa 0 0 0";
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(texts, gc::RtcwRelease::kSingle, 2);
  CHECK(book.lamps.size() == size_t{1});
  if (book.lamps.size() != 1) return;
  const auto near = [](float a, float b) { return a - b < 0.01f && b - a < 0.01f; };
  CHECK(near(cl::rtcw_lamp_reach(book.lamps[0], 0), 300));
  CHECK(near(cl::rtcw_lamp_reach(book.lamps[0], 50), 570.8333f));
  CHECK(near(cl::rtcw_lamp_reach(book.lamps[0], 200), 0));
  CHECK(near(cl::rtcw_lamp_reach(book.lamps[0], 300), 300));
  gc::RtcwEntityState torch = told(151, 0), steady = told(152, 4), dark = told(153, 0);
  torch.constant_light = 0x0a0080ff;
  steady.constant_light = 0x32ffffff;
  const cl::RtcwScene s = drawn(book, {torch, steady, dark});
  CHECK(s.lamps.size() == size_t{2});
  if (s.lamps.size() != 2) return;
  CHECK(s.lamps[0].colour[0] == 1.0f);
  CHECK(s.lamps[0].colour[2] == 0.0f);
  CHECK(s.lamps[1].reach == 200.0f);
}

TEST(a_text_that_tells_of_no_levels_is_no_lamp) {
  CHECK(cl::rtcw_lamp_levels("").entity == -1);
  CHECK(cl::rtcw_lamp_levels("12 m 0 0 0").entity == -1);
  CHECK(cl::rtcw_lamp_levels("12 aaz 0 0 -30").levels == "aa");
}

TEST(a_treasure_glows_a_hot_meal_steams_and_so_does_a_wreck) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState gold = told(7, 2), meal = told(8, 2), wreck = told(9, 22);
  gold.model = item_row("item_treasure");
  meal.model = item_row("item_health_turkey");
  wreck.model = 2;
  wreck.frame = 2;
  const cl::RtcwScene s = drawn(book, {gold, meal, wreck});
  CHECK(s.models.size() == size_t{3});
  if (s.models.size() != 3) return;
  CHECK(s.models[0].treasure && !s.models[0].steams && s.models[0].item);
  CHECK(s.models[1].steams && !s.models[1].treasure);
  CHECK(s.models[0].casts && s.models[1].casts);
  CHECK(s.models[2].steams);
}

TEST(a_plane_flies_with_its_propeller_and_fires) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState plane = told(7, 4), firing = told(8, 4), door = told(9, 4);
  plane.model2 = firing.model2 = door.model2 = 2;
  plane.density = 7;
  firing.density = 8;
  const cl::RtcwScene s = drawn(book, {plane, firing, door});
  CHECK(s.models.size() == size_t{3});
  if (s.models.size() != 3) return;
  CHECK(s.models[0].plane == cl::RtcwPlane::kFlies);
  CHECK(s.models[1].plane == cl::RtcwPlane::kFires);
  CHECK(s.models[2].plane == cl::RtcwPlane::kNone);
}

TEST(a_hat_knocked_off_is_told_as_a_hit) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState guard = told(3, 1);
  guard.client = 3;
  guard.event_sequence = 1;
  guard.events[0] = 78;
  const cl::RtcwScene s = drawn(book, {guard});
  CHECK(s.hits.size() == size_t{1});
  if (s.hits.size() != 1) return;
  CHECK(s.hits[0].kind == cl::RtcwHitKind::kHatOff);
  CHECK(s.hits[0].body == 3);
}

TEST(a_searchlight_sweeps_by_the_name_told_and_sputters_once_broken) {
  std::vector<std::string> texts = level_texts();
  texts[1072 + 2] = "damspot2";
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(texts, gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState lit = told(200, 14), broken = told(201, 14);
  lit.density = broken.density = 2;
  broken.frame = 1;
  broken.time2 = 700;
  const cl::RtcwScene s = drawn(book, {lit, broken});
  CHECK(s.beams.size() == size_t{2});
  CHECK(s.wrecks.size() == size_t{1});
  if (s.beams.size() != 2 || s.wrecks.size() != 1) return;
  CHECK(s.beams[0].path == "damspot2");
  CHECK(s.beams[0].broken_ms < 0);
  CHECK(s.beams[1].broken_ms == 700);
  CHECK(s.wrecks[0].smokes);
}

TEST(an_alarm_box_bursts_once_and_then_only_sputters) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState box = told(210, 16);
  box.model = 2;
  box.frame = 2;
  box.apos.base[1] = 90;
  box.event_sequence = 1;
  box.events[0] = 85;
  const cl::RtcwScene s = drawn(book, {box});
  CHECK(s.hits.size() == size_t{1});
  CHECK(s.wrecks.size() == size_t{1});
  if (s.hits.size() != 1 || s.wrecks.size() != 1) return;
  CHECK(s.hits[0].kind == cl::RtcwHitKind::kAlarmGone);
  CHECK(s.hits[0].way[1] > 0.99f);
  CHECK(!s.wrecks[0].smokes);
}

TEST(a_breakable_that_goes_says_what_of_and_whose_picture) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState crate = told(210, 12);
  crate.solid = 0xffffff;
  crate.model = 1;
  crate.flags = 0x100;
  crate.frame = 1;
  crate.density = 75;
  crate.effect_times[2] = 2;
  crate.origin2[0] = 33;
  crate.event_sequence = 1;
  crate.events[0] = 101;
  const cl::RtcwScene s = drawn(book, {crate});
  CHECK(s.hits.size() == size_t{1});
  if (s.hits.size() != 1) return;
  const cl::RtcwSceneHit& h = s.hits[0];
  CHECK(h.kind == cl::RtcwHitKind::kApart && h.at[0] == 33);
  CHECK(h.stuff == 2 && h.mass == 75 && h.wears == 1 && !h.light);
}

TEST(a_carrier_of_either_sides_documents_is_told_in_a_match_alone) {
  for (const gc::RtcwRelease release : {gc::RtcwRelease::kMulti, gc::RtcwRelease::kSingle}) {
    const bool match = release == gc::RtcwRelease::kMulti;
    std::vector<std::string> texts(2048);
    texts[size_t(match ? gc::rtcw_mp_text(544) : 544)] =
        "n\\one\\t\\1\\model\\multi\\head\\redsoldier1";
    const cl::RtcwSceneBook book = cl::rtcw_scene_book(texts, release, 1);
    for (const int32_t held : {12, 13, 5}) {
      gc::RtcwEntityState one = told(0, match ? gc::rtcw_mp_type(1) : 1);
      one.powerups = 1 << held;
      const std::vector<gc::RtcwEntityState> all{one};
      cl::RtcwSceneIn in;
      in.entities = all;
      in.wire = match;
      cl::RtcwScene s;
      cl::rtcw_scene(book, in, &s);
      CHECK(s.figures.size() == size_t{1});
      for (const cl::RtcwSceneFigure& f : s.figures) CHECK(f.carries == (match && held != 5));
    }
  }
}

TEST(a_figure_tells_since_when_it_burns_and_until_when) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(level_texts(), gc::RtcwRelease::kSingle, 2);
  gc::RtcwEntityState guard = told(3, 1), dead_alight = told(4, 1);
  guard.client = 3, dead_alight.client = 4;
  guard.fire_start = 400, guard.fire_end = 5000;
  dead_alight.ai_character = int32_t(gc::RtcwCastCharacter::kZombie), dead_alight.frame = 1;
  const cl::RtcwScene s = drawn(book, {guard, dead_alight});
  CHECK(s.figures.size() == size_t{2});
  if (s.figures.size() != 2) return;
  CHECK(s.figures[0].fire_from_ms == 400 && s.figures[0].fire_until_ms == 5000);
  CHECK(s.figures[1].alight == 1 && s.figures[1].fire_from_ms == 0);
  CHECK(s.figures[1].fire_until_ms == 0);  // for good
}
