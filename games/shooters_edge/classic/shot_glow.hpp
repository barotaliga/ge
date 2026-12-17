// A SHOT DRAWN AS A GLOW: a missile whose look is a material of the third family that adds light
// over what is behind it (Quake III Arena's plasma ball, `sprites/plasma1`), named as the
// missile's model where another game's rules fire it (classic remix's `cr_items q3`). A classic
// window reads models by file, so a name with no kind (no extension) is a material: its first
// stage's picture, when that stage is blended one to one, is the glow a window draws facing the
// eye, added over the scene.
//
//   if (ge::classic::names_material(name))
//     if (auto glow = ge::classic::shot_glow(files, book, name)) ...  // glow->picture, ->spin
//
// - **names_material**: true for a name whose last part has no `.` (`sprites/plasma1`).
// - **shot_glow**: the picture and how fast the material turns it (its first stage's `tcMod
//   rotate`, degrees a second); none when the book lacks the material, its first stage does not
//   add, or the files lack the picture.
//
// ge:summary A missile drawn as a third-family glow material's picture, added facing the eye
// ge:keywords shot_glow names_material plasma-ball glow material additive missile sprite
// ge:keywords cr_items remix q3-plasma third-family
// ge:skill classic
// ge:test tests/classic_shot_glow_test.cpp
#pragma once

#include <optional>
#include <string_view>

#include "assets/image.hpp"
#include "brush/material.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic {

bool names_material(std::string_view name);

struct ShotGlow {
  assets::Image picture;
  float spin = 0;  // degrees a second, counter-clockwise as seen
};

std::optional<ShotGlow> shot_glow(const content::SearchPath& files, const brush::MaterialBook& book,
                                  std::string_view name);

}  // namespace ge::classic
