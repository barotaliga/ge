// Return to Castle Wolfenstein's HUD file read and drawn: rtcw_hud_file.hpp.
//
// ge:summary Return to Castle Wolfenstein's HUD file: the kit's menu pieces turned into HUD items
// ge:keywords rtcw hud rtcw_hud_file read_rtcw_hud rtcw_hud_ops menu-pieces ownerdraw
// ge:skill ui gen3
// ge:test tests/rtcw_hud_file_test.cpp
#include "shooters_edge/games/rtcw/hud/rtcw_hud_file.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "shooters_edge/games/rtcw/hud/rtcw_hud_board.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"

namespace shooters_edge::hud {

namespace gn = ge::gen3;

namespace {

constexpr float kFieldWide = 640, kEdge = 160;

RtcwRect rect_of(const gn::MenuRect& r) { return {r.x, r.y, r.w, r.h}; }
RtcwTint tint_of(const gn::MenuColour& c) { return {c[0], c[1], c[2], c[3]}; }

// How far a text style's black copy lies from the letters.
uint8_t shadow_of(int32_t style) {
  if (style == gn::kMenuShadow) return 1;
  return style == gn::kMenuShadowMore ? 2 : 0;
}

RtcwHudOp::Side side_of(const gn::Menu& menu) {
  const float middle = menu.rect.x + menu.rect.w / 2;
  if (menu.full_screen) return RtcwHudOp::Side::middle;
  if (middle < kEdge) return RtcwHudOp::Side::left;
  return middle > kFieldWide - kEdge ? RtcwHudOp::Side::right : RtcwHudOp::Side::middle;
}

RtcwHudItem item_of(const gn::MenuPiece& piece) {
  const gn::MenuItem& item = *piece.item;
  return {.number = item.owner,
          .conditions = static_cast<uint32_t>(item.owner_flags),
          .align = item.align,
          .font = item.font,
          .scale = item.text_scale,
          .shadow = shadow_of(item.text_style),
          .at = rect_of(piece.rect),
          .tint = tint_of(piece.colour)};
}

// A film or a model on a HUD is not this game's.
void put_piece(const RtcwHudInput& in, const gn::MenuPiece& piece, RtcwHudOps& out) {
  if (piece.kind == gn::MenuPieceKind::fill) {
    put_fill(out, rect_of(piece.rect), tint_of(piece.colour));
  } else if (piece.kind == gn::MenuPieceKind::picture) {
    put_picture(out, rect_of(piece.rect), piece.picture, tint_of(piece.colour));
  } else if (piece.kind == gn::MenuPieceKind::owner && piece.item != nullptr) {
    if (in.match != nullptr)
      rtcw_match_item(in, item_of(piece), out);
    else
      rtcw_hud_item(in, item_of(piece), out);
  } else if (piece.kind == gn::MenuPieceKind::text) {
    const gn::MenuTextRun& run = piece.text;
    RtcwHudOp& op = put(out, RtcwHudOp::Kind::line, {run.x, run.y, 0, 0}, tint_of(run.colour));
    op.text = run.text;
    op.font = run.font;
    op.scale = run.scale;
    op.shadow = shadow_of(run.style);
  }
}

}  // namespace

bool read_rtcw_hud(const gn::ScriptOpen& open, RtcwHudFile& out, std::string* why,
                   const char* list) {
  gn::read_menu_list(list, open, gn::later_menu_words(open), out.set);
  gn::open_menu_fonts(out.set.globals, open, out.fonts);
  if (why != nullptr && !out.set.faults.empty()) *why = out.set.faults.front();
  return std::any_of(out.set.menus.begin(), out.set.menus.end(),
                     [](const gn::Menu& m) { return !m.items.empty(); });
}

// Where the tall bars at both edges stand, and how much higher another game's bar has them.
static constexpr float kBarEdge = 30, kLift = 180;

void rtcw_hud_ops(const RtcwHudFile& file, const RtcwHudInput& given, RtcwHudOps& out) {
  RtcwHudInput in = given;
  if (!in.width)
    in.width = [&file](std::string_view text, int32_t font, float scale) {
      return float(file.fonts.width(text, scale, font));
    };
  const bool match = in.match != nullptr;
  if (match)
    rtcw_match_under(in, out);
  else
    rtcw_hud_under(in, out);
  if (match ? rtcw_match_items_up(in) : rtcw_hud_items_up(in)) {
    gn::MenuFrame frame;
    frame.fonts = &file.fonts;
    frame.globals = &file.set.globals;
    frame.time_ms = in.time;
    frame.owner_alpha = in.on.alpha;
    frame.holds = [&in](int32_t flags) { return rtcw_hud_shown(in, uint32_t(flags)); };
    frame.value = [&in, match](int32_t number, bool share) {
      return match ? rtcw_match_value(in, number, share) : rtcw_hud_value(in, number, share);
    };
    std::vector<gn::MenuPiece> pieces;
    for (const gn::Menu& menu : file.set.menus) {
      pieces.clear();
      gn::draw_menu(menu, frame, {}, pieces);
      const size_t first = out.size();
      for (const gn::MenuPiece& piece : pieces) put_piece(in, piece, out);
      for (size_t i = first; i < out.size(); ++i) {
        out[i].side = side_of(menu);
        // The tall bars at both edges stand clear of what fills the corners.
        const RtcwRect& at = out[i].at;
        if (in.over && in.over_corners && (at.x + at.w < kBarEdge || at.x > kFieldWide - kBarEdge))
          out[i].at.y -= kLift;
      }
      // And the breath's frame goes with it where nobody tires.
      if (!in.tires)
        out.erase(std::remove_if(out.begin() + ptrdiff_t(first), out.end(),
                                 [](const RtcwHudOp& op) { return op.at.x + op.at.w < kBarEdge; }),
                  out.end());
    }
  }
  if (match)
    rtcw_match_over(in, out);
  else
    rtcw_hud_over(in, out);
}

}  // namespace shooters_edge::hud
