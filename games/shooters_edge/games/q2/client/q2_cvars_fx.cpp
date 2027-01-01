// Quake II's effect switches as settings (q2_cvars.hpp): each switch of
// shooters_edge/classic/app/q2_fx_switches.hpp a cvar bound to it.
//
// ge:summary Quake II's effect switches as cvars: muzzle flashes, footsteps, ambience, markers
// ge:keywords q2 game-cvars add_q2_fx_cvars fx-switches
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/games/q2/client/q2_cvars_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q2_cvars;

namespace detail::q2_cvars {

// Quake II's effect switches (shooters_edge/classic/app/q2_fx_switches.hpp) on `v`, bound to `x`.
void add_q2_fx_cvars(con::Cvars& v, ge::classic::Q2FxSwitches& x) {
  v.bind({.name = "cl_muzzleflashes",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether fire shows at the guns of other players and monsters as they shoot.",
          .kind = con::CvarKind::boolean,
          .values = "1: it shows (the default); 0: only their light"},
         &x.muzzle_models);
  v.bind({.name = "cl_footsteps",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether you hear the players' footsteps.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: you do (the default); 0: none; 2: the same as 1, the game's own four "
                    "steps",
          .related = "g_footsteps"},
         &x.footsteps);
  v.bind({.name = "s_ambient",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Which of the sounds that go round and round as things move are heard.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 3,
          .values = "1: all of them (the default); 0: none; 2: only those of a thing you can "
                    "see; 3: only your own",
          .related = "al_merge_looping"},
         &x.ambient);
  v.bind({.name = "al_merge_looping",
          .fallback = "1",
          .help = "Whether many things making the same looping sound are heard as one sound, so "
                  "they are not louder together than the game meant.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: merged, except with headphone sound (the default); 0: each heard on its "
                    "own; 2: always merged",
          .related = "s_ambient"},
         &x.merge_looping);
  // The picture as the game draws it (no setting): its specks grown with depth from round
  // dots, its models lit twice over, its players leaning its way, a flash's edge soft.
  x.part_scale = 2;
  x.part_shape = 0;
  x.double_light = true;
  x.roll_hack = true;
  x.dlight_falloff = 1;
}

}  // namespace detail::q2_cvars

}  // namespace shooters_edge::client
