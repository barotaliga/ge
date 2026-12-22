// What a client's entities become on the frame: the look each player is drawn by, what lies
// about, the map's own parts and what flies.
//
// ge:summary Tests: a server's entities as the figures, models and brushes of one frame
// ge:keywords rtcw rtcw_scene rtcw_scene_book rtcw_scene_held entities figures items movers wire
// ge:skill shooter testing

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"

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
  CHECK(s.figures.size() == size_t{2});
  if (s.figures.size() != 2) return;
  CHECK(s.figures[0].own);
  CHECK(!s.figures[1].own);
  CHECK(s.figures[1].look == 2);
  CHECK(s.figures[1].weapon == 5);
  CHECK(s.figures[1].origin[0] == 64.0f);
  CHECK(s.figures[1].angles[1] == 90.0f);
}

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

TEST(every_weapon_a_figure_may_hold_has_a_model) {
  const std::vector<cl::RtcwSceneHeld> held = cl::rtcw_scene_held(gc::RtcwRelease::kSingle);
  CHECK(!held[size_t(gc::kRtcwWeaponMp40)].gun.empty());
  CHECK(!held[size_t(gc::kRtcwWeaponMp40)].spun_barrel);
  CHECK(held[size_t(gc::kRtcwWeaponVenom)].spun_barrel);
  CHECK(held[0].gun.empty());
}
