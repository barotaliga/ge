// WHERE THIS GENERATION'S WALL PICTURES HANG: two flags of a line turned into the edges the neutral
// form hangs its pictures by (sectors/form.hpp, `Hang`), which is what keeps a door's picture on
// the door as it rises and a wall's picture still as its room moves.
//
// ge:summary Turns a line's two picture flags into the edges its wall pictures hang from
// ge:keywords wall pegging unpegged upper lower middle grate picture-start hang texture-offset sky
// ge:keywords hang_pictures
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#pragma once

#include "sectors/form.hpp"

namespace ge::gen1 {

// This generation's own line flags.
inline constexpr uint32_t kUpperFromTop = 8;      // the upper picture hangs from the ceiling
inline constexpr uint32_t kLowerFromBottom = 16;  // the lower and the middle one, turned about

// Every line's pictures hung. A lower picture's place depends on whether both ceilings are sky, so
// whoever changes a ceiling's picture to or from the sky calls it again.
void hang_pictures(sectors::Form* form);

}  // namespace ge::gen1
