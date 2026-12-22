// The pictures a screen is drawn with (picture_book.hpp).
//
// ge:summary Pictures by name for a HUD or menu: the material's stages read, one box or its layers
// ge:keywords gen3 named_picture draw_named_picture picture-book material-picture stages-of
// ge:skill gen3 ui
// ge:test tests/gen3_picture_book_test.cpp
#include "gen3/picture_book.hpp"

#include <optional>
#include <utility>

namespace ge::gen3 {

namespace {

namespace br = ge::brush;

// The file a stage's first frame names; null when it draws none (white, the lightmap, a film).
const std::string* file_of(const br::Stage& st) {
  const auto& frames = st.layers[0].frames;
  return !frames.empty() && frames[0].kind == br::PictureKind::file ? &frames[0].name : nullptr;
}

bool by_caller(br::ColourFrom c) {
  return c == br::ColourFrom::vertex || c == br::ColourFrom::exact_vertex;
}

// A stage that keeps what is below whole and adds its own colour, by alpha or not.
bool adds_onto(const br::Stage& st) {
  return st.dst == br::Factor::one &&
         (st.src == br::Factor::one || st.src == br::Factor::src_alpha);
}

// Whether the stage's light needs stages.hpp's care: a colour of its own, or an alpha that does
// not go with where its colour comes from.
bool lit_apart(const br::Stage& st) {
  if (st.colour == br::ColourFrom::constant || st.alpha == br::AlphaFrom::constant) return true;
  return !by_caller(st.colour) && st.alpha == br::AlphaFrom::vertex;
}

// Each stage of a layered material with its picture read; a stage with none draws nothing.
std::vector<Stage> stages_of(const PictureBook& art, const br::Material& m) {
  std::vector<Stage> out;
  for (const br::Stage& st : m.stages) {
    if (!st.active) break;
    Stage s;
    const br::Layer& layer = st.layers[0];
    if (const std::string* file = file_of(st)) {
      if (std::optional<ui::Image> img = art.open(*file)) s.image = std::move(*img);
      s.clamp = layer.frames[0].clamp;
    }
    s.blend = stage_blend(st.src, st.dst).value_or(ui::Blend::over);
    s.colour = st.colour;
    s.alpha = st.alpha;
    s.colour_wave = st.colour_wave, s.alpha_wave = st.alpha_wave;
    for (int i = 0; i < 4; ++i) s.constant[i] = static_cast<float>(st.constant[i]) / 255;
    s.moves = layer.moves;
    out.push_back(std::move(s));
  }
  return out;
}

NamedPicture read(const PictureBook& art, const std::string& name) {
  NamedPicture out;
  if (!art.open) return out;
  const br::Material* m = art.materials != nullptr ? art.materials->find(name) : nullptr;
  if (m != nullptr && !m->file.empty() && m->fault.empty() && !m->stages.empty()) {
    const br::Stage& first = m->stages[0];
    const std::string* file = file_of(first);
    if (std::optional<ui::Image> img = file != nullptr ? art.open(*file) : std::nullopt) {
      out.image = std::move(*img);
      out.own_colour = first.colour == br::ColourFrom::identity;
      out.plain_light =
          !out.own_colour && !by_caller(first.colour) && first.colour != br::ColourFrom::unset;
      out.adds = adds_onto(first);
      if (material_layered(*m) || lit_apart(first)) out.stages = stages_of(art, *m);
      return out;
    }
  }
  if (std::optional<ui::Image> img = art.open(name)) out.image = std::move(*img);
  return out;
}

}  // namespace

const NamedPicture* named_picture(PictureBook& art, std::string_view name) {
  auto it = art.pictures.find(name);
  if (it == art.pictures.end()) {
    std::string kept(name);
    NamedPicture pic = read(art, kept);
    it = art.pictures.emplace(std::move(kept), std::move(pic)).first;
  }
  return it->second.image.empty() ? nullptr : &it->second;
}

void draw_named_picture(ui::DrawList& dl, const PictureBook& art, const NamedPicture& pic,
                        ui::Rect rect, float s1, float t1, float s2, float t2, ui::Color tint) {
  if (!pic.stages.empty()) {
    draw_stages(dl, pic.stages, art.seconds, art.white_gain, rect, s1, t1, s2, t2, tint);
    return;
  }
  const auto iw = static_cast<float>(pic.image.width), ih = static_cast<float>(pic.image.height);
  const float white = pic.own_colour ? art.white_gain : 1;
  ui::Box b;
  b.rect = rect;
  b.fill = ui::solid(pic.own_colour || pic.plain_light ? ui::Color{white, white, white, 1} : tint);
  b.image = &pic.image;
  b.uv = {s1 * iw, t1 * ih, (s2 - s1) * iw, (t2 - t1) * ih};
  b.feather = 0;
  b.blend = pic.adds ? ui::Blend::add : ui::Blend::over;
  dl.box(b);
}

}  // namespace ge::gen3
