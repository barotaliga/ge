// WHAT THE ENGINE DRAWS IN PLACE OF A PACK FILE: the classic pack's effects that a modern
// effect of the engine's replaces (a sprite explosion, a flame drawn as a flickering model),
// stated once here. The models stage writes them as `replaced.txt` in the cache, one line a
// row, so the renderer that reads the cache (row M41c) draws the engine's effect where the map
// or the game asks for the pack's file, and an agent sees why. Shooter's Edge's window reads the
// table itself (client/world/world_models.cpp's model kinds, client/effects/world_fx.cpp's
// switches): the explosion sprite, the flare and the bubbles drawn as the engine's under their
// classic-enhance switch, a torch's painted flame left out where the engine's fire burns.
//
// - `effect` is an id the renderer maps to its own effect: `explosion`, `flare` and `bubbles`
//   are the particle effects; `fire.<kind>` is the brush renderer's fire of that kind
//   (`wall_torch`, `large`), the flame and its flickering light.
// - `keep_glowing = false`: the file is still written to the cache, but without its glowing
//   pieces (`drop_glowing`, models.hpp): a torch keeps its stick and cage, and the engine's fire
//   burns where its painted flame was.
// - A sprite listed here is still written (every pack file stays usable); the row says the
//   engine does not draw it by default.
//
// ge:summary The pack's effects the engine replaces with its own: file, effect id, why
// ge:keywords flames_replaced player-flame
// ge:keywords replace effect explosion flare bubbles fire torch flame sprite model glow
// ge:keywords missile monster-shot acid laser lava-ball monster-gun muzzle
// ge:skill classic enhance
// ge:test tests/shooters_edge_enhance_pipeline_test.cpp
#pragma once

#include <algorithm>
#include <string_view>

#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic {

struct Replacement {
  std::string_view path;    // the pack file, as the pack names it
  std::string_view effect;  // the engine's effect drawn in its place
  bool keep_glowing;        // false: the cached model drops its glowing pieces
  std::string_view why;
};

inline constexpr Replacement kReplacements[] = {
    {"progs/s_explod.spr", "explosion", true,
     "a flat sprite; the engine's explosion is a lit, shaded volume with smoke and sparks"},
    {"progs/s_light.spr", "flare", true,
     "a flat sprite; the engine's flare is a lit glow with a light that reaches the walls"},
    {"progs/s_bubble.spr", "bubbles", true,
     "a flat sprite; the engine's bubbles rise, wobble and refract"},
    {"progs/flame.mdl", "fire.wall_torch", false,
     "a painted flame; the engine's fire flickers, lights the room and casts moving shadows"},
    {"progs/flame2.mdl", "fire.large", false,
     "a painted flame; the engine's fire flickers, lights the room and casts moving shadows"},
    // The monsters' shots, drawn as the pack's models with the engine's trail, light and splash
    // round them (Shooter's Edge's app/monster_fx.hpp, `missile.<kind>`).
    {"progs/w_spike.mdl", "missile.acid", true,
     "classic specks; the engine's acid drips, glows green and splashes off the wall"},
    {"progs/k_spike.mdl", "missile.flame", true,
     "classic specks; the engine's fire bolt streams flame and embers and bursts where it lands"},
    {"progs/v_spike.mdl", "missile.void", true,
     "classic specks; the engine's ball is a knot of violet light with motes spiralling off it"},
    {"progs/lavaball.mdl", "missile.lava", true,
     "the rocket's specks; the engine's lava ball burns, smokes and drips molten drops"},
    {"progs/laser.mdl", "missile.laser", true,
     "a bare model; the engine's laser is a streak of red light that lights the walls it passes"},
    {"progs/zom_gib.mdl", "missile.flesh", true,
     "blood specks; the engine's flesh drips dark drops that fall"},
    {"progs/w_ball.mdl", "missile.void", true,
     "a bare model; the engine's ball is a dark knot with violet light in its cracks"},
    {"progs/fireball.mdl", "missile.lava", true,
     "a bare model; the engine's lava ball burns, smokes and drips molten drops"},
    {"models/objects/loogy/tris.md2", "missile.acid", true,
     "a bare model; the engine's acid drips, glows green and splashes off the wall"},
    {"progs/s_light.mdl", "monster.charge", true,
     "a bare model between his claws; the engine's sparks crawl in to a growing light there"},
    // The monsters that fire a gun: the model drawn as it is, with the engine's muzzle fire at its
    // gun when it shoots (a caster's flash stays a light alone).
    {"progs/soldier.mdl", "monster.gun", true,
     "a flash of light; the engine's shotgun fire bursts from the muzzle"},
    {"progs/enforcer.mdl", "monster.gun", true,
     "a flash of light; the engine's gun fire bursts from the muzzle"},
    // Quake II's explosions: its models of a ball of fire and the BFG's burst, each drawn where
    // the engine's blast goes off in their place.
    {"models/objects/r_explode/tris.md2", "explosion", true,
     "a painted ball; the engine's explosion is a lit, shaded volume with smoke and sparks"},
    {"models/objects/explode/tris.md2", "explosion", true,
     "a painted ball; the engine's explosion is a lit, shaded volume with smoke and sparks"},
    {"sprites/s_bfg2.sp2", "explosion", true,
     "a flat sprite; the engine's explosion is a lit, shaded volume with smoke and sparks"},
};

// The row for a pack path; nullptr when the engine draws the file itself.
inline const Replacement* replacement_of(std::string_view path) {
  for (const Replacement& r : kReplacements) {
    if (r.path == path) return &r;
  }
  return nullptr;
}

// Whether a flame the engine's fire would stand for is a player's or a mod's own model: then every
// flame is drawn as its model and the engine lights none.
inline bool flames_replaced(const content::SearchPath& files) {
  return std::ranges::any_of(kReplacements, [&files](const Replacement& r) {
    return !r.keep_glowing && content::stands_for_game_file(files, r.path);
  });
}

}  // namespace ge::classic
