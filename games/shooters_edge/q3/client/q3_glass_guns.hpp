// Quake III Arena's OWN GUNS AS HELD MODELS, for the glass a held gun turns to while its holder is
// invisible (r_viewmodel_cloak, client/held_cloak.hpp). The game draws the gun in its player's
// hands itself, among its other models, by its materials; the glass is a look of the engine's held
// model. So each gun is joined here into one held model, and the game's drawer says every frame
// where the gun it left out would have stood (`q3_gun_placement`):
//
//   std::vector<ge::viewmodel::HeldModel> guns;
//   if (q3_glass_guns(files, guns)) ...                       // guns[weapon], once at load
//   placement = q3_gun_placement(gun_place, eye, view);       // a frame
//
// - **A place a weapon number** (none at 0, an empty model where the files hold no such gun), the
//   gun's own origin at the held frame's, its barrel hung on its tag.
// - **A barrel that turns** is kept at kQ3BarrelTurns places round its axis, a frame each;
//   `q3_barrel_frames` picks the two a turn falls between.
// - **Strips along the sharp edges** (`q3_edge_strips`): glass is read by the thin lines of light
//   its bevels catch, and these guns' few flat faces have none, so on a dark floor they were gone.
//   A strip rounds each sharp edge over a twentieth of a unit on each side.
//
// ge:summary Quake III Arena's own guns joined as held models, for the glass of an invisible player
// ge:keywords q3_glass_guns q3_gun_placement q3_barrel_frames glass-gun invisibility cloak
// ge:keywords r_viewmodel_cloak see-through held-weapon barrel-spin edge-strips bevel crease
// ge:skill held-weapons morph
// ge:test tests/shooters_edge_q3_glass_guns_test.cpp
#pragma once

#include <vector>

#include "morph/tags.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "viewmodel/held.hpp"
#include "viewmodel/place.hpp"

namespace shooters_edge::client {

inline constexpr int kQ3BarrelTurns = 16;

// Every weapon's gun the files hold, by weapon number (Team Arena's too). False: none of them.
bool q3_glass_guns(const ge::classic::content::SearchPath& files,
                   std::vector<ge::viewmodel::HeldModel>& out);

// A narrow rounded strip added along every edge of `gun` whose two sides meet at 35 degrees or
// more, in every frame.
void q3_edge_strips(ge::viewmodel::HeldModel& gun);

// A gun standing at `gun` (map units) in the view from `eye` along `view`.
ge::viewmodel::Placement q3_gun_placement(const ge::morph::TagPose& gun, ge::shooter::Vec3f eye,
                                          const ge::shooter::ViewAxes& view);

// The frames a gun whose barrel has turned `degrees` is drawn between.
void q3_barrel_frames(float degrees, int& a, int& b, double& t);

}  // namespace shooters_edge::client
