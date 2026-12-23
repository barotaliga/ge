// WEARING A PIECE AWAY at the end of its life: a broken piece, a spent case or a part of a body
// that has lain its time is let go of slowly, over a last stretch in which the floor under it shows
// through more and more, where dropping it would show as a blink.
//
// - HOW MUCH IS LEFT (`thin_left`): a straight line over the last `over_s` before the moment the
//   piece's time is up, 1 before that. A thrown piece's pool (debris.hpp) answers the same for its
//   own lives with `debris_shown`.
// - HOW IT IS LAID (`thin_shares`): the picture already there is kept by `behind`, and the piece's
//   lit surface is added at `own`. The two are apart because they need not add up to one:
//   `ThinLaw::own_power` 1 is plain see-through, 2 lets the piece fall dark as it goes, which reads
//   as burnt-out scrap and hides that a hollow shape's near faces overlap. Whole, it is the solid
//   piece to the bit, so it goes from the solid draw to the thinning one with no step.
// - DRAWING IT is the game's: after everything solid, tested against the depth and writing none,
//   the faces turned away left out, the haze on the piece's own light only.
// - WHAT IT WEARS (`make_thin_book`): a material made of layers (light, glow, a second picture)
//   cannot simply be seen through, so a thinning piece wears a plain skin made from the picture it
//   already has: the material's first layer that is a picture of its own. One skin a picture,
//   shared by every material that shows it, all made at load. A material with no picture has none
//   (`kNoSkin`): such a surface is best left solid until the piece goes.
//
// Nothing here is on by itself: a game that never asks draws its pieces whole to the end.
//
// ge:summary A piece worn away over its last stretch: how much is left, its two shares, its skin
// ge:keywords detail thin thinning fade fade-out vanish debris gib see-through dissolve translucent
// ge:keywords thin_left thin_shares thin_skin make_thin_book skin material
// ge:skill detail
// ge:test tests/detail_thinning_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::detail {

struct ThinLaw {
  double over_s = 1;     // the last stretch of a life it thins over; 0: it goes at once
  int own_power = 2;     // its own light is what is left to this power
  int behind_power = 1;  // the picture already there is kept by 1 - this power
};

// What is left at `now_s` of a piece that goes at `gone_s`: 1 whole .. 0 gone.
double thin_left(const ThinLaw& law, double gone_s, double now_s);

// The two weights of a blend: of the picture already there, and of the piece's lit surface added to
// it.
struct ThinShares {
  double behind = 0;
  double own = 1;
};
ThinShares thin_shares(const ThinLaw& law, double left);

// ── What it wears ──

inline constexpr int32_t kNoPicture = -1;  // a layer the game makes (baked light, plain white)
inline constexpr int32_t kNoSkin = -1;

struct ThinBook {
  std::vector<int32_t> pictures;  // each skin's picture, a picture once
  std::vector<int32_t> skin_of;   // each material's skin, or kNoSkin
};
// The skins of `materials`, each its layers in the order they are laid: a layer's picture (of the
// moving ones the first frame), or kNoPicture.
ThinBook make_thin_book(std::span<const std::span<const int32_t>> materials);

}  // namespace ge::detail
