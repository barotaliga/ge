// Quake III Arena's HUD drawn (q3_hud_draw.hpp).
//
// ge:summary Quake III Arena's HUD list drawn: pictures found and kept, letters cut from the sheet
// ge:keywords q3 hud draw_q3_hud q3_hud_picture hud-art bigchars letters stretch
// ge:keywords enhanced cached_picture r_quality scr_upscale
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_draw_test.cpp
#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gen3/screen_field.hpp"
#include "shooters_edge/classic/picture_opener.hpp"
#include "shooters_edge/classic/thing_picture.hpp"
#include "shooters_edge/games/q3/client/q3_hud_figures.hpp"
#include "shooters_edge/hud/crosshair.hpp"
#include "shooters_edge/hud/mute_sign.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::string_view kLetterSheet = "gfx/2d/bigchars";
constexpr int kFigureMost = 512;  // pixels: the tallest a turned figure is drawn

ge::ui::Color colour_of(const hud::Q3Tint& t) { return {t.r, t.g, t.b, t.a}; }

// Another game's mark `n` (1 the first) as the picture of one of the game's own crosshairs: in the
// middle of a clear square that stands for the crosshair's default 24 pixels of the field, so the
// mark keeps its own size against cg_crosshairSize.
Q3HudPicture remixed_mark(const CrosshairMarks& marks, int n) {
  constexpr float kDrawnSize = 24;
  const ge::ui::Image& mark = marks.mark(n);
  const int side = std::max(
      {static_cast<int>(std::lround(kDrawnSize * marks.density)), mark.width, mark.height});
  Q3HudPicture out;
  out.image.width = side;
  out.image.height = side;
  out.image.rgba.assign(static_cast<size_t>(side) * static_cast<size_t>(side) * 4, 0);
  const int left = (side - mark.width) / 2, top = (side - mark.height) / 2;
  for (int y = 0; y < mark.height; y++) {
    const auto from = static_cast<size_t>(y) * static_cast<size_t>(mark.width) * 4;
    const auto to =
        (static_cast<size_t>(top + y) * static_cast<size_t>(side) + static_cast<size_t>(left)) * 4;
    std::copy_n(mark.rgba.begin() + static_cast<std::ptrdiff_t>(from),
                static_cast<size_t>(mark.width) * 4,
                out.image.rgba.begin() + static_cast<std::ptrdiff_t>(to));
  }
  return out;
}

ge::gen3::FieldSide side_of(hud::Q3Anchor a) {
  using ge::gen3::FieldSide;
  return a == hud::Q3Anchor::left    ? FieldSide::left
         : a == hud::Q3Anchor::right ? FieldSide::right
                                     : FieldSide::middle;
}

}  // namespace

const Q3HudPicture* q3_hud_picture(Q3HudArt& art, std::string_view name) {
  auto it = art.pictures.find(name);
  constexpr std::string_view kCrosshair = "gfx/2d/crosshair";
  const CrosshairMarks& marks =
      art.players_crosshair.empty() ? art.crosshair : art.players_crosshair;
  if (it == art.pictures.end() && !marks.empty() && name.size() == kCrosshair.size() + 1 &&
      name.starts_with(kCrosshair)) {
    // The mark this game starts with (cg_drawCrosshair 4, the fifth) is the other game's first.
    const int n = name.back() - 'e' + 1;
    it = art.pictures.emplace(std::string(name), remixed_mark(marks, n)).first;
  }
  if (it == art.pictures.end() && art.files != nullptr) {
    art.open = ge::classic::picture_opener(*art.files, art.cache);
    if (art.worn_files != nullptr)
      art.open = [own = std::move(art.open), worn = art.worn_files](const std::string& file) {
        std::optional<ge::ui::Image> read = own(file);
        return read ? read : ge::classic::thing_picture(*worn, file);
      };
  }
  return ge::gen3::named_picture(art, name);
}

std::string_view q3_figure_picture(Q3HudArt& art, std::string_view name) {
  constexpr std::string_view kHeads = "models/players/";
  constexpr std::string_view kAnyone = "models/players/sarge/icon_default";
  const bool head = name.starts_with(kHeads) && name.find("/icon_") != std::string_view::npos;
  return head && q3_hud_picture(art, name) == nullptr ? kAnyone : name;
}

void draw_q3_hud(ge::ui::DrawList& dl, Q3HudArt& art, std::span<const hud::Q3HudOp> ops, int width,
                 int height, Q3HudFigures* figures) {
  const ge::gen3::ScreenField field{static_cast<float>(width), static_cast<float>(height),
                                    art.keep_shape};
  ge::gen3::FieldFit fit;  // the op's being drawn
  const auto fit_of = [&](const hud::Q3HudOp& op) {
    const bool fills =
        (op.kind == hud::Q3HudOp::Kind::picture || op.kind == hud::Q3HudOp::Kind::fill) &&
        !op.square;
    return field.fit({op.x, op.y, op.w, op.h}, side_of(op.anchor), fills);
  };
  // A square op (the crosshair) keeps its shape about its centre, its place told from where the
  // eye looks: on a tall screen the field's middle is not the screen's.
  const ge::ui::Vec2 eye = art.aim_at.value_or(
      ge::ui::Vec2{static_cast<float>(width) / 2, static_cast<float>(height) / 2});
  const auto shaped = [&](const hud::Q3HudOp& op) {
    const ge::ui::Rect r{op.x, op.y, op.w, op.h};
    if (!op.square) return fit(r);
    ge::ui::Rect at = field.square(fit, r);
    const float wide = art.keep_shape ? at.w / op.w : fit.sx;  // stretched: its offset too
    at.x = eye.x + (op.x + op.w / 2 - hud::kQ3FieldWidth / 2) * wide - at.w / 2;
    at.y = eye.y + (op.y + op.h / 2 - hud::kQ3FieldHeight / 2) * (at.h / op.h) - at.h / 2;
    return at;
  };
  const auto whole = [&](std::string_view name, const hud::Q3HudOp& op) {
    const Q3HudPicture* pic = q3_hud_picture(art, name);
    if (pic == nullptr) return;
    q3_hud_draw_picture(dl, art, *pic, shaped(op), 0, 0, 1, 1, colour_of(op.tint));
  };
  std::vector<hud::Q3Letter> letters;
  int place = 0;  // figures drawn so far: each keeps its own picture
  for (const hud::Q3HudOp& op : ops) {
    fit = fit_of(op);
    switch (op.kind) {
      case hud::Q3HudOp::Kind::picture:
        if (op.name == hud::kQ3StyledCrosshair) {
          const ge::hud::CrosshairSettings& s = art.crosshair_style;
          hud::draw_placed_crosshair(
              dl, s,
              s.colour.empty() ? colour_of(op.tint) : ge::hud::crosshair_colour(s.colour, {}),
              shaped(op), width, height);
          break;
        }
        whole(op.name, op);
        break;
      case hud::Q3HudOp::Kind::figure: {
        const int tall = std::clamp(static_cast<int>(std::lround(op.h * fit.sy)), 1, kFigureMost);
        const ge::ui::Image* turned =
            figures != nullptr ? q3_hud_figure(*figures, art, op, place, tall) : nullptr;
        ++place;
        if (turned == nullptr) {
          whole(q3_figure_picture(art, op.fallback), op);
          break;
        }
        ge::ui::Box b;
        b.rect = fit({op.x, op.y, op.w, op.h});
        b.fill = ge::ui::solid(colour_of(op.tint));
        b.image = turned;
        b.uv = {0, 0, static_cast<float>(turned->width), static_cast<float>(turned->height)};
        b.feather = 0;
        dl.box(b);
        break;
      }
      case hud::Q3HudOp::Kind::muted:
        hud::draw_mute_sign(dl, fit({op.x, op.y, op.w, op.h}), op.tint.a);
        break;
      case hud::Q3HudOp::Kind::fill:
        dl.rect(fit({op.x, op.y, op.w, op.h}), colour_of(op.tint));
        break;
      case hud::Q3HudOp::Kind::text: {
        const Q3HudPicture* letters_of = q3_hud_picture(art, kLetterSheet);
        if (letters_of == nullptr) break;
        const ge::ui::Image* sheet = &letters_of->image;
        const float cw = static_cast<float>(sheet->width) / 16;
        const float ch = static_cast<float>(sheet->height) / 16;
        letters.clear();
        hud::q3_hud_letters(op, letters);
        for (const hud::Q3Letter& l : letters) {
          ge::ui::Box b;
          b.rect = fit({l.x, l.y, l.w, l.h});
          b.fill = ge::ui::solid(colour_of(l.tint));
          b.image = sheet;
          b.uv = {static_cast<float>(l.letter & 15) * cw, static_cast<float>(l.letter >> 4) * ch,
                  cw, ch};
          b.feather = 0;
          dl.box(b);
        }
        break;
      }
    }
  }
}

}  // namespace shooters_edge::client
