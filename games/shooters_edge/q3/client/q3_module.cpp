// Quake III Arena's row of the client's game module table (client/client_module.hpp): what the
// shared client asks the game. Today its recordings: one begun by its first bytes and read frame
// by frame into the shared demo state (q3_demo_play.hpp).
//
// ge:summary Quake III Arena's client module row: its recordings for the shared demo reader
// ge:keywords q3 client-module q3_client_module demo_begin demo_next dm_68 recording-extension
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_play_test.cpp
#include <span>

#include <map>
#include <span>
#include <string_view>

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q3/client/q3_adapter.hpp"
#include "shooters_edge/q3/client/q3_cvars.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/q3/client/q3_demo_play.hpp"
#include "shooters_edge/q3/client/q3_game_screen.hpp"
#include "shooters_edge/q3/client/q3_obituary.hpp"
#include "shooters_edge/q3/client/q3_skies.hpp"
#include "shooters_edge/q3/server/q3_lent_wear.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace shooters_edge::client {

namespace {

bool demo_begin(std::span<const uint8_t> bytes, Demo& out) {
  if (!is_q3_demo(bytes)) return false;
  q3_play_begin(out);
  return true;
}

// The frame's scene and each client's look, for the drawer of the game's things.
FrameThings frame_things(const DemoState& s) {
  const Q3DemoView* view = q3_demo_view(s);
  if (view == nullptr) return {};
  return {.q3 = &view->scene,
          .figures = s.figure_keys,
          .skins = s.skins,
          .material_swaps = view->material_swaps};
}

// One of ours in the slot of the weapon held (server/q3_worn_arms.hpp): its place in our held set.
int q3_demo_weapon(const DemoState& s) {
  const int32_t held = s.stats[kStatActiveWeapon];
  if (held <= 0 || held >= ge::classic::kQ3WeaponCount) return 0;
  const std::string_view ours = server::kQ3WearsOwn.own[size_t(held)];
  for (int w = 0; w < view::kWeapons; ++w)
    if (ours == view::weapon_look(static_cast<view::Weapon>(w)).name) return w;
  return 0;
}

// Another game's lent things in Quake III Arena's places (server/q3_lent_wear.hpp).
const profiles::RemixArms* lent_arms(std::string_view items) {
  const server::Q3Wear* wear = server::q3_lent_wear(items);
  if (wear == nullptr) return nullptr;
  static std::map<const server::Q3Wear*, profiles::RemixArms> made;
  return &made.try_emplace(wear, profiles::RemixArms{.played = "q3", .items = wear->id})
              .first->second;
}

}  // namespace

extern const ClientModule q3_client_module;
const ClientModule q3_client_module{
    .id = "q3",
    .demo_unwrap = &Q3DemoEyes::unwrap,
    .demo_begin = &demo_begin,
    .demo_next = &next_q3,
    .demo_follow = &Q3DemoEyes::follow,
    .live_eye = &Q3DemoEyes::live_eye,
    .effects_frame = &q3_effects_frame,
    .adapter = &q3_adapter,
    .sky_rows = &q3_sky_rows,
    .demo_weapon = &q3_demo_weapon,
    .lent_arms = &lent_arms,
    .frame_things = &frame_things,
    .view_between = &q3_view_between,
    .view_late = &q3_view_late,
    .make_screen = &make_q3_screen,
    .add_cvars = &add_q3_cvars,
    .obituaries = &q3_obituaries,
};

}  // namespace shooters_edge::client
