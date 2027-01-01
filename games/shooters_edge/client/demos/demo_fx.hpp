// WHAT A DEMO THROWS INTO THE WORLD: a played recording's (or a joined server's, read as a live
// demo) temporary entities and missiles, kept the way the effects (world_fx.hpp) read a listen
// server's, so a demo and a joined game draw the same explosions, trails, hits, blood, splashes
// and beams as a game played here.
//
// - EVERY ONE THIS LEVEL, IN ORDER: each frame's temporary entities (DemoState::effects) are
//   appended; an explosion's point goes to `explosions`, the rest to `effects` as the listen
//   server's `Effect`s (a gunshot's kind is the hit). A new level (DemoState::levels moved)
//   empties both, which the effects read as a new map.
// - THE MISSILES IN FLIGHT: an entity drawn this frame whose model is the rocket's, the grenade's
//   or a spike's (by its precache name; the recording carries no classname), the others left out
//   of the trails.
//
// ge:summary A demo's temporary entities and missiles kept for the effects, as a listen server's
// ge:keywords demo-fx demo-effects temp-entity explosion trail missile rocket grenade spike
// ge:keywords demo_fx_frame effect_of joined-server-effects playdemo timedemo
// ge:skill shooter render
// ge:test tests/shooters_edge_demo_test.cpp
#pragma once

#include <cstdint>
#include <limits>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/client/figures/own_body.hpp"
#include "shooters_edge/client/listen/campaign_view.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/warps.hpp"

namespace shooters_edge::client {

struct DemoFx {
  int levels = -1;                    // the level these are of (DemoState::levels)
  std::vector<sh::Vec3f> explosions;  // every one this level, in order
  std::vector<uint8_t>
      explosion_codes;  // Quake II's: each one's kind byte (world_fx.hpp's FxScene)
  std::vector<ToldWord> explosion_told;  // another game's told blasts (FxScene's)
  std::vector<Effect> effects;           // every other temporary entity this level, in order
  std::vector<Missile> missiles;         // in flight this frame
  std::vector<HookSeen> hooks;  // the grapples' hooks this frame, where they are told as his
  // A game's own blasts (ClientModule::effects_frame) taken up to this time on its scene's
  // clock (ms), so a scene shown over several frames gives each blast once.
  int32_t game_taken_ms = std::numeric_limits<int32_t>::min();
  // And each shooter's last shot taken (entity to the shot's stamp), so a shot gives its cases
  // once.
  std::unordered_map<int32_t, int32_t> game_shots;
  // The scene's time each player's held beam was last sent (a game's lines, sent anew each frame).
  std::unordered_map<int32_t, int32_t> game_beams;
  std::unordered_map<int32_t, int32_t> game_alight;  // when each burning body's flames were sent
  std::unordered_map<int32_t, int32_t> game_saws;    // when each saw held to a wall last bit it
  // The scene's time each flying shot was last seen (a game's missiles, for the stretch each
  // flew since: its bubbles under water).
  std::unordered_map<int32_t, int32_t> game_flown;
  // Each worn bolt in flight: when it was last seen on the scene's clock, and whether it streaks.
  struct GameBolt {
    int32_t seen_ms = 0;
    bool streak = false;
  };
  std::unordered_map<int32_t, GameBolt> game_bolts;
  // A game whose players are its own figures, not entities (ClientModule::effects_frame): each one
  // this frame (`entity` 1 up) and the viewer's own (0: none), and the warps its own events began
  // this frame (a player's arrival or departure where the game says, never one read off where
  // its figures come and go: they come into view and leave it); with `game_figures_on` false
  // the recording's player entities are read and watched instead.
  struct GameFigure {
    int entity = 0;
    sh::Vec3f origin;  // map units
    float yaw = 0;
    bool alive = false;
  };
  std::vector<GameFigure> game_figures;
  std::vector<Warp> game_warps;  // `t0` unset: they begin on the frame that takes them
  int game_own = 0;
  bool game_figures_on = false;
  // The game whose weapons the frame's players wear and whose effects those are ("q1", "q2");
  // empty: the game's own.
  std::string_view game_wear;
  bool draw_own = false;  // the tracked player's figure drawn too (cam_thirdperson)
  int own_steps = 0;      // the footsteps the game sounded for the player whose eyes these are
  float own_alpha = 1;    // the share of that figure shown (cam_chase's fade near a wall)
  OwnBodyCut body{};      // his own body seen from his eyes (v_body), drawn cut at the neck
};

// The listen server's form of a demo's temporary entity (not an explosion: those are points).
Effect effect_of(const DemoEffect& e);
// What a model by its precache name flies as: a rocket, a grenade, a spike; false: none of them.
bool missile_model(std::string_view name, Missile& kind);
// `s`'s frame (or frames: a joined server's step) added to `fx`.
void demo_fx_frame(const DemoState& s, DemoFx& fx);
// The missiles of a frame read, put where `drawn` has them: a picture between two frames of a
// recording draws its models there, and a trail and a flame laid at the newest frame's place
// would go a step at a time beside a model that glides.
void demo_missiles_at(const DemoState& drawn, DemoFx& fx);

}  // namespace shooters_edge::client
