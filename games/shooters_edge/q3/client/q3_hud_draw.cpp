// Quake III Arena's HUD drawn (q3_hud_draw.hpp).
//
// ge:summary Quake III Arena's HUD list drawn: pictures found and kept, letters cut from the sheet
// ge:keywords q3 hud draw_q3_hud q3_hud_picture hud-art bigchars letters stretch
// ge:keywords enhanced cached_picture r_quality scr_upscale
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_draw_test.cpp
#include "shooters_edge/q3/client/q3_hud_draw.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/q3/client/q3_hud_figures.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::string_view kLetterSheet = "gfx/2d/bigchars";
constexpr int kFigureMost = 512;  // pixels: the tallest a turned figure is drawn

// `name` without a file ending ("gfx/2d/bigchars.tga" -> "gfx/2d/bigchars").
std::string_view without_ending(std::string_view name) {
  const size_t dot = name.rfind('.');
  return dot != std::string_view::npos && name.find('/', dot) == std::string_view::npos
             ? name.substr(0, dot)
             : name;
}

// A stage that keeps what is below whole and adds its own colour, by alpha or not.
bool adds_onto(const ge::brush::Stage& st) {
  return st.dst == ge::brush::Factor::one &&
         (st.src == ge::brush::Factor::one || st.src == ge::brush::Factor::src_alpha);
}

// A stage that scales what is below by twice its own colour: mid grey keeps it as it is.
bool details_onto(const ge::brush::Stage& st) {
  return st.src == ge::brush::Factor::dst_colour && st.dst == ge::brush::Factor::src_colour;
}

Q3HudPicture read(const Q3HudArt& art, std::string_view name) {
  Q3HudPicture out;
  if (art.files == nullptr) return out;
  std::optional<ge::assets::Image> file;
  std::string_view opened = name;  // the picture file read, by the name the cache keeps it under
  // A script's material of that name first: its first picture stands for it.
  const ge::brush::Material* m = art.materials != nullptr ? art.materials->find(name) : nullptr;
  if (m != nullptr && !m->file.empty() && m->fault.empty() && !m->stages.empty() &&
      !m->stages[0].layers[0].frames.empty() &&
      m->stages[0].layers[0].frames[0].kind == ge::brush::PictureKind::file) {
    opened = m->stages[0].layers[0].frames[0].name;
    file = ge::classic::content::open_picture(*art.files, opened);
    out.own_colour = file && m->stages[0].colour == ge::brush::ColourFrom::identity;
    out.adds = file && adds_onto(m->stages[0]);
    out.details_below = file && details_onto(m->stages[0]);
  }
  if (!file) file = ge::classic::content::open_picture(*art.files, opened = name);
  if (!file) return out;
  // The enhanced copy in its place, at a whole multiple of the pack's size: every cut of it is
  // a share of the picture, so it draws where the pack's would, only finer.
  if (!art.cache.empty()) {
    ge::assets::Image big;
    if (ge::classic::cached_picture(art.cache, without_ending(opened), file->width, file->height,
                                    &big) > 0)
      *file = std::move(big);
  }
  out.image.width = file->width;
  out.image.height = file->height;
  out.image.rgba = std::move(file->rgba);
  return out;
}

ge::ui::Color colour_of(const hud::Q3Tint& t) { return {t.r, t.g, t.b, t.a}; }

}  // namespace

const Q3HudPicture* q3_hud_picture(Q3HudArt& art, std::string_view name) {
  auto it = art.pictures.find(name);
  if (it == art.pictures.end()) it = art.pictures.emplace(std::string(name), read(art, name)).first;
  return it->second.image.empty() ? nullptr : &it->second;
}

std::string_view q3_figure_picture(Q3HudArt& art, std::string_view name) {
  constexpr std::string_view kHeads = "models/players/";
  constexpr std::string_view kAnyone = "models/players/sarge/icon_default";
  const bool head = name.starts_with(kHeads) && name.find("/icon_") != std::string_view::npos;
  return head && q3_hud_picture(art, name) == nullptr ? kAnyone : name;
}

void draw_q3_hud(ge::ui::DrawList& dl, Q3HudArt& art, std::span<const hud::Q3HudOp> ops, int width,
                 int height, Q3HudFigures* figures) {
  const float sx = static_cast<float>(width) / hud::kQ3FieldWidth;
  const float sy = static_cast<float>(height) / hud::kQ3FieldHeight;
  const auto on_screen = [&](float x, float y, float w, float h) {
    return ge::ui::Rect{x * sx, y * sy, w * sx, h * sy};
  };
  const auto whole = [&](std::string_view name, const hud::Q3HudOp& op) {
    const Q3HudPicture* pic = q3_hud_picture(art, name);
    if (pic == nullptr || pic->details_below) return;
    const ge::ui::Image* img = &pic->image;
    ge::ui::Box b;
    b.rect = on_screen(op.x, op.y, op.w, op.h);
    // A script-white picture is lit `white_gain` times a tinted one, before it is blended.
    b.fill = ge::ui::solid(pic->own_colour
                               ? ge::ui::Color{art.white_gain, art.white_gain, art.white_gain, 1}
                               : colour_of(op.tint));
    b.image = img;
    b.uv = {0, 0, static_cast<float>(img->width), static_cast<float>(img->height)};
    b.feather = 0;
    b.blend = pic->adds ? ge::ui::Blend::add : ge::ui::Blend::over;
    dl.box(b);
  };
  std::vector<hud::Q3Letter> letters;
  int place = 0;  // figures drawn so far: each keeps its own picture
  for (const hud::Q3HudOp& op : ops) {
    switch (op.kind) {
      case hud::Q3HudOp::Kind::picture:
        whole(op.name, op);
        break;
      case hud::Q3HudOp::Kind::figure: {
        const int tall = std::clamp(static_cast<int>(std::lround(op.h * sy)), 1, kFigureMost);
        const ge::ui::Image* turned =
            figures != nullptr ? q3_hud_figure(*figures, art, op, place++, tall) : nullptr;
        if (turned == nullptr) {
          whole(q3_figure_picture(art, op.fallback), op);
          break;
        }
        ge::ui::Box b;
        b.rect = on_screen(op.x, op.y, op.w, op.h);
        b.fill = ge::ui::solid(colour_of(op.tint));
        b.image = turned;
        b.uv = {0, 0, static_cast<float>(turned->width), static_cast<float>(turned->height)};
        b.feather = 0;
        dl.box(b);
        break;
      }
      case hud::Q3HudOp::Kind::fill:
        dl.rect(on_screen(op.x, op.y, op.w, op.h), colour_of(op.tint));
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
          b.rect = on_screen(l.x, l.y, l.w, l.h);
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
