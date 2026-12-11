// A 2D material's stages drawn as layers (games/shooters_edge/q3/client/q3_hud_stages.hpp): the
// blend factor pairs named as the 2D layer's modes, the waves' shapes, which materials draw stage
// by stage, and the boxes a layered picture draws: their modes, light, slides and turns, inside
// the picture's square.
//
// ge:summary Tests a Quake III 2D material's stages as layers: blends, waves, slides, turns, light
// ge:keywords test q3 hud menu stages blendfunc filter modulate2x rgbgen wave tcmod scroll rotate
// ge:skill ui shooter
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/q3/client/q3_hud_stages.hpp"

namespace {

namespace br = ge::brush;
namespace ui = ge::ui;
namespace cl = shooters_edge::client;

bool near(float a, float b) { return std::fabs(a - b) < 1e-4F; }

const br::Material* material(const br::MaterialBook& book, const char* name) {
  return book.find(name);
}

br::MaterialBook book_of(const char* text) {
  std::vector<br::ScriptFile> files{{"scripts/menu.shader", text}};
  return br::read_materials(files);
}

ui::Image grey(int w, int h) {
  ui::Image img;
  img.width = w, img.height = h;
  img.rgba.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4, 128);
  return img;
}

}  // namespace

TEST(the_classic_blend_pairs_are_the_2d_layer_s_modes) {
  using F = br::Factor;
  CHECK(cl::q3_stage_blend(F::unset, F::unset) == ui::Blend::over);
  CHECK(cl::q3_stage_blend(F::dst_colour, F::zero) == ui::Blend::multiply);  // filter
  CHECK(cl::q3_stage_blend(F::one, F::one) == ui::Blend::plus);              // add
  CHECK(cl::q3_stage_blend(F::dst_colour, F::src_colour) == ui::Blend::modulate2x);
  CHECK(cl::q3_stage_blend(F::src_alpha, F::one_minus_src_alpha) == ui::Blend::over);
  CHECK(!cl::q3_stage_blend(F::src_alpha_saturate, F::one).has_value());
}

TEST(waves_rise_and_fall_by_their_shape) {
  br::Wave w{br::Cycle::sine, 0.25F, 0.25F, 0, 1};
  CHECK(near(cl::q3_wave_at(w, 0), 0.25F));
  CHECK(near(cl::q3_wave_at(w, 0.25), 0.5F));
  w.cycle = br::Cycle::triangle;
  CHECK(near(cl::q3_wave_at(w, 0.25), 0.5F) && near(cl::q3_wave_at(w, 0.75), 0));
  w.cycle = br::Cycle::square;
  CHECK(near(cl::q3_wave_at(w, 0.1), 0.5F) && near(cl::q3_wave_at(w, 0.6), 0));
  w.cycle = br::Cycle::saw;
  CHECK(near(cl::q3_wave_at(w, 0.5), 0.375F));
}

TEST(a_material_of_several_or_moving_stages_is_drawn_stage_by_stage) {
  const br::MaterialBook book = book_of(
      "plain\n{\n{\nmap ui/a.tga\nblendfunc blend\n}\n}\n"
      "glow\n{\n{\nmap ui/a.tga\nblendfunc add\n}\n}\n"
      "detail\n{\n{\nmap ui/d.tga\nblendFunc GL_DST_COLOR GL_SRC_COLOR\n}\n}\n"
      "spin\n{\n{\nclampmap ui/r.tga\nblendfunc add\ntcmod rotate 100\n}\n}\n"
      "logo\n{\n{\nmap ui/t.tga\nblendfunc filter\n}\n{\nmap ui/t.tga\nblendfunc add\n"
      "rgbgen wave sin .25 .25 0 5\n}\n}\n");
  CHECK(!cl::q3_material_layered(*material(book, "plain")));
  CHECK(!cl::q3_material_layered(*material(book, "glow")));
  CHECK(cl::q3_material_layered(*material(book, "detail")));
  CHECK(cl::q3_material_layered(*material(book, "spin")));
  CHECK(cl::q3_material_layered(*material(book, "logo")));
}

TEST(a_layered_picture_draws_each_stage_as_its_box_inside_its_square) {
  cl::Q3HudArt art;
  art.white_gain = 2;
  art.seconds = 0.5;
  cl::Q3HudPicture pic;
  cl::Q3HudStage darken;  // a filter: what is below scaled, its colour before the screen's lift
  darken.image = grey(8, 8);
  darken.blend = ui::Blend::multiply;
  darken.colour = br::ColourFrom::identity;
  cl::Q3HudStage pulse;  // added light riding a wave
  pulse.image = grey(8, 8);
  pulse.blend = ui::Blend::plus;
  pulse.colour = br::ColourFrom::wave;
  pulse.colour_wave = {br::Cycle::sine, 0.25F, 0.25F, 0, 1};
  br::CoordMove slide;
  slide.kind = br::MoveKind::scroll;
  slide.scroll[1] = 0.2F;
  pulse.moves.push_back(slide);
  cl::Q3HudStage spin;  // a held picture turning, its box kept inside the square
  spin.image = grey(8, 8);
  spin.blend = ui::Blend::plus;
  spin.clamp = true;
  br::CoordMove turn;
  turn.kind = br::MoveKind::rotate;
  turn.rotate_speed = 90;
  spin.moves.push_back(turn);
  pic.stages = {darken, pulse, spin};

  ui::DrawList dl;
  dl.begin(640, 480);
  const ui::Rect square{100, 50, 200, 100};
  cl::q3_hud_draw_picture(dl, art, pic, square, 0, 0, 1, 1, ui::Color{1, 0, 0, 1});
  const std::vector<ui::Cmd>& cmds = dl.cmds();
  CHECK_MSG(cmds.size() == 3, std::to_string(cmds.size()));
  if (cmds.size() != 3) return;
  for (const ui::Cmd& c : cmds) CHECK(near(c.clip.x, 100) && near(c.clip.w, 200));
  CHECK(cmds[0].box.blend == ui::Blend::multiply);
  CHECK(near(cmds[0].box.fill.stops[0].color.r, 1));  // white by its script, read before the lift
  CHECK(cmds[1].box.blend == ui::Blend::plus && cmds[1].box.tile);
  CHECK(near(cmds[1].box.fill.stops[0].color.r, 0.25F));  // sin at half a turn: the base alone
  CHECK(near(cmds[1].box.uv.y, 0.1F * 8));  // slid a tenth of its height in half a second
  CHECK(near(cmds[2].box.rotation, 45 * 3.14159265F / 180) && !cmds[2].box.tile);
  CHECK(near(cmds[2].box.rect.w, 200));  // a held picture's box stays the square's size
}
