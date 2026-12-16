// A CLASSIC MODEL'S NAME IN THE CACHE, AND ITS GLOWING PIECES: what a game reads of classic
// enhance's models stage (classicenhance/models.hpp writes them): a model's name there, from its
// path in the game's files, the model without the pieces drawn at full brightness (a painted
// flame), which the engine's effects replace, and a figure without what it holds.
//
// ge:summary A classic model's name in the enhanced cache, and the model without its glowing pieces
// ge:keywords models cache model_name drop_glowing glow fullbright flame pieces largest_piece
// ge:keywords unarmed own-body without_reach arms reach
// ge:skill classic
// ge:test tests/shooters_edge_classicenhance_models_test.cpp
#pragma once

#include <string>
#include <string_view>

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

// The model without what reaches forward on its standing frame (the first frame whose name begins
// "stand", else the first): every triangle whose middle there is more than `ahead` in front of
// the origin (+x) and higher than `above` over it. Quake's player holds his arms out to his gun:
// drawn from his own eyes, those arms would cross the view where the held weapon's own hands are.
morph::Model without_reach(const morph::Model& m, float ahead, float above);

}  // namespace ge::classic
