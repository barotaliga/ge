// The effect loop's game modules (world_fx.hpp's FxModule): a game's row by its id, else none.
//
// ge:summary The effect loop's game module hooks: a game's row by id, else ones that answer false
// ge:keywords fx-module fx_of fx_modules no-module se_games modular-build
// ge:skill render shooter
// ge:test tests/shooters_edge_q2_pack_fx_test.cpp
#include <span>
#include <string_view>

#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace {

// No module's effects: each answers that the effect is not its own.
const FxModule kNoFx = {
    .id = "",
    .named_fx = [](FxState&, const Effect&, const double*, bool, double, FxFrame&) {},
    .named_trail = [](const FxScene&, FxState&, const Effect&, const double*, const double*, double,
                      FxFrame&) { return false; },
    .place_bubbles = [](FxState&, int, double, FxFrame&) {},
    .model_fx = [](FxState&, int, const sh::Vec3f&, const sh::Vec3f&, double) {},
    .pack_hit = [](FxState&, int, const double*, const double*, double, FxFrame&) { return false; },
    .named_pack_hit = [](FxState&, const Effect&, const double*, double,
                         FxFrame&) { return false; },
    .classic_blast = [](FxState&, int, const sh::Vec3f&, const double*, bool, double,
                        FxFrame&) { return false; },
    .cable = [](FxState&, const Effect&, double) { return false; },
    .beam = [](FxState&, const Effect&, bool, double) { return false; },
    .held_line = [](FxState&, const Effect&, double) { return false; },
    .pack_point = [](FxState&, const Effect&, const double*, double, FxFrame&) { return false; },
    .named_beam = [](FxState&, const Effect&, bool, double) { return false; },
    .draw_model_fx = [](FxState&, int, const PlayerState&, int, double, FxFrame&) {},
    .sustains = [](FxState&, double, FxFrame&) {},
    .mark_fx = [](FxState&, const Missile&, bool, const double*, const double*, double,
                  FxFrame&) {},
    .effect = [](FxStage, const FxHit&, FxState&, double, FxFrame&) { return false; },
    .blast_says = [](const FxState&, const FxScene&, int, BlastSays&) {},
    .lights_say = [](const FxState&, LightsSay&) {},
    .blast_age = [](const FxState&, double age) { return age; },
    .muzzle_age = [](const FxState&, double age) { return age; },
    .flight = [](FlightStage, const FxScene&, FxState&, const Missile&, const double*,
                 const double*, double, FxFrame&) { return false; },
    .piece_trail = [](FxState&, const Placed&, const double*, const double*, int&,
                      FxFrame&) { return false; },
    .scene_fx = [](const FxScene&, FxState&, double, double, FxFrame&) {}};

}  // namespace

const FxModule& no_fx() { return kNoFx; }

const FxModule& fx_of(std::string_view id) {
  for (const FxModule* m : fx_modules())
    if (id == m->id) return *m;
  return kNoFx;
}

const FxModule& fx_of(const ClientModule* m) {
  if (m != nullptr) return fx_of(std::string_view(m->id));
  for (const FxModule* row : fx_modules())
    if (row->of_programs) return *row;
  return kNoFx;
}

const FxModule& fx_named_by(std::string_view name) {
  const size_t cut = name.find('_');
  return cut == std::string_view::npos ? kNoFx : fx_of(name.substr(0, cut));
}

}  // namespace shooters_edge::client
