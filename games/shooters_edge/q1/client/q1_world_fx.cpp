// Quake's row of the effects' module table (client/world_fx.hpp's FxModule): what only Quake
// draws in the shared effect loop. Its enhanced looks are the shared set every game remixes, so
// its row holds just the mission packs' coloured blast (an explosion of code 12): its run of
// palette shades thrown as specks, a mod's scripted `explosion2` in their place when it has one,
// and its light with no ball or sprite.
//
// ge:summary Quake's effects row: the mission packs' coloured blast (explosion code 12)
// ge:keywords q1-effects fx-module q1_fx_module explosion2 te_explosion2 mission-pack-blast
// ge:skill render shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_fx.hpp"

namespace shooters_edge::client {

namespace {

namespace fx = shooters_edge::effects;

constexpr double kUp[3] = {0, 1, 0};  // the scripted blast's way

bool q1_effect(FxStage stage, const FxHit& h, FxState& s, double t, FxFrame& out) {
  if (stage != FxStage::blast || h.e.kind != EffectKind::explosion || h.e.code != 12) return false;
  if (!throw_scripted(s, "explosion2", h.p, kUp, 1, -1e9, t, out))
    fx::explosion2(h.p, h.e.colour, h.e.count, s.seed++, s.palette, &out.births);
  s.lit.push_back({engine_point(h.e.at), t, h.e.at, true});  // its light, no sprite
  return true;
}

}  // namespace

extern const FxModule q1_fx_module;
const FxModule q1_fx_module = [] {
  FxModule row = no_fx();  // every other effect answers "not its own"
  row.id = "q1";
  row.effect = &q1_effect;
  row.body_sounds = {
      .thud = "zombie/z_fall.wav", .wet = "zombie/z_miss.wav", .clatter = "weapons/tink1.wav"};
  return row;
}();

}  // namespace shooters_edge::client
