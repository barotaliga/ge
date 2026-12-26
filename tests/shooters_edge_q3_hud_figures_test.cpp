// Tests: Quake III Arena's HUD figures turned as models
// (games/shooters_edge/q3/client/q3_hud_figures.cpp): a model's surfaces as one mesh with their
// pictures stacked, a material's stages laid over one another as its script says, the pose of a
// figure before the eye (fitted or set at a distance, turned as the game turns it), and the
// drawer falling back to the flat picture for a model that cannot be turned.
//
// ge:summary Tests: Quake III Arena's HUD figures: the stacked mesh, a script's stages, the pose
// ge:keywords test q3 hud figure skinned_mesh q3_banner_of q3_figure_pose q3_hud_figure
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_hud_figures_test.cpp
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/figure_art.hpp"
#include "shooters_edge/q3/client/q3_hud_figures.hpp"

namespace {

namespace hud = shooters_edge::hud;
namespace client = shooters_edge::client;
namespace ui = ge::ui;
namespace morph = ge::morph;
namespace brush = ge::brush;

// A square card 18 units wide facing back along x, worn flat by one part of `layers`.
client::Q3HudFigures::Built card(std::vector<shooters_edge::menu::Q3BannerLayer> layers) {
  client::Q3HudFigures::Built built;
  built.model.pos = {0, 9, -9, 0, -9, -9, 0, -9, 9, 0, 9, 9};
  built.model.normal = {-1, 0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0};
  built.model.st = {0, 1, 1, 1, 1, 0, 0, 0};
  built.model.idx = {0, 1, 2, 0, 2, 3};
  built.model.parts.push_back({0, 6, std::move(layers), false});
  built.box = client::q3_figure_box(built.model.pos, built.model.idx);
  return built;
}

// `built`'s red in the middle of a picture nine pixels across, 20 units off, the sun at `to_sun`.
int middle(const client::Q3HudFigures::Built& built, ge::shooter::Vec3f to_sun) {
  hud::Q3HudOp op;
  op.away = 20;
  const auto pose = client::q3_figure_pose(built.box, op, false);
  const ui::Image shot = client::q3_draw_figure(built, pose, to_sun, 9, 9, 0);
  return shot.rgba[size_t{4 * 9 + 4} * 4];
}

shooters_edge::menu::Q3BannerLayer layer_in(uint8_t level) {
  shooters_edge::menu::Q3BannerLayer l;
  l.picture = ui::make_image(2, 2, {0, 0, 0, 1});
  for (size_t i = 0; i < 16; ++i)
    if (i % 4 != 3) l.picture.rgba[i] = level;
  return l;
}

// Two surfaces of one triangle each, the second 8 units higher.
morph::Model two_surfaces() {
  morph::Model m;
  morph::Frame f;
  f.positions = {0, 0, 0, 4, 0, 0, 0, 4, 0, 0, 0, 8, 4, 0, 8, 0, 4, 8};
  m.frames.push_back(f);
  m.st = {0, 0, 1, 0, 0, 1, 0, 0, 0.5F, 0, 0, 0.5F};
  m.indices = {0, 1, 2, 3, 4, 5};
  m.surfaces = {{"h_low", {"skins/low"}, 0, 3, 0, 3}, {"h_high", {"skins/high"}, 3, 3, 3, 3}};
  return m;
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-3; }

TEST(a_model_s_surfaces_are_one_mesh_with_their_pictures_stacked_and_the_bare_left_out) {
  const ui::Image low = ui::make_image(8, 4, {1, 0, 0, 1});
  const ui::Image high = ui::make_image(16, 16, {0, 1, 0, 1});
  const morph::Model model = two_surfaces();
  const auto both = [&](std::string_view name) {
    return name == "skins/low" ? &low : name == "skins/high" ? &high : nullptr;
  };
  const ge::overview::Mesh mesh = ge::classic::skinned_mesh(model, 0, nullptr, both);
  CHECK(mesh.tw == 16 && mesh.th == 20 && mesh.tex.size() == size_t{16} * 20 * 4);
  CHECK(mesh.pos.size() == 18 && mesh.idx.size() == 6 && mesh.idx[3] == 3);
  // The second surface's texels lie under the first's: its rectangle starts four rows down.
  CHECK(mesh.rect[0] == 0 && mesh.rect[1] == 0 && mesh.rect[2] == 8 && mesh.rect[3] == 4);
  CHECK(mesh.rect[12 + 1] == 4 && mesh.rect[12 + 2] == 16 && mesh.rect[12 + 3] == 16);
  CHECK(mesh.st[8] == 8 && mesh.st[9] == 0);          // (0.5, 0) within the second rectangle
  CHECK(mesh.tex[0] == 255 && mesh.tex[1] == 0);      // the first picture's red
  CHECK(mesh.tex[256] == 0 && mesh.tex[257] == 255);  // four rows of sixteen texels down
  const client::Q3FigureBox box = client::q3_figure_box(mesh.pos, mesh.idx);
  CHECK(box.lo[2] == 0 && box.hi[2] == 8 && box.hi[0] == 4);
  // A skin file dresses a surface in another material; one with no picture is left out.
  morph::SkinFile skin;
  skin.pairs = {{"h_low", "skins/high"}, {"h_high", "skins/none"}};
  const ge::overview::Mesh worn = ge::classic::skinned_mesh(model, 0, &skin, both);
  CHECK(worn.th == 16 && worn.pos.size() == 9 && worn.idx.size() == 3 && worn.pos[2] == 0);
  CHECK(ge::classic::skinned_mesh(model, 0, nullptr, [](std::string_view) {
          return static_cast<const ui::Image*>(nullptr);
        }).idx.empty());
}

TEST(a_material_s_stages_are_laid_over_one_another_as_its_script_says) {
  morph::Model model;
  morph::Frame frame;
  frame.positions = {0, 9, -9, 0, -9, -9, 0, -9, 9, 0, 9, 9};
  model.frames.push_back(frame);
  model.st = {0, 1, 1, 1, 1, 0, 0, 0};
  model.indices = {0, 1, 2, 0, 2, 3};  // counter-clockwise as the eye sees it
  model.surfaces.push_back({"box", {"models/box"}, 0, 4, 0, 6});
  brush::Material m;
  m.name = "models/box", m.scripted = true;
  m.stages.resize(2);
  m.stages[0].layers[0].frames.push_back({brush::PictureKind::file, "under"});
  m.stages[1].layers[0].frames.push_back({brush::PictureKind::file, "over"});
  m.stages[0].colour = brush::ColourFrom::diffuse_light;
  float clear = 0;  // the upper picture's alpha
  const auto shown = [&] {
    client::Q3HudFigures::Built built;
    built.model = shooters_edge::menu::q3_banner_of(
        model, [&](std::string_view) { return &m; },
        [&](std::string_view name) -> std::optional<ui::Image> {
          if (name == "under") return ui::make_image(4, 4, {0.2F, 0, 0, 1});
          if (name == "over") return ui::make_image(4, 4, {0.4F, 0, 0, clear});
          return std::nullopt;
        },
        false);
    built.box = client::q3_figure_box(built.model.pos, built.model.idx);
    return middle(built, {1, 0, 0});  // the sun behind it: 182 parts of 255
  };
  const int under = 36;  // 51 in that light
  // Laid over it by its alpha: nothing of it, all of it in its own colours at their full strength.
  m.stages[1].src = brush::Factor::src_alpha, m.stages[1].dst = brush::Factor::one_minus_src_alpha;
  m.stages[1].colour = brush::ColourFrom::identity;
  CHECK(std::abs(shown() - under) <= 1);
  clear = 1;
  CHECK(std::abs(shown() - 204) <= 1);
  // Added: on top of it. Multiplied: that share of it.
  m.stages[1].src = m.stages[1].dst = brush::Factor::one;
  m.stages[1].colour = brush::ColourFrom::identity_lighting;
  CHECK(std::abs(shown() - (under + 102)) <= 1);
  m.stages[1].src = brush::Factor::dst_colour, m.stages[1].dst = brush::Factor::zero;
  CHECK(std::abs(shown() - 15) <= 1);
  // A stage with no picture the files hold is passed over; cut by its alpha, nothing is there.
  m.stages[1].layers[0].frames[0].name = "nowhere";
  CHECK(std::abs(shown() - under) <= 1);
  m.stages[0].layers[0].frames[0].name = "over";
  m.stages[0].alpha_test = brush::AlphaTest::from_128;
  CHECK(std::abs(shown() - 73) <= 1);
  clear = 0;
  CHECK(shown() == 0);
  // From behind nothing is there, unless its script shows both sides.
  clear = 1;
  std::swap(model.indices[1], model.indices[2]), std::swap(model.indices[4], model.indices[5]);
  CHECK(shown() == 0);
  m.cull = brush::Cull::none;
  CHECK(std::abs(shown() - 73) <= 1);
}

TEST(a_figure_is_fitted_or_set_at_its_distance_and_turned_as_the_game_turns_it) {
  // A box 10 tall, its middle 5 up and half a unit left.
  const std::vector<float> pos = {2, 1, 0, 2, 1, 10, 0, 0, 5, 99, 99, 99};
  const std::vector<uint32_t> idx = {0, 1, 2};  // the last point is no triangle's
  const client::Q3FigureBox box = client::q3_figure_box(pos, idx);
  CHECK(box.lo[0] == 0 && box.hi[0] == 2 && box.hi[1] == 1 && box.hi[2] == 10);
  hud::Q3HudOp op;
  op.yaw = 0, op.away = 70, op.lift = -10;
  auto pose = client::q3_figure_pose(box, op, false);
  CHECK(near(pose.origin[0], 70) && near(pose.origin[1], 0) && near(pose.origin[2], -10));
  CHECK(near(pose.axis[0][0], 1) && near(pose.axis[1][1], 1) && near(pose.axis[2][2], 1));
  CHECK(near(pose.reach_w, 0.268) && near(pose.reach_h, 0.268));
  // Turned half round, what was ahead of the origin is nearer the eye and left becomes right.
  op.yaw = 180;
  pose = client::q3_figure_pose(box, op, false);
  CHECK(near(pose.axis[0][0], -1) && near(pose.axis[1][1], -1) && near(pose.axis[2][2], 1));
  // Fitted: a head fills seven tenths of the picture's height, another figure half, its box's
  // middle on the eye line.
  op.away = 0, op.yaw = 0;
  pose = client::q3_figure_pose(box, op, true);
  CHECK(near(pose.origin[0] * 0.268, 7) && near(pose.origin[1], 0.5) && near(pose.origin[2], -5));
  CHECK(near(client::q3_figure_pose(box, op, false).origin[0] * 0.268, 5));
}

TEST(with_no_files_a_figure_is_its_flat_picture_and_the_drawer_draws_that) {
  client::Q3HudArt art;
  art.pictures["icons/iconr_yellow"].image = ui::make_image(32, 32, {1, 1, 1, 1});
  client::Q3HudFigures figures;
  hud::Q3HudOp op;
  op.kind = hud::Q3HudOp::Kind::figure;
  op.x = 470, op.y = 432, op.w = 48, op.h = 48;
  op.name = "models/powerups/armor/armor_yel.md3";
  op.fallback = "icons/iconr_yellow";
  CHECK(client::q3_hud_figure(figures, art, op, 0, 48) == nullptr);
  CHECK(figures.built.size() == 1 && figures.drawn == 0);
  ui::DrawList dl;
  dl.begin(640, 480);
  const std::vector<hud::Q3HudOp> ops{op};
  client::draw_q3_hud(dl, art, ops, 640, 480, &figures);
  CHECK(dl.size() == 1);
  CHECK(dl.cmds()[0].box.image == &client::q3_hud_picture(art, "icons/iconr_yellow")->image);
}

TEST(a_figure_is_lit_by_the_sun_of_the_map_s_sky_and_past_its_own_colours) {
  // The sun: the last material worn that sets one; the renderer's own where none does.
  brush::MaterialBook book;
  std::vector<brush::Texture> worn(2);
  worn[0].name = "textures/walls/plain", worn[1].name = "textures/skies/dusk";
  CHECK(client::q3_figure_sun(book, worn) == client::kQ3NoSun);
  const brush::ScriptFile script{
      "scripts/sky.shader",
      "textures/skies/dusk\n{\nq3map_sun 1 1 1 80 90 30\n{\nmap $whiteimage\n}\n}\n"};
  book = brush::read_materials({&script, 1});
  const ge::shooter::Vec3f sun = client::q3_figure_sun(book, worn);
  CHECK(near(sun.x, 0) && near(sun.y, std::sqrt(0.75F)) && near(sun.z, 0.5F));

  // A grey card square to the eye: only the light all round from behind it, both from before it.
  shooters_edge::menu::Q3BannerLayer grey = layer_in(100);
  grey.lit = true;
  CHECK(std::abs(middle(card({grey}), {1, 0, 0}) - 71) <= 1);    // 182 parts of 255
  CHECK(std::abs(middle(card({grey}), {-1, 0, 0}) - 130) <= 1);  // and 150 more
  shooters_edge::menu::Q3BannerLayer pale = layer_in(250);
  pale.lit = true;
  CHECK(middle(card({pale}), {-1, 0, 0}) == 255);
  // What shows its own colours has them whatever the light, at twice their texels when full.
  shooters_edge::menu::Q3BannerLayer own = layer_in(60);
  own.gain = 2;
  CHECK(middle(card({own}), {1, 0, 0}) == 120 && middle(card({own}), {-1, 0, 0}) == 120);
  // A thing of ours is a plain mesh, in the same light.
  client::Q3HudFigures::Built ours;
  ours.mesh.pos = card({}).model.pos, ours.mesh.idx = {0, 1, 2, 0, 2, 3};
  ours.mesh.st = {0, 0, 1, 0, 1, 1, 0, 1};
  ours.mesh.rect = {0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 2, 2};
  ours.mesh.tex = grey.picture.rgba, ours.mesh.tw = ours.mesh.th = 2;
  CHECK(std::abs(middle(ours, {1, 0, 0}) - 71) <= 1);
  CHECK(std::abs(middle(ours, {-1, 0, 0}) - 130) <= 1);
}

TEST(a_picture_drawn_small_is_read_from_its_halved_copies) {
  // Columns of black and white far narrower than a pixel: their mean, not one of the two.
  shooters_edge::menu::Q3BannerLayer fine = layer_in(0);
  fine.picture = ui::make_image(256, 256, {0, 0, 0, 1});
  for (size_t i = 0; i < fine.picture.rgba.size(); ++i)
    if (i % 4 != 3 && (i / 4) % 2 == 0) fine.picture.rgba[i] = 200;
  for (int size = 128; size > 0; size /= 2)
    fine.smaller.push_back(ui::make_image(size, size, {100 / 255.0F, 0, 0, 1}));
  CHECK(std::abs(middle(card({fine}), {1, 0, 0}) - 100) <= 1);
}

TEST(a_figure_already_built_is_drawn_once_until_its_turn_or_its_size_changes) {
  client::Q3HudArt art;
  client::Q3HudFigures figures;
  client::Q3HudFigures::Built& built = figures.built["models/box.md3"];
  built = card({layer_in(255)});
  hud::Q3HudOp op;
  op.kind = hud::Q3HudOp::Kind::figure;
  op.name = "models/box.md3";
  op.yaw = 0, op.away = 40;
  const ui::Image* first = client::q3_hud_figure(figures, art, op, 0, 32);
  CHECK(first != nullptr && first->width == 32 && first->height == 32 && figures.drawn == 1);
  bool inked = false;
  for (size_t i = 3; i < first->rgba.size(); i += 4) inked = inked || first->rgba[i] != 0;
  CHECK(inked);
  const uint64_t was = first->revision;
  CHECK(client::q3_hud_figure(figures, art, op, 0, 32) == first && figures.drawn == 1);
  op.yaw = 10;
  CHECK(client::q3_hud_figure(figures, art, op, 0, 32) == first && figures.drawn == 2);
  CHECK(first->revision == was + 1);  // the same picture, to be uploaded again
  CHECK(client::q3_hud_figure(figures, art, op, 0, 64)->width == 64 && figures.drawn == 3);
  // One with a stage that moves is drawn again when the clock has.
  built.model.parts[0].layers[0].moves.emplace_back();
  client::q3_hud_figure(figures, art, op, 0, 64);
  CHECK(figures.drawn == 3);
  art.seconds = 1;
  client::q3_hud_figure(figures, art, op, 0, 64);
  CHECK(figures.drawn == 4);
  // Another place in the list keeps its own picture.
  CHECK(client::q3_hud_figure(figures, art, op, 1, 32) != first && figures.drawn == 5);
}

}  // namespace
