// Tests: Quake III Arena's things under another game's rules (`cr_items q3`): the models a list
// names, the scene they are sorted into (an item, one that came back, one still away, a rocket in
// flight, the weapon in hand) and the frames its hands stand on (games/q3/client/q3_lent_*.hpp).
//
// ge:summary Tests: Quake III's items, missiles and held weapon sorted out of another game's frame
// ge:keywords test q3 lent-things q3_lent_table q3_lent_scene q3_lent_hands cr_items remix
// ge:skill render shooter testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_lent_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_held.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

const std::vector<std::string> kNames = {
    "",
    "progs/player.mdl",
    "models/powerups/health/medium_cross.md3",
    "models/weapons2/rocketl/rocketl.md3",
    "models/ammo/rocket/rocket.md3",
};

cl::Placed placed(int entity, int model, float x) {
  cl::Placed p;
  p.entity = entity;
  p.modelindex = model;
  p.origin = {x, 0, 0};
  return p;
}

}  // namespace

TEST(lent_names_are_known) {
  const cl::Q3LentTable table = cl::q3_lent_table(kNames);
  CHECK(table.any);
  CHECK(table.rows.size() == kNames.size());
  CHECK(table.rows[1].item == 0);
  const auto items = gc::q3_items(true);
  CHECK(items[size_t(table.rows[2].item)].class_name == "item_health");
  CHECK(items[size_t(table.rows[3].item)].class_name == "weapon_rocketlauncher");
  CHECK(table.rows[4].shot == int(gc::kQ3RocketLauncher));
  CHECK(cl::q3_lent_weapon(kNames[3]) == int(gc::kQ3RocketLauncher));
  const std::vector<std::string> quake = {"", "progs/player.mdl", "maps/b_bh25.bsp"};
  CHECK(!cl::q3_lends(quake));
  CHECK(!cl::q3_lent_table(quake).any);
}

TEST(lent_scene_sorts_a_frame) {
  const cl::Q3LentTable table = cl::q3_lent_table(kNames);
  cl::Q3LentState state;
  cl::Q3Scene scene;
  std::vector<size_t> holograms;
  cl::FxFrame fx;
  fx.whole = true;
  fx.models = {placed(1, 1, 0), placed(7, 2, 64), placed(9, 4, 0)};
  cl::q3_lent_scene(state, table, fx, 1000, {}, {}, scene, holograms);
  CHECK(scene.items.size() == size_t(1));  // the health alone: the player is not a thing of its
  CHECK(scene.items[0].entity == 7);
  CHECK(scene.items[0].back_ms == -1);  // there from the start: it does not grow
  CHECK(scene.shots.empty());           // a missile's way is known from its first move
  CHECK(scene.figures.empty());

  // The rocket moved 10 units in 10 ms; the health is away and shows as a hologram.
  fx.models = {placed(9, 4, 10), placed(7, 2, 64)};
  fx.models[1].holo_shell = 1;
  cl::q3_lent_scene(state, table, fx, 1010, {}, {}, scene, holograms);
  CHECK(scene.items.empty());
  CHECK(holograms.size() == size_t(1));
  CHECK(scene.shots.size() == size_t(1));
  CHECK(scene.shots[0].weapon == int(gc::kQ3RocketLauncher));
  CHECK(scene.shots[0].velocity.x == 1000.0f);
  CHECK(!scene.shots[0].resting);

  // Back after its time: it grows in from now.
  cl::q3_lent_scene(state, table, fx, 2990, {}, {}, scene, holograms);
  fx.models = {placed(7, 2, 64)};
  cl::q3_lent_scene(state, table, fx, 3000, {}, {}, scene, holograms);
  CHECK(scene.items[0].back_ms == 0);
  cl::q3_lent_scene(state, table, fx, 3100, {}, {}, scene, holograms);
  CHECK(scene.items[0].back_ms == 100);
  // A frame that took a second leaves it as it stood: it was never gone.
  cl::q3_lent_scene(state, table, fx, 4100, {}, {}, scene, holograms);
  CHECK(scene.items[0].back_ms == 1100);
}

// What a lent weapon's shot left is Quake III Arena's own burst, with its light and its mark, for
// as long as its own lasts.
TEST(lent_blasts_are_its_own) {
  const std::vector<std::string> names = {"", "models/ammo/rocket/rocket.md3"};
  const cl::Q3LentTable table = cl::q3_lent_table(names);
  cl::Q3LentState state;
  cl::Q3Scene scene;
  std::vector<size_t> holograms;
  cl::FxFrame fx;
  fx.lent_hits.push_back(
      {.kind = cl::LentHit::Kind::blast, .model = 1, .at = {10, 20, 30}, .normal = {0, 0, 1}});
  fx.lent_hits.push_back({.kind = cl::LentHit::Kind::bolt,
                          .own = true,
                          .entity = 1,
                          .at = {0, 0, 0},
                          .end = {9, 0, 0}});
  cl::q3_lent_scene(state, table, fx, 1000, {}, {}, scene, holograms);
  CHECK(scene.effects.size() == 1);
  CHECK(scene.effects[0].weapon == gc::kQ3RocketLauncher && scene.effects[0].ball);
  CHECK(scene.effects[0].fresh && scene.effects[0].facing.z == 1);
  CHECK(scene.lights.size() == 1);
  CHECK(scene.lines.size() == 1 && scene.lines[0].weapon == gc::kQ3LightningGun);
  CHECK(!scene.lines.empty() && scene.lines[0].struck);  // short of its reach: it met something
  fx.lent_hits.clear();
  cl::q3_lent_scene(state, table, fx, 1500, {}, {}, scene, holograms);
  CHECK(scene.effects.size() == 1 && !scene.effects[0].fresh);
  CHECK(scene.lines.empty());
  cl::q3_lent_scene(state, table, fx, 2100, {}, {}, scene, holograms);
  CHECK(scene.effects.empty());
}

TEST(lent_rail_has_its_core_and_its_strike) {
  const cl::Q3LentTable table = cl::q3_lent_table(kNames);
  cl::Q3LentState state;
  cl::Q3Scene scene;
  std::vector<size_t> holograms;
  cl::FxFrame fx;
  cl::LentHit rail{.kind = cl::LentHit::Kind::rail, .own = true, .entity = 1, .end = {90, 0, 0}};
  rail.normal = {-1, 0, 0};
  fx.lent_hits = {rail};
  cl::q3_lent_scene(state, table, fx, 1000, {}, {}, scene, holograms);
  CHECK(scene.effects.size() == 2);
  CHECK(scene.effects[1].weapon == gc::kQ3Railgun && scene.effects[1].facing.x == -1);
  CHECK(scene.effects[1].colour[2] == 1);  // blue, not the black no one would see
  // Ended in the open: the core alone.
  state = {};
  fx.lent_hits[0].normal = {};
  cl::q3_lent_scene(state, table, fx, 2000, {}, {}, scene, holograms);
  CHECK(scene.effects.size() == 1);
}

TEST(lent_hand_is_the_viewers_own_figure) {
  const cl::Q3LentTable table = cl::q3_lent_table(kNames);
  cl::Q3LentState state;
  cl::Q3Scene scene;
  std::vector<size_t> holograms;
  cl::FxFrame fx;
  fx.lent_hand.model = kNames[3];
  fx.lent_hand.drawn = true;
  fx.lent_hand.velocity = {320, 0, 0};
  cl::q3_lent_scene(state, table, fx, 1000, {0, 0, 24}, {0, 90, 0}, scene, holograms);
  CHECK(scene.figures.size() == size_t(1));
  CHECK(scene.figures[0].own);
  CHECK(scene.figures[0].weapon == int(gc::kQ3RocketLauncher));
  CHECK(!scene.figures[0].firing);
  // The weapon's coloured parts are in a new player's first colour, blue.
  CHECK(scene.figures[0].glow[0] == 0 && scene.figures[0].glow[1] == 0);
  CHECK(scene.figures[0].glow[2] == 255);
  fx.lent_hand.shot_ms = 20;
  fx.lent_hand.shot_stamp = 3;
  cl::q3_lent_scene(state, table, fx, 1050, {0, 0, 24}, {0, 90, 0}, scene, holograms);
  CHECK(scene.figures[0].firing);
  CHECK(scene.figures[0].shot_stamp == 3);
  CHECK(scene.figures[0].bob_cycle != 0);  // he runs: it sways

  // The hands stand still, kick through their shot, and come to rest again.
  cl::LentHand hand;
  const cl::Q3LentHands still = cl::q3_lent_hands(hand);
  hand.shot_ms = 100;
  CHECK(cl::q3_lent_hands(hand).frame != still.frame);
  hand.shot_ms = 5000;
  CHECK(cl::q3_lent_hands(hand).frame == still.frame);
  hand.lowered = 0.5f;
  CHECK(cl::q3_lent_hands(hand).frame != still.frame);
}

TEST(a_lent_weapon_is_not_lowered_by_a_wide_screen) {
  // A height of 73.74 degrees is 90 across at 4:3, whatever a wide screen shows beside it.
  CHECK(gc::q3_held_drop(cl::q3_lent_fov(73.739795f)) > -1e-3f);
  // A player who asks for 110 across still sees the weapon lowered.
  CHECK(std::abs(gc::q3_held_drop(cl::q3_lent_fov(93.93f)) + 4.0f) < 0.01f);
}

// A campaign's program throws blood itself, in drops: on the player's aim it is his lent weapon's,
// off it or on his own body it stays the played game's.
TEST(a_campaigns_blood_is_the_lent_weapons_where_the_player_aims) {
  struct Drawer : cl::WorldThings {
    ge::bsp::app::MeshRoom room() const override { return {}; }
    cl::ThingsDrawn frame(const cl::ThingsFrame&) override { return {}; }
    bool stood_in() const override { return false; }
  } drawer;
  cl::FxScene l;
  l.campaign = true;
  l.own = 1;
  l.me.entity = 1;
  l.bodies = {{1, {0, 0, 0}, true}};
  cl::FxState s;
  s.lent = &drawer;
  cl::FxFrame out;
  cl::Effect e;
  e.kind = cl::EffectKind::blood;
  e.code = -1;
  e.count = 60;
  e.at = {200, 0, 22};
  CHECK(cl::take_lent_hit(l, s, e, {0, 0, 22}, 1, out));
  CHECK(out.lent_hits.size() == 1 && out.lent_hits[0].kind == cl::LentHit::Kind::blood);
  CHECK(out.lent_hits[0].own && out.lent_hits[0].count == 3 && out.lent_hits[0].entity == 0);
  e.at = {0, 200, 22};  // a monster's shot elsewhere
  CHECK(!cl::take_lent_hit(l, s, e, {0, 0, 22}, 1, out));
  e.at = {10, 0, 10};  // the player's own body
  CHECK(!cl::take_lent_hit(l, s, e, {0, 0, 22}, 1, out));
  CHECK(out.lent_hits.size() == 1);
}

// Quake II's rules hold a lent lightning gun's line, which its reader hands over as a named trail:
// it is the bolt every lightning gun sends, drawn by the lender in the classic look and by the
// shared beam above it.
TEST(quake_twos_held_line_is_the_lent_bolt) {
  struct Drawer : cl::WorldThings {
    ge::bsp::app::MeshRoom room() const override { return {}; }
    cl::ThingsDrawn frame(const cl::ThingsFrame&) override { return {}; }
    bool stood_in() const override { return false; }
  } drawer;
  cl::FxScene l;
  l.own = 1;
  cl::FxState s;
  cl::Effect e, bolt;
  e.kind = cl::EffectKind::named_trail;
  e.name = "te_heatbeam";
  e.entity = 1;
  e.end = {400, 0, 0};
  CHECK(!cl::lent_bolt(l, s, e, bolt));  // the played game's own heat beam
  s.lent = &drawer;
  CHECK(cl::lent_bolt(l, s, e, bolt));
  CHECK(bolt.kind == cl::EffectKind::beam && bolt.entity == 1 && bolt.end.x == 400);
  cl::FxFrame out;
  CHECK(cl::take_lent_hit(l, s, bolt, {0, 0, 22}, 1, out));
  CHECK(s.lent_bolts.size() == 1);
  s.on.beams = true;
  CHECK(!cl::take_lent_hit(l, s, bolt, {0, 0, 22}, 2, out));
  e.name = "te_monster_heatbeam";
  CHECK(!cl::lent_bolt(l, s, e, bolt));
}

// Rules that tell their shots by name leave nothing to work out: the word's weapon is drawn, a
// blast with no missile seen in flight too, and what comes with no word is the played game's.
TEST(a_told_shot_is_drawn_by_its_word) {
  struct Drawer : cl::WorldThings {
    ge::bsp::app::MeshRoom room() const override { return {}; }
    cl::ThingsDrawn frame(const cl::ThingsFrame&) override { return {}; }
    bool stood_in() const override { return false; }
  } drawer;
  cl::FxScene l;
  l.own = 1;
  cl::FxState s;
  s.lent = &drawer;
  cl::FxFrame out;
  cl::Effect untold;
  untold.kind = cl::EffectKind::impact;
  untold.at = {200, 0, 22};
  CHECK(cl::take_lent_hit(l, s, untold, {0, 0, 22}, 1, out));  // nothing told yet: worked out
  out.lent_hits.clear();
  cl::Effect e = untold;
  e.told = {.weapon = gc::kQ3Shotgun, .way = {-1, 0, 0}, .round = {}};
  CHECK(cl::take_lent_hit(l, s, e, {0, 0, 22}, 1, out));
  CHECK(cl::take_lent_blast(l, s, {50, 0, 0}, {.weapon = gc::kQ3Bfg, .way = {0, 0, 1}, .round = {}},
                            out));
  CHECK(!cl::take_lent_hit(l, s, untold, {0, 0, 22}, 1, out));
  CHECK(!cl::take_lent_blast(l, s, {50, 0, 0}, {}, out));
  CHECK(out.lent_hits.size() == 2);
  cl::Q3LentState state;
  cl::Q3Scene scene;
  std::vector<size_t> holograms;
  cl::q3_lent_scene(state, cl::q3_lent_table(kNames), out, 1000, {}, {}, scene, holograms);
  CHECK(scene.effects.size() == 2 && scene.effects[0].weapon == gc::kQ3Shotgun);
  CHECK(scene.effects[0].facing.x == -1 && scene.effects[1].weapon == gc::kQ3Bfg);
}
