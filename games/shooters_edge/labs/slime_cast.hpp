// THE SLIME AND WHAT IS THROWN IN IT, staged on a real map's pool and drawn by the window's own
// frame (client/world/world_draw.hpp, the modern look), whatever game the map is of: an item
// dropped in, a gib, a body, then a rail shot through the surface and a rocket's blast on it;
// pictures at the moments each goes in and after, an animated film, how much of the picture each
// changed against the same pool left alone, and what is heard of it (client/sound/acid_ear.hpp) as
// a WAV and its meter.
//
//   SlimeStage s;                       // the game's own: its files, its adapter, its models
//   s.place = [&](const SlimeCast& c, double t, cl::FxFrame& fx) { ... };  // c's things where
//   film_slime(lab, files, s);          //   they are at this moment, into the frame
//
// The same cast in a map's lava (`lava`): its crust breaking, its drops, its sound (lava_ear.hpp).
//
// ge:summary Lab helper: an item, a gib, a body, a rail and a blast in a real map's slime, filmed
// ge:keywords lab slime acid slime_cast film_slime corpse gib item rail blast real-map film wav
// ge:skill labs shooter water
#pragma once

#include <functional>
#include <span>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::labs {

// A thing let fall into the pool (map units).
struct SlimeFall {
  double at_s = 0;           // when it is let go
  float x = 0, y = 0;        // over where
  float drop = 64;           // from how high over the surface
  float rest = 0;            // where its origin comes to rest, over the surface (below 0: under)
  ge::shooter::Vec3f now{};  // its origin this frame
  bool there = false;        // let go already
};

// A shot through the surface or a blast on it (map units).
struct SlimeShot {
  double at_s = 0;
  ge::shooter::Vec3f from{}, to{};
  bool there = false;  // fired already
};

// The cast this frame, and `rt` seconds into it.
struct SlimeCast {
  double rt = 0;
  SlimeFall item, gib, body;
  SlimeShot rail, rocket;
  // The one who runs to and fro through the pool (SlimeStage::runner; no other thing is there
  // then): his feet on its floor, and which way he runs, degrees.
  bool runs = false;
  ge::shooter::Vec3f runner{};
  float runner_yaw = 0;
};

struct SlimeStage {
  std::string id;     // the shots' names begin with it
  bool lava = false;  // the map's lava in place of its slime
  std::string game;   // "Quake", for the captions
  std::string map;
  const client::GameAdapter* adapter = nullptr;
  std::vector<std::string> models;   // the model list: 0 none, 1 the map, then the game's
  std::vector<std::string> figures;  // the figures a game draws itself ("model/skin")
  // How far over its floor each one's model has its origin, so it lies half in (units).
  float item_rest = -4, gib_rest = 0, body_rest = 0;
  float wade = 22;    // how deep the pool must be along the cast (find_walk), units
  float side = 40;    // and how far either side of it
  bool near = false;  // the walk only by `spot` (a pool under a grate shows little)
  float spot[2] = {0, 0};
  bool own_shots = false;  // `place` draws the rail and the rocket too: the game keeps its own
  std::string item_what = "an armour just gone in";
  bool runner = false;  // someone running through it in place of all that falls in
  // Puts the cast's things into the frame `fx` drawn at `t`, s.
  std::function<void(const SlimeCast& cast, double t, client::FxFrame& fx)> place;
};

// Films `stage` on its map's slime at the lab's `width` and `height`; `cvars` as the console takes
// them. False when it failed (told the lab) or there is no GPU (noted).
bool film_slime(ge::lab::Lab& lab, const client::SearchPath& files, const SlimeStage& stage);

}  // namespace shooters_edge::labs
