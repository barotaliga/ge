// The `gpu-sprites` lab's figures, staged and checked.
//
// ge:summary Stages the gpu-sprites lab's figures and checks sides, shadows, order and the stage
// ge:keywords lab gpu sprites figure sides mirrored recolour shadow painted stage cost
// ge:skill render labs
#include "lab/labs/gpu_sprites_figures.hpp"

#include <cstdlib>
#include <string>

#include "core/libm/libm.hpp"
#include "lab/labs/sprite_figure.hpp"
#include "render/sprite_set.hpp"

namespace ge::lab::sprite_figures {

namespace {

namespace gr = render;
namespace sf = sprite_figure;

constexpr uint32_t kShirts = 4;
constexpr uint32_t kWalker = sf::kSteps * sf::kDrawnSides;  // pictures a shirt
constexpr uint32_t kLantern = kWalker * kShirts, kFlash = kLantern + 1;
constexpr uint32_t kNumbers = kFlash + 3;  // past the lantern's two and the two large ones
constexpr float kScale = 0.04f;

gr::FrameView eye_at(double y, double z, double pitch) {
  gr::FrameView v;
  v.eye[1] = y;
  v.eye[2] = z;
  v.pitch = pitch;
  v.fov_y = 0.8;
  v.sun_elevation = 0.7;
  v.sun_azimuth = 2.4;
  v.altitude_m = 300;
  return v;
}

// The walker at (x, z) heading `heading`, as `v`'s eye sees him.
gr::SpriteDraw walker(const gr::FrameView& v, uint32_t first, uint32_t shirt, uint32_t step,
                      double x, double z, double heading, gr::SpriteBlend blend) {
  gr::SpriteDraw d;
  d.position[0] = d.last[0] = x;
  d.position[2] = d.last[2] = z;
  d.facing = gr::SpriteFacing::parallel_upright;
  d.scale = kScale;
  d.smooth = false;
  d.blend = blend;
  const gr::SpriteSet set = sf::walker_set(first + shirt * kWalker);
  gr::show_side(set, step, gr::sprite_side(d.position, heading, v.eye, 8), d);
  return d;
}

gr::SpriteDraw on_stage(uint32_t frame, double x, double y, gr::SpriteBlend blend) {
  gr::SpriteDraw d;
  d.frame = frame;
  d.facing = gr::SpriteFacing::stage;
  d.position[0] = x;
  d.position[1] = y;
  d.scale = 1;
  d.smooth = false;
  d.blend = blend;
  return d;
}

// How many pixels differ between two pictures in columns [x0, x1).
int changed(const Picture& a, const Picture& b, int x0, int x1) {
  int n = 0;
  for (int y = 0; y < a.height; ++y) {
    for (int x = x0; x < x1; ++x) {
      const size_t i =
          (static_cast<size_t>(y) * static_cast<size_t>(a.width) + static_cast<size_t>(x)) * 4;
      int d = 0;
      for (size_t k = 0; k < 3; ++k) d += std::abs(a.rgba[i + k] - b.rgba[i + k]);
      n += d > 6 ? 1 : 0;
    }
  }
  return n;
}

double mean(const Picture& p) {
  double sum = 0;
  for (size_t i = 0; i < p.rgba.size(); i += 4) sum += p.rgba[i] + p.rgba[i + 1] + p.rgba[i + 2];
  return sum / (static_cast<double>(p.rgba.size()) * 0.75);
}

}  // namespace

uint32_t add_frames(std::vector<gr::SpriteFrame>& frames) {
  const auto first = static_cast<uint32_t>(frames.size());
  const std::vector<uint8_t> palette = sf::palette();
  const std::vector<ge::vfs::HoledPicture> walk = sf::walker();
  for (uint8_t shirt = 0; shirt < kShirts; ++shirt) {
    const std::vector<uint8_t> table = sf::shirt_table(static_cast<uint8_t>(sf::kShirt + shirt));
    for (const ge::vfs::HoledPicture& n : walk)
      frames.push_back(gr::colour_picture(n, palette, table));
  }
  for (bool lit : {false, true}) frames.push_back(gr::colour_picture(sf::lantern(lit), palette));
  // Two pictures nearly a page each, drawn by nothing: every other one lands past the first page.
  for (int i = 0; i < 2; ++i) {
    gr::SpriteFrame f;
    f.width = 2000;
    f.height = 1100;
    f.rgba.assign(size_t{f.width} * f.height * 4, 255);
    frames.push_back(std::move(f));
  }
  // The walker once more as numbers, coloured as they are drawn.
  for (const ge::vfs::HoledPicture& n : walk) frames.push_back(gr::number_frame(n));
  return first;
}

gr::SpriteShadow shadow_look() {
  gr::SpriteShadow s;
  s.looks = {{0, 2}, {0, -2}, {0, 2}, {2, 0}, {0, -2}, {-2, 0}, {0, 2}};
  s.column_step = 3;
  s.row_step = 1;
  for (float& k : s.keep) k = 0.45f;
  return s;
}

void set_colours(ge::gpu::Device& device, gr::Sprites& sprites) {
  std::vector<uint8_t> tables;
  for (uint8_t shirt = 0; shirt < kShirts; ++shirt) {
    const std::vector<uint8_t> t = sf::shirt_table(static_cast<uint8_t>(sf::kShirt + shirt));
    tables.insert(tables.end(), t.begin(), t.end());
  }
  gr::set_sprite_colours(device, sprites, sf::palette(), tables);
}

std::vector<std::string> shot_ids() { return {"sides", "recoloured", "shadow", "stage"}; }

void shoot(Lab& lab, uint32_t first, int width, const Draw& draw) {
  using B = gr::SpriteBlend;
  const gr::FrameView v = eye_at(1.3, 0, -0.08);
  {
    std::vector<gr::SpriteDraw> row;
    for (uint32_t k = 0; k < 8; ++k) {
      // Each turned an eighth more to its left, so the eye sees side k.
      const double x = -3.15 + 0.9 * k;
      const double to_eye[3] = {x, 0, 5};
      const double bearing = 3.141592653589793 + core::libm::atan2(to_eye[0], to_eye[2]);
      row.push_back(walker(v, first, 0, k % 2, x, 5, bearing - k * 0.7853981633974483, B::cutout));
    }
    lab.shot({"sides",
              "A FIGURE FROM ITS EIGHT SIDES",
              "One walker eight times, each turned an eighth further, from its front round by its "
              "right hand. Five pictures are drawn; the last three are mirrors.",
              "left to right: the face, then its right side coming round, the pack and the back of "
              "the head in the middle, then its left side; the last three mirror the second to "
              "fourth; every foot on one line",
              {{"sides", "8 from 5 pictures"}}},
             draw(v, row, {}).pic, Det::measured);
  }
  {
    std::vector<gr::SpriteDraw> row;
    for (uint32_t k = 0; k < kShirts; ++k) {
      row.push_back(walker(v, first, k, 0, -1.8 + 1.2 * k, 4, 2.7, B::cutout));
    }
    const Picture coloured = draw(v, row, {}).pic;
    for (uint32_t k = 0; k < kShirts; ++k) {
      row[k].frame += kNumbers - k * kWalker;
      row[k].palette.table = k + 1;
    }
    const int off = changed(coloured, draw(v, row, {}).pic, 0, width);
    lab.metric("recoloured.numbers-differ", off, "px", Det::measured);
    if (off != 0) {
      lab.fail("the same figures drawn from palette numbers differ from the ones coloured first",
               "Check texel in engine/render/sprites.wgsl and set_sprite_colours. Skill: render.");
    }
    lab.shot({"recoloured",
              "FOUR SHIRTS FROM ONE PICTURE",
              "The same palette numbers coloured through four tables.",
              "green, red, blue and gold shirts with the same shading; skin, legs and pack alike",
              {{"tables", "4"}}},
             coloured, Det::measured);
  }
  {
    // Farthest first in the list or not, the order is the distance's: a red one behind a shadow, a
    // shadow over a shadow, a gold one before a shadow.
    const double face = 3.0;
    std::vector<gr::SpriteDraw> scene = {walker(v, first, 3, 0, 1.55, 3.6, face, B::painted),
                                         walker(v, first, 0, 0, -1.1, 4, face, B::shadow),
                                         walker(v, first, 1, 0, -1.4, 4.6, face, B::painted),
                                         walker(v, first, 0, 1, 0.15, 4.4, face, B::shadow),
                                         walker(v, first, 0, 0, 0.35, 4, face, B::shadow),
                                         walker(v, first, 0, 1, 1.3, 4, face, B::shadow)};
    const Picture still = draw(v, scene, {}).pic;
    for (gr::SpriteDraw& d : scene) d.shadow_start = 3;
    const Picture moved = draw(v, scene, {}).pic;
    std::vector<gr::SpriteDraw> solid = {scene[0], scene[2]};
    const Picture bare = draw(v, solid, {}).pic;
    lab.shot(
        {"shadow",
         "THE SHADOW LOOK",
         "Three places: a shadow before a red walker, a shadow before another shadow, a gold "
         "walker before a shadow. A shadow is the picture behind it, darkened, each pixel read "
         "two off.",
         "the red shirt seen through the first shadow, broken up; the pair in the middle darker "
         "where they overlap; the gold walker whole in front of the last",
         {{"keep", "0.45"}, {"looks", "7"}}},
        still, Det::measured);
    lab.metric("shadow.level", mean(still), "level", Det::measured);
    lab.metric("shadow.level-without", mean(bare), "level", Det::measured);
    const int shimmer = changed(still, moved, 0, width);
    lab.metric("shadow.pixels-moved", shimmer, "px", Det::measured);
    if (mean(still) >= mean(bare)) {
      lab.fail("the shadows darken nothing",
               "Check fs_shadow in engine/render/sprites.wgsl and that bind_sprite_targets ran. "
               "Skill: render.");
    }
    if (shimmer == 0) {
      lab.fail("a shadow's pattern stands still when shadow_start moves",
               "Check the start in info.w in engine/render/sprites.cpp. Skill: render.");
    }
  }
  {
    const gr::SpriteStage stage{320, 200};
    std::vector<gr::SpriteDraw> scene = {walker(v, first, 2, 0, 0.5, 5, 3.0, B::cutout)};
    const Picture bare = draw(v, scene, stage).pic;
    scene.push_back(on_stage(first + kLantern, 200, 200, B::cutout));
    scene.back().outdoor = 0;
    scene.back().glow = 0.5f;
    scene.push_back(on_stage(first + kFlash, 200, 200, B::cutout));
    scene.back().outdoor = 0;
    scene.back().glow = 1;
    scene.push_back(on_stage(first + kLantern, 70, 200, B::shadow));
    scene.push_back(on_stage(first + kWalker, 20, 60, B::cutout));
    scene.back().mirrored = true;
    const Picture pic = draw(v, scene, stage).pic;
    lab.shot(
        {"stage",
         "BEFORE THE EYE, ON A STAGE OF 320 BY 200",
         "A held lantern with its flash laid on it, the same lantern as a shadow, and a small "
         "figure in the corner, placed in the stage's pixels over the world.",
         "the lantern at the bottom right of the middle with a bright flame; its shadow to the "
         "left, darkening the ground; a red walker in the top left corner; the blue walker "
         "behind it all",
         {{"stage", "320 x 200"}}},
        pic, Det::measured);
    // The right edge lies past everything on the stage.
    lab.metric("stage.pixels-changed", changed(bare, pic, 0, width), "px", Det::measured);
    if (changed(bare, pic, width * 9 / 10, width) != 0) {
      lab.fail("a picture on the stage reached where nothing was placed",
               "Check SpriteFacing::stage in engine/render/sprites.cpp. Skill: render.");
    }
  }
  {
    std::vector<gr::SpriteDraw> crowd;
    crowd.reserve(1000);
    for (uint32_t i = 0; i < 1000; ++i) {
      crowd.push_back(walker(v, first, i % kShirts, i % 2, -20 + (i * 37 % 400) * 0.1,
                             4 + (i * 91 % 1000) * 0.04, i * 0.7, B::painted));
    }
    double ms = 0;
    for (int k = 0; k < 3; ++k) ms = draw(v, crowd, {}).ms;
    lab.metric("figures-1000.sprites-gpu-ms", ms, "ms", Det::measured);
    for (uint32_t i = 0; i < crowd.size(); i += 50) crowd[i].blend = B::shadow;
    for (int k = 0; k < 3; ++k) ms = draw(v, crowd, {}).ms;
    lab.metric("figures-1000-20-shadows.sprites-gpu-ms", ms, "ms", Det::measured);
  }
}

}  // namespace ge::lab::sprite_figures
