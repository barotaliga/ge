// A CLASSIC MODEL'S NAME IN THE CACHE, AND ITS GLOWING PIECES: what a game reads of classic
// enhance's models stage (classicenhance/models.hpp writes them): a model's name there, from its
// path in the game's files, the model without the pieces drawn at full brightness (a painted
// flame), which the engine's effects replace, and a figure without what it holds.
//
// ge:summary A classic model's name in the enhanced cache, and the model without its glowing pieces
// ge:keywords models cache model_name drop_glowing glow fullbright flame pieces largest_piece
// ge:keywords painted_flash muzzle-flash unarmed own-body without_arms arms reach swinging-arms
// ge:skill classic
// ge:test tests/shooters_edge_classicenhance_models_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "morph/model.hpp"

namespace ge::classic {

// A model's or sprite's name in the cache, from its path in the game's files: the path without
// its first folder and its extension ("progs/armor.mdl" -> "armor").
std::string model_name(std::string_view path);

// The model without its glowing pieces: a piece is a set of triangles joined through shared
// vertices, and it glows when the first skin is fullbright at the middle of at least a quarter of
// its triangles (a painted flame's pieces glow over half; a torch's stick and cage not at all).
// Vertices no triangle uses any more are dropped.
morph::Model drop_glowing(const morph::Model& m);

// The model's largest piece alone (the most triangles joined through shared vertices): a classic
// player figure whose weapons are pieces of their own (Quake's player holds his gun, his axe and
// a flame as three), drawn unarmed as your own body in your eyes (v_body).
morph::Model largest_piece(const morph::Model& m);

// A gun's painted flash: a piece of a figure folded away in the barrel on every frame but the one
// it fires on, where it stands at least three times as long as it usually is and 6 units or more.
// `frame` is that frame (-1: the figure has none), `ahead` the frame shown before it.
struct PaintedFlash {
  int frame = -1, ahead = -1;
  std::vector<uint32_t> vertices;  // the flash's
};
PaintedFlash painted_flash(const morph::Model& m);

// Where a classic figure's arms are, in its model's units (+x ahead, +y to its left, z up):
// `ahead`/`above`: what reaches forward on its standing frame (the first frame whose name begins
// "stand", else the first) more than `ahead` in front of the origin and higher than `above` over
// it (the arms held out to the gun); `side`/`side_above`: what swings out more than `side` to
// either side of the origin and higher than `side_above` over it on any frame it stands, runs or
// walks in (a name holding "stand", "stnd", "run" or "walk": the arms at the sides, swinging as
// he runs). The torso stays inside both on those frames; arms leave it on one or another.
struct ArmsCut {
  float ahead = 0, above = 0;
  float side = 0, side_above = 0;
};

// The model without its arms (`ArmsCut`): every triangle whose middle is outside the torso on one
// of those frames goes. Drawn from his own eyes (v_body), arms held out would cross the view
// where the held weapon's own hands are, and arms swinging at the sides flicker at the edges of
// the view as he runs.
morph::Model without_arms(const morph::Model& m, const ArmsCut& cut);

}  // namespace ge::classic
