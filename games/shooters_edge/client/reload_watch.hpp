// When a drawn world is made again because a setting it was READ with changed. Some settings are
// read once, as a world is made: the enhanced textures and who drew them (`r_textures_upscale`,
// `r_upscaler`), the enhanced models, the rebaked light, the bloom, the look a card held, and the
// rest `world_reads_differ` lists. However one changes (typed, a bind, a config, the menu, the
// quality slider), the window asks for the world again, as `r_reload` does, on its own server, on
// a server joined and under a recording alike.
//
// ONE RELOAD FOR SEVERAL SETTINGS. The watch waits until the settings have stood still for
// kReloadSettle seconds, and while a line is being typed in the console, so settings typed one
// after another (or a slider dragged) are read together. A setting put back in time asks nothing.
// Each new state is asked for once: a world that could not be made is not asked for again until a
// setting changes again.
//
// ge:summary When a drawn world is made again for a setting it was read with: settled, once
// ge:keywords reload-watch world_reads_differ world_reload_due r_upscaler r_textures_upscale
// ge:keywords settings-typed stale-world settle r_reload
// ge:skill render classicenhance
// ge:test tests/shooters_edge_reload_watch_test.cpp
#pragma once

#include <optional>

#include "shooters_edge/classic/app/look.hpp"

namespace shooters_edge::client {

inline constexpr double kReloadSettle = 0.5;  // s

// Whether a world made in `made` was read otherwise than `now` asks; `by_materials` for a map of
// the 46 family drawn by its materials, whose own settings count then.
bool world_reads_differ(const ge::classic::look::Picture& made,
                        const ge::classic::look::Picture& now, bool by_materials);

class ReloadWatch {
 public:
  // Asked each frame a world drawn in `made` could be made again, at `t` s: true once when it
  // should be. `typing`: a line stands half typed in the open console.
  bool due(const ge::classic::look::Picture& made, const ge::classic::look::Picture& now,
           bool by_materials, bool typing, double t);

 private:
  std::optional<ge::classic::look::Picture> seen_;  // the settings waited on, while they differ
  double since_ = 0;                                // when they last changed (or a line was typed)
  bool asked_ = false;                              // and were asked for
};

}  // namespace shooters_edge::client
