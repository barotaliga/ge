// A shot drawn as a glow material's picture (shot_glow.hpp).
//
// ge:summary The glow a missile named by a material is drawn as: its adding stage's picture
// ge:keywords shot_glow names_material plasma-ball glow additive tcmod-rotate
// ge:skill classic
// ge:test tests/classic_shot_glow_test.cpp
#include "shooters_edge/classic/shot_glow.hpp"

#include <string>

#include "shooters_edge/classic/content/open.hpp"

namespace ge::classic {

bool names_material(std::string_view name) {
  const size_t slash = name.find_last_of('/');
  const std::string_view last = slash == std::string_view::npos ? name : name.substr(slash + 1);
  return !last.empty() && last.find('.') == std::string_view::npos;
}

std::optional<ShotGlow> shot_glow(const content::SearchPath& files, const brush::MaterialBook& book,
                                  std::string_view name) {
  const brush::Material* m = book.find(std::string(name));
  if (m == nullptr || m->stages.empty()) return std::nullopt;
  const brush::Stage& st = m->stages[0];
  if (!st.active || st.src != brush::Factor::one || st.dst != brush::Factor::one)
    return std::nullopt;
  const brush::Layer& l = st.layers[0];
  if (l.frames.empty() || l.frames[0].kind != brush::PictureKind::file) return std::nullopt;
  std::optional<assets::Image> img = content::open_picture(files, l.frames[0].name);
  if (!img || img->width <= 0 || img->height <= 0) return std::nullopt;
  ShotGlow g;
  g.picture = std::move(*img);
  for (const brush::CoordMove& mv : l.moves)
    if (mv.kind == brush::MoveKind::rotate) g.spin += mv.rotate_speed;
  return g;
}

}  // namespace ge::classic
