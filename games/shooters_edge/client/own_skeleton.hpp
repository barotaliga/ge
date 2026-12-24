// A FIGURE OF OUR OWN FALLS ON ITS OWN BONES (v_ragdoll): a player figure built for the game
// (classic/own_figure.hpp) knows its joints in every frame, so its fallen body needs no marks: the
// same parts a marked man has, laid between its own joints in the frame it stands in (`stand1`).
// What it holds and carries (the gun in its right hand, the axe on its back) is gear by the piece
// of the mesh it is, so it never bends with the flesh and is let go of when he falls.
//
// ge:summary v_ragdoll: the bones of a player figure of our own, from the skeleton it is built with
// ge:keywords ragdoll own_skeleton own-figure skeleton warden player-model makeup gun axe gear
// ge:skill shooter classic
// ge:test tests/shooters_edge_own_skeleton_test.cpp
#pragma once

#include <cstdint>

#include "ragdoll/skeleton.hpp"

namespace ge::morph {
struct Model;
}
namespace ge::classic {
struct OwnFigure;
}

namespace shooters_edge::client {

// The bones of `model`, the whole of `figure` or its body without what it holds, in a body's frame
// (fallen_makeup.hpp), marked in frame `marked`. False for a model that is neither.
bool own_skeleton(const ge::classic::OwnFigure& figure, const ge::morph::Model& model,
                  ge::ragdoll::Skeleton& out, int32_t& marked);

}  // namespace shooters_edge::client
