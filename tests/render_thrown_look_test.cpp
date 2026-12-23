// Thrown fire and seeking bolts as the engine draws them (engine/render/thrown_look.hpp): the film
// bright first and out at its end, nothing at a frame's rim; a billow the two nearest frames, the
// same size on the screen when lifted; a strip's discs along it; a bolt's strands as segments; the
// lights where the fire and the bolts' ends are.
//
// ge:summary Tests: the fire film, billow and strip sprites, bolts as beam segments, both's lights
// ge:keywords test render flamethrower thrown-fire film seeking-bolt bolt_beam lights sprites
// ge:skill render testing
#include <cmath>
#include <memory>
#include <vector>

#include "check.hpp"
#include "render/thrown_look.hpp"

namespace gr = ge::render;
namespace pt = ge::particles;

namespace {

bool near(double got, double want, double within) { return std::abs(got - want) <= within; }

double light_of(const gr::SpriteFrame& f) {
  double sum = 0;
  for (size_t i = 3; i < f.rgba.size(); i += 4) sum += f.rgba[i];
  return sum / (255.0 * f.width * f.height);
}

}  // namespace

TEST(the_film_flares_up_and_goes_out_inside_its_frame) {
  const auto film = gr::fire_film(16, 48);
  CHECK(film.size() == 16);
  double most = 0;
  for (const auto& f : film) {
    most = std::max(most, light_of(f));
    for (size_t i = 0; i < 48; ++i) {
      CHECK(f.rgba[i * 4 + 3] == 0 && f.rgba[(size_t{47} * 48 + i) * 4 + 3] == 0);
      CHECK(f.rgba[i * f.width * 4 + 3] == 0);
    }
  }
  CHECK(most > 0.15 && light_of(film[0]) > 0.05);
  CHECK(light_of(film[12]) < 0.5 * most && light_of(film[15]) == 0);
}

TEST(a_billow_is_its_two_nearest_frames_lifted_but_no_larger_to_the_eye) {
  pt::FireDrawn fire;
  fire.billows.push_back({{0, 0, 10}, 2, 2, 0.5f, 0.25f, 0.8f});
  gr::FireSprites look;
  look.film = 3;
  look.film_frames = 11;
  look.film_px = 50;
  const double eye[3] = {0, 0, 0};
  std::vector<gr::SpriteDraw> out;
  gr::fire_sprites(fire, look, eye, 0.5, out);
  CHECK(out.size() == 2 && out[0].frame == 5 && out[1].frame == 6);
  CHECK(near(out[0].colour[3] + out[1].colour[3], 0.8, 1e-6));
  CHECK(near(out[0].position[2], 10 - 0.3, 1e-6));
  CHECK(near(50 * out[0].scale / out[0].position[2], 1.0 / 10, 1e-6));
  CHECK(out[0].blend == gr::SpriteBlend::add && out[0].roll == 0.5f);
}

TEST(a_strip_is_discs_along_its_line_in_its_colour) {
  pt::FireDrawn fire;
  fire.points = {{{0, 0, 0}, 0.1f, 1, 0}, {{4, 0, 0}, 0.5f, 1, 4}};
  fire.strips = {{pt::FireStripKind::jet, 0, 2}};
  const gr::FireSprites look;
  const double eye[3] = {0, 0, -5};
  std::vector<gr::SpriteDraw> out;
  gr::fire_sprites(fire, look, eye, 1, out);
  CHECK(out.size() > 30 && out.size() <= 160);
  for (size_t i = 1; i < out.size(); ++i) {
    CHECK(out[i].position[0] > out[i - 1].position[0] && out[i].scale > out[i - 1].scale);
    CHECK(out[i].frame == look.disc && out[i].colour[0] == look.jet_rgb[0]);
  }
  CHECK(out.back().position[0] > 3.8);
}

TEST(bolts_become_one_beam_and_light_their_ends) {
  const double from[3] = {1, 2, 3}, to[3] = {9, 2, 3};
  const pt::BoltLook look;
  pt::BoltDrawn bolts;
  pt::draw_bolt(look, from, to, true, 5, 0, from, bolts);
  pt::draw_bolt(look, from, to, false, 6, 0, from, bolts);
  auto shape = std::make_unique<gr::BeamShape>();
  gr::bolt_beam(bolts, from, look.width, 1, *shape);
  CHECK(shape->count == static_cast<int>(bolts.points.size() - bolts.strands.size()));
  CHECK(shape->seg[0].a[0] == 0 && shape->seg[0].width_a == 1);
  CHECK(near(shape->seg[10].b[0], 8, 1e-5));
  CHECK(shape->seg[21].glow < shape->seg[11].glow);

  std::vector<pt::BoltMark> marks(3);
  marks[0].kind = pt::MarkKind::wall;
  marks[1].kind = pt::MarkKind::air;
  gr::LocalLight lights[4];
  const gr::BeamLook beam;
  CHECK(gr::bolt_lights(beam, from, marks, lights) == 2);
  CHECK(lights[0].candela == beam.root_cd && lights[1].candela == beam.hit_cd);
}

TEST(a_stream_lights_where_it_burns) {
  std::vector<pt::FirePart> parts(20);
  for (size_t i = 0; i < parts.size(); ++i) {
    parts[i].at[0] = static_cast<double>(i);
    parts[i].size = 1;
    parts[i].burnt = static_cast<float>(i) / 20;
  }
  gr::LocalLight lights[3];
  CHECK(gr::fire_lights(parts, 1, 10, 1, lights) == 3);
  CHECK(lights[0].candela > lights[2].candela && lights[0].position[0] < lights[1].position[0]);
  CHECK(lights[0].colour[0] > lights[0].colour[2]);
}
