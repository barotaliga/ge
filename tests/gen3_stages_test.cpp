// A 2D material's stages (kits/gen3/stages.hpp): the blend factor pairs named as the 2D layer's
// modes, the waves' shapes, and which materials draw stage by stage.
//
// ge:summary Tests a 2D material's stages: blend pairs as modes, wave shapes, which are layered
// ge:keywords test stages blendfunc filter modulate2x wave tcmod stage_blend wave_at
// ge:skill gen3 ui testing
#include <cmath>
#include <vector>

#include "check.hpp"
#include "gen3/stages.hpp"

namespace {

namespace br = ge::brush;
namespace ui = ge::ui;
namespace gn = ge::gen3;

bool near(float a, float b) { return std::fabs(a - b) < 1e-4F; }

const br::Material* material(const br::MaterialBook& book, const char* name) {
  return book.find(name);
}

br::MaterialBook book_of(const char* text) {
  std::vector<br::ScriptFile> files{{"scripts/menu.shader", text}};
  return br::read_materials(files);
}

}  // namespace

TEST(the_classic_blend_pairs_are_the_2d_layer_s_modes) {
  using F = br::Factor;
  CHECK(gn::stage_blend(F::unset, F::unset) == ui::Blend::over);
  CHECK(gn::stage_blend(F::dst_colour, F::zero) == ui::Blend::multiply);  // filter
  CHECK(gn::stage_blend(F::one, F::one) == ui::Blend::plus);              // add
  CHECK(gn::stage_blend(F::dst_colour, F::src_colour) == ui::Blend::modulate2x);
  CHECK(gn::stage_blend(F::src_alpha, F::one_minus_src_alpha) == ui::Blend::over);
  CHECK(!gn::stage_blend(F::src_alpha_saturate, F::one).has_value());
}

TEST(waves_rise_and_fall_by_their_shape) {
  br::Wave w{br::Cycle::sine, 0.25F, 0.25F, 0, 1};
  CHECK(near(gn::wave_at(w, 0), 0.25F));
  CHECK(near(gn::wave_at(w, 0.25), 0.5F));
  w.cycle = br::Cycle::triangle;
  CHECK(near(gn::wave_at(w, 0.25), 0.5F) && near(gn::wave_at(w, 0.75), 0));
  w.cycle = br::Cycle::square;
  CHECK(near(gn::wave_at(w, 0.1), 0.5F) && near(gn::wave_at(w, 0.6), 0));
  w.cycle = br::Cycle::saw;
  CHECK(near(gn::wave_at(w, 0.5), 0.375F));
}

TEST(a_material_of_several_or_moving_stages_is_drawn_stage_by_stage) {
  const br::MaterialBook book = book_of(
      "plain\n{\n{\nmap ui/a.tga\nblendfunc blend\n}\n}\n"
      "glow\n{\n{\nmap ui/a.tga\nblendfunc add\n}\n}\n"
      "detail\n{\n{\nmap ui/d.tga\nblendFunc GL_DST_COLOR GL_SRC_COLOR\n}\n}\n"
      "spin\n{\n{\nclampmap ui/r.tga\nblendfunc add\ntcmod rotate 100\n}\n}\n"
      "logo\n{\n{\nmap ui/t.tga\nblendfunc filter\n}\n{\nmap ui/t.tga\nblendfunc add\n"
      "rgbgen wave sin .25 .25 0 5\n}\n}\n");
  CHECK(!gn::material_layered(*material(book, "plain")));
  CHECK(!gn::material_layered(*material(book, "glow")));
  CHECK(gn::material_layered(*material(book, "detail")));
  CHECK(gn::material_layered(*material(book, "spin")));
  CHECK(gn::material_layered(*material(book, "logo")));
}
