// THROWN FIRE AND SEEKING BOLTS DRAWN BY THE ENGINE (docs/rendering.md § Thrown fire, § Seeking
// bolts): what `ge::particles` works out (particles/thrown_fire.hpp, seeking_bolt.hpp) made into
// draws of passes the frame already has, so a game of its own needs no pass, picture or shader.
//
// - THE FIRE is sprites, all added light: a billow one frame of THE FILM (`fire_film`, a burst of
//   burning gas made at load: white-hot, then orange tongues, then a few red ones), the two frames
//   nearest its place in the film mixed; a strip a run of soft discs along its line, close enough
//   to read as one. A billow is drawn a little toward the eye (`lift`) and as much smaller, so a
//   wall it burns against does not cut it in a straight line.
// - A BOLT is the beams' pass's channel (render/beams.hpp): every strand's lengths as segments of
//   one shape, so all of a source's bolts are one beam draw.
// - THE LIGHTS: a stream's hearts, a source's root and the places its bolts end, as LocalLights.
//
// ge:summary Thrown fire as sprites with a film made at load, seeking bolts as beams, their lights
// ge:keywords render flamethrower thrown-fire film fire_film fire_sprites fire_lights billow jet
// ge:keywords lightning tesla seeking-bolt bolt_beam bolt_lights blackbody procedural-fire
// ge:skill render
// ge:test tests/render_thrown_look_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "particles/seeking_bolt.hpp"
#include "particles/thrown_fire.hpp"
#include "render/beam.hpp"
#include "render/lights.hpp"
#include "render/sprites.hpp"

namespace ge::render {

// The film: `frames` pictures `px` texels a side, their origin the middle, for the sprites' `add`.
std::vector<SpriteFrame> fire_film(uint32_t frames = 24, uint32_t px = 64);

struct FireSprites {
  uint32_t film = 0, film_frames = 24;  // where the film's frames begin, and how many
  uint32_t disc = 24;                   // a glow_disc_frame
  uint32_t film_px = 64, disc_px = 64;
  float glow = 0.5f;      // a billow's light, times a white face's
  float jet_glow = 1.2f;  // the jet's in its middle
  float pilot_glow = 0.5f;
  float lift = 0.3f;  // toward the eye, a share of the billow's size
  float jet_rgb[3] = {1.0f, 0.62f, 0.22f};
  float pilot_rgb[3] = {0.12f, 0.35f, 1.0f};
};
// This frame's fire as sprites, added to `out`. `metres`: one of the drawn fire's units.
void fire_sprites(const ge::particles::FireDrawn& fire, const FireSprites& look,
                  const double eye[3], double metres, std::vector<SpriteDraw>& out);

// A stream's lights into `out` (at most its size), `candela` a metre of burning size.
int fire_lights(std::span<const ge::particles::FirePart> parts, double metres, double candela,
                uint32_t seed, std::span<LocalLight> out);

// A source's bolts as one beam's channel. `width`: the bolt look's own, which the beam look's core
// and glow stand for; `level` its light.
void bolt_beam(const ge::particles::BoltDrawn& bolts, const double origin[3], float width,
               float level, BeamShape& out);
// The light at the source and at each mark's end, off the beam look's candela, into `out`.
int bolt_lights(const BeamLook& look, const double from[3],
                std::span<const ge::particles::BoltMark> marks, std::span<LocalLight> out);

}  // namespace ge::render
