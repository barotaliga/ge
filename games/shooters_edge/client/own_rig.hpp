// A FIGURE OF OUR OWN FALLS ON ITS OWN SKELETON (v_ragdoll): a player figure built for the game
// (classic/own_figure.hpp) knows its bones, so its limp body needs none derived from its frames
// (ragdoll_rigs.hpp). The engine's human skeleton (ragdoll/anatomy.hpp: joints, bones, masses, a
// body's ranges) laid on the figure's own joints:
//
// - JOINTS where the figure's bones turn, in the frame it stands in (`stand1`); each vertex rigid
//   with the limb that holds it the most.
// - WHAT IT HOLDS changes places through the frames (a gun in the hand, on the back, let go), so it
//   takes no part in laying the bones: `own_pieces` names its vertices, `figure_body`
//   (ragdoll_rigs.hpp) gives each piece to the limb it is nearest as the body falls, and it is
//   kept out of the floor (ragdoll_held.hpp).
// - RANGES the template's, widened to every angle the 143 frames reach at a joint; knees and elbows
//   fold the way they bend in the frame at rest.
//
// ge:summary v_ragdoll: a player figure of our own falls on the skeleton it was built with
// ge:keywords ragdoll own_rig own-figure skeleton rig warden player-model anatomy limp gun axe
// ge:skill shooter classic
// ge:test tests/shooters_edge_own_rig_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/client/ragdoll_rigs.hpp"

namespace ge::morph {
struct Model;
}
namespace ge::classic {
struct OwnFigure;
}

namespace shooters_edge::client {

// The rig of `model`, the whole of `figure` or its body without what it holds, ready at once. Not
// valid for a model that is neither.
RigLater own_rig(const ge::classic::OwnFigure& figure, const ge::morph::Model& model);

// The piece each vertex of `model` is in: 0 the body, 1 the gun, 2 the axe. Empty for a model that
// holds neither.
std::vector<uint8_t> own_pieces(const ge::classic::OwnFigure& figure,
                                const ge::morph::Model& model);

}  // namespace shooters_edge::client
