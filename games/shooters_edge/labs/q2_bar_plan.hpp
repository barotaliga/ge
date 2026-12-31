// Quake II's status bar as a plan, for the labs that have no game data: what its program draws, a
// box a picture named by its first letters, the text as text.
//
// ge:summary A Quake II bar or layout program's drawing as boxes and text, for labs without packs
// ge:keywords q2-bar layout plan boxes lab-picture q2_bar_plan
// ge:skill labs ui
// ge:test tests/shooters_edge_q2_bar_test.cpp
#pragma once

#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "shooters_edge/games/q2/hud/q2_layout.hpp"

namespace shooters_edge::labs {

// The program's drawing as a plan: a box a picture (24 px, a digit 16 x 24), its name, the text.
inline ge::lab::Picture q2_bar_plan(const std::vector<hud::LayoutOp>& ops, int w, int h) {
  ge::lab::Picture p = ge::lab::create_picture(w, h, {24, 26, 32});
  for (const hud::LayoutOp& op : ops) {
    if (op.kind == hud::LayoutOp::Kind::text) {
      ge::lab::draw_text(p, op.x, op.y, op.text,
                         op.alt ? ge::lab::Rgba{240, 170, 60} : ge::lab::Rgba{230, 230, 230});
      continue;
    }
    if (op.kind == hud::LayoutOp::Kind::fill) {
      ge::lab::fill_rect(p, op.x, op.y, op.w, op.h,
                         ge::lab::Rgba{op.rgba[0], op.rgba[1], op.rgba[2]});
      continue;
    }
    const bool digit = op.name.rfind("num_", 0) == 0 || op.name.rfind("anum_", 0) == 0;
    const int bw = digit ? 16 : 24;
    const ge::lab::Rgba c = op.name == "field_3"             ? ge::lab::Rgba{120, 40, 40}
                            : op.name.rfind("anum_", 0) == 0 ? ge::lab::Rgba{200, 120, 40}
                            : digit                          ? ge::lab::Rgba{90, 150, 90}
                                                             : ge::lab::Rgba{70, 100, 160};
    ge::lab::fill_rect(p, op.x + 1, op.y + 1, bw - 2, 22, c);
    const std::string label =
        digit ? op.name.substr(op.name.find('_') + 1, 1) : op.name.substr(0, 4);
    ge::lab::draw_text(p, op.x + 3, op.y + 8, label, {255, 255, 255});
  }
  return p;
}

}  // namespace shooters_edge::labs
