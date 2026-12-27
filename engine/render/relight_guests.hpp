// THE GUESTS' BOOKKEEPING on the CPU (render/relight.hpp's guests): which tiles a frame's moving
// lamps light, and which of those must ask them again. A guest keeps its place in the GPU's list
// for as long as it lasts, a tile its page, and a page the shares it was traced with. A tile asks
// again only when a guest is new to it, when the frame shows it for the first time, or when the
// guest has gone far enough, for how far off it is, that its shadows would have moved. A spot asks
// only the tiles in its beam and a little past it; one that turns where it stands sends no ray for
// those it had, whose means alone are taken again.
//
// ge:summary Which tiles a frame's moving lamps light and which must trace them again
// ge:keywords relight guest-lamp moving-light kept-shadow tile-page stage_relight_guests
// ge:skill render
// ge:test tests/render_relight_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "render/relight.hpp"

namespace ge::render {

// The marks of a job (relight_guests.wgsl's kUnseen and kDrop).
inline constexpr uint32_t kRelightUnseen = 1u << 31;
inline constexpr uint32_t kRelightDrop = 1u << 20;

// A world's tiles, no guest near any of them. `r.rounds` is set.
void reset_relight_guests(Relight& r);
// The frame's guests, the strongest first, no more than kRelightGuests: `place` gets each one's
// place in the GPU's list, `r.staged_jobs` four words a job, `r.stats` its counts.
void stage_relight_guests(Relight& r, std::span<const bake::Light> guests,
                          const FrameUniforms* seen, uint32_t place[kRelightGuests]);

}  // namespace ge::render
