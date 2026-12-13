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

// A picture file of the packs, or classic-enhance's copy in its place at a whole multiple of the
// pack's size: every cut of it is a share of the picture, so it draws where the pack's would.
std::optional<ge::assets::Image> picture_file(const Q3HudArt& art, std::string_view name) {
  std::optional<ge::assets::Image> file = ge::classic::content::open_picture(*art.files, name);
  if (!file || art.cache.empty()) return file;
  ge::assets::Image big;
  if (ge::classic::cached_picture(art.cache, without_ending(name), file->width, file->height,
                                  &big) > 0)
    *file = std::move(big);
  return file;
}

ge::ui::Image ui_image(ge::assets::Image&& file) {
  ge::ui::Image out;
  out.width = file.width;
  out.height = file.height;
  out.rgba = std::move(file.rgba);
  return out;
}

// Each stage of a layered material with its picture read; a stage with none draws nothing.
std::vector<Q3HudStage> stages_of(const Q3HudArt& art, const ge::brush::Material& m) {
  std::vector<Q3HudStage> out;
  for (const ge::brush::Stage& st : m.stages) {
    if (!st.active) break;
    Q3HudStage s;
    const ge::brush::Layer& layer = st.layers[0];
    if (!layer.frames.empty() && layer.frames[0].kind == ge::brush::PictureKind::file) {
      if (std::optional<ge::assets::Image> file = picture_file(art, layer.frames[0].name))
        s.image = ui_image(std::move(*file));
      s.clamp = layer.frames[0].clamp;
    }
    s.blend = q3_stage_blend(st.src, st.dst).value_or(ge::ui::Blend::over);
    // Unset, the default light for a stage laid over or adding, white for one that scales below.
    s.colour = st.colour;
    if (s.colour == ge::brush::ColourFrom::unset)
      s.colour = st.src == ge::brush::Factor::unset || st.src == ge::brush::Factor::one ||
                         st.src == ge::brush::Factor::src_alpha
                     ? ge::brush::ColourFrom::identity_lighting
                     : ge::brush::ColourFrom::identity;
    s.alpha = st.alpha;
    s.colour_wave = st.colour_wave, s.alpha_wave = st.alpha_wave;
    for (int i = 0; i < 4; ++i) s.constant[i] = static_cast<float>(st.constant[i]) / 255;
    s.moves = layer.moves;
    out.push_back(std::move(s));
  }
  return out;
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
    if (file && q3_material_layered(*m)) out.stages = stages_of(art, *m);
  }
  if (!file) file = ge::classic::content::open_picture(*art.files, opened = name);
  if (!file) return out;
  if (!art.cache.empty()) {
    ge::assets::Image big;
    if (ge::classic::cached_picture(art.cache, without_ending(opened), file->width, file->height,
                                    &big) > 0)
      *file = std::move(big);
  }
  out.image = ui_image(std::move(*file));
  return out;
}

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

}  // namespace

const Q3HudPicture* q3_hud_picture(Q3HudArt& art, std::string_view name) {
  auto it = art.pictures.find(name);
  constexpr std::string_view kCrosshair = "gfx/2d/crosshair";
  if (it == art.pictures.end() && !art.crosshair.empty() && name.size() == kCrosshair.size() + 1 &&
      name.starts_with(kCrosshair)) {
    const int n = name.back() - 'a' + 1;
    it = art.pictures.emplace(std::string(name), remixed_mark(art.crosshair, n)).first;
  }
  if (it == art.pictures.end()) it = art.pictures.emplace(std::string(name), read(art, name)).first;
  return it->second.image.empty() ? nullptr : &it->second;
}

void q3_hud_draw_picture(ge::ui::DrawList& dl, const Q3HudArt& art, const Q3HudPicture& pic,
                         ge::ui::Rect rect, float s1, float t1, float s2, float t2,
                         ge::ui::Color tint) {
  if (!pic.stages.empty()) {
    q3_draw_stages(dl, art, pic, rect, s1, t1, s2, t2, tint);
    return;
  }
  const auto iw = static_cast<float>(pic.image.width);
  const auto ih = static_cast<float>(pic.image.height);
  ge::ui::Box b;
  b.rect = rect;
  // A script-white picture is lit `white_gain` times a tinted one, before it is blended.
  const float g = art.white_gain;
  b.fill = ge::ui::solid(pic.own_colour ? ge::ui::Color{g, g, g, 1} : tint);
  b.image = &pic.image;
  b.uv = {s1 * iw, t1 * ih, (s2 - s1) * iw, (t2 - t1) * ih};
  b.feather = 0;
  b.blend = pic.adds ? ge::ui::Blend::add : ge::ui::Blend::over;
  dl.box(b);
}

std::string_view q3_figure_picture(Q3HudArt& art, std::string_view name) {
  constexpr std::string_view kHeads = "models/players/";
  constexpr std::string_view kAnyone = "models/players/sarge/icon_default";
  const bool head = name.starts_with(kHeads) && name.find("/icon_") != std::string_view::npos;
  return head && q3_hud_picture(art, name) == nullptr ? kAnyone : name;
}

void draw_q3_hud(ge::ui::DrawList& dl, Q3HudArt& art, std::span<const hud::Q3HudOp> ops, int width,
                 int height, Q3HudFigures* figures) {
  const float fw = static_cast<float>(width), fh = static_cast<float>(height);
  const float stretch_x = fw / hud::kQ3FieldWidth, stretch_y = fh / hud::kQ3FieldHeight;
  // The scales and offsets of the op being drawn (q3_hud_draw.hpp: the field kept in shape).
  float sx = stretch_x, sy = stretch_y, ox = 0, oy = 0;
  const auto fit = [&](const hud::Q3HudOp& op) {
    sx = stretch_x, sy = stretch_y, ox = 0, oy = 0;
    if (!art.keep_shape || stretch_x == stretch_y) return;
    const bool across = (op.kind == hud::Q3HudOp::Kind::picture ||
                         op.kind == hud::Q3HudOp::Kind::fill) &&
                        !op.square && op.x <= 0 && op.x + op.w >= hud::kQ3FieldWidth;
    if (stretch_x > stretch_y) {  // wide: the height's scale, the op against its edge
      if (across) return;
      sx = stretch_y;
      const float spare = fw - hud::kQ3FieldWidth * sx;
      ox = op.anchor == hud::Q3Anchor::left    ? 0
           : op.anchor == hud::Q3Anchor::right ? spare
                                               : spare / 2;
    } else {  // tall: the width's scale, the op held to the top or the bottom half it is in
      sy = stretch_x;
      if (op.y + op.h / 2 > hud::kQ3FieldHeight / 2) oy = fh - hud::kQ3FieldHeight * sy;
    }
  };
  const auto on_screen = [&](float x, float y, float w, float h) {
    return ge::ui::Rect{ox + x * sx, oy + y * sy, w * sx, h * sy};
  };
  // A square op keeps its shape: its centre placed on the field, its size at the height scale.
  const auto shaped = [&](const hud::Q3HudOp& op) {
    if (!op.square) return on_screen(op.x, op.y, op.w, op.h);
    const float cx = ox + (op.x + op.w / 2) * sx, cy = oy + (op.y + op.h / 2) * sy;
    const float side = art.keep_shape ? std::min(sx, sy) : sy;
    return ge::ui::Rect{cx - op.w * side / 2, cy - op.h * side / 2, op.w * side, op.h * side};
  };
  const auto whole = [&](std::string_view name, const hud::Q3HudOp& op) {
    const Q3HudPicture* pic = q3_hud_picture(art, name);
    if (pic == nullptr) return;
    q3_hud_draw_picture(dl, art, *pic, shaped(op), 0, 0, 1, 1, colour_of(op.tint));
  };
  std::vector<hud::Q3Letter> letters;
  int place = 0;  // figures drawn so far: each keeps its own picture
  for (const hud::Q3HudOp& op : ops) {
    fit(op);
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
