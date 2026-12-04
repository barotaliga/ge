// Tests: Quake III Arena's HUD figures turned as models
// (games/shooters_edge/q3/client/q3_hud_figures.cpp): a model's surfaces as one mesh with their
// pictures stacked, a material's stages painted into one picture, the eye's view of a figure
// (fitted or set at a distance, turned as the game turns it, narrowed with distance), and the
// drawer falling back to the flat picture for a model that cannot be turned.
//
// ge:summary Tests: Quake III Arena's HUD figures: the stacked mesh, painted stages, the eye's view
// ge:keywords test q3 hud figure q3_figure_mesh q3_paint_material q3_figure_view q3_hud_figure
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_hud_figures_test.cpp
#include <cmath>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/client/q3_hud_figures.hpp"

namespace {

namespace hud = shooters_edge::hud;
namespace client = shooters_edge::client;
namespace ui = ge::ui;
namespace morph = ge::morph;
namespace brush = ge::brush;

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
  const ge::overview::Mesh mesh = client::q3_figure_mesh(model, nullptr, both);
  CHECK(mesh.tw == 16 && mesh.th == 20 && mesh.tex.size() == size_t{16} * 20 * 4);
  CHECK(mesh.pos.size() == 18 && mesh.idx.size() == 6 && mesh.idx[3] == 3);
  // The second surface's texels lie under the first's: its rectangle starts four rows down.
  CHECK(mesh.rect[0] == 0 && mesh.rect[1] == 0 && mesh.rect[2] == 8 && mesh.rect[3] == 4);
  CHECK(mesh.rect[12 + 1] == 4 && mesh.rect[12 + 2] == 16 && mesh.rect[12 + 3] == 16);
  CHECK(mesh.st[8] == 8 && mesh.st[9] == 4);          // (0.5, 0) of the second picture
  CHECK(mesh.tex[0] == 255 && mesh.tex[1] == 0);      // the first picture's red
  CHECK(mesh.tex[256] == 0 && mesh.tex[257] == 255);  // four rows of sixteen texels down
  const client::Q3FigureBox box = client::q3_figure_box(mesh);
  CHECK(box.lo[2] == 0 && box.hi[2] == 8 && box.hi[0] == 4);
  // A skin file dresses a surface in another material; one with no picture is left out.
  morph::SkinFile skin;
  skin.pairs = {{"h_low", "skins/high"}, {"h_high", "skins/none"}};
  const ge::overview::Mesh worn = client::q3_figure_mesh(model, &skin, both);
  CHECK(worn.th == 16 && worn.pos.size() == 9 && worn.idx.size() == 3 && worn.pos[2] == 0);
  CHECK(client::q3_figure_mesh(model, nullptr, [](std::string_view) {
          return static_cast<const ui::Image*>(nullptr);
        }).idx.empty());
}

TEST(a_material_s_stages_are_painted_over_one_another_as_its_script_blends_them) {
  const ui::Image shine = ui::make_image(2, 2, {0.5F, 0.5F, 0.5F, 1});
  ui::Image trim = ui::make_image(4, 4, {1, 1, 0, 0});  // clear, but for its first texel
  trim.rgba[3] = 255;
  const auto pictures = [&](std::string_view name) {
    return name == "shine" ? &shine : name == "trim" ? &trim : nullptr;
  };
  brush::Material m;
  m.stages.resize(2);
  m.stages[0].layers[0].frames.push_back({brush::PictureKind::file, "shine"});
  m.stages[0].layers[0].coords = brush::CoordsFrom::environment;
  m.stages[1].layers[0].frames.push_back({brush::PictureKind::file, "trim"});
  m.stages[1].src = brush::Factor::src_alpha;
  m.stages[1].dst = brush::Factor::one_minus_src_alpha;
  const ui::Image painted = client::q3_paint_material(m, pictures);
  // The size of the picture laid by the surface's coordinates; the mirror under it as its mean.
  CHECK(painted.width == 4 && painted.height == 4);
  CHECK(painted.rgba[0] == 255 && painted.rgba[1] == 255 && painted.rgba[2] == 0);
  CHECK(painted.rgba[4] == 128 && painted.rgba[5] == 128 && painted.rgba[6] == 128);
  CHECK(painted.rgba[3] == 255 && painted.rgba[7] == 255);
  // Added light adds; a stage with no picture the files hold is passed over.
  m.stages[1].src = m.stages[1].dst = brush::Factor::one;
  CHECK(client::q3_paint_material(m, pictures).rgba[4] == 255);
  m.stages[1].layers[0].frames[0].name = "nowhere";
  const ui::Image mirror_only = client::q3_paint_material(m, pictures);
  CHECK(mirror_only.width == 2 && mirror_only.rgba[0] == 128);
  m.stages[0].layers[0].frames[0].name = "nowhere";
  CHECK(client::q3_paint_material(m, pictures).empty());
}

TEST(a_figure_is_fitted_or_set_at_its_distance_and_turned_as_the_game_turns_it) {
  ge::overview::Mesh mesh;
  mesh.pos = {2, 1, 0, 2, 1, 10, 0, 0, 5};  // a box 10 tall, its middle 5 up and half a unit left
  const client::Q3FigureBox box = client::q3_figure_box(mesh);
  std::vector<float> seen;
  hud::Q3HudOp op;
  op.yaw = 0, op.away = 70;
  // 70 units off, the eye sees 37.52 units up and down a picture: 100 pixels of them.
  double px = client::q3_figure_view(mesh, box, op, false, 100, seen);
  CHECK(near(px, 100 / (2 * 70 * 0.268)));
  // The point at the model's origin height stays on the eye line; one to the left is drawn left,
  // and one nearer the eye than the origin... none here is: all are farther, so drawn smaller.
  CHECK(near(seen[1], 72) && near(seen[0], -1 * 70.0 / 72) && near(seen[2], 0));
  CHECK(near(seen[3 + 2], 10 * 70.0 / 72));
  // Lifted: every point that much higher before the eye's narrowing.
  op.lift = -10;
  client::q3_figure_view(mesh, box, op, false, 100, seen);
  CHECK(near(seen[3 + 2], 0) && near(seen[2], -10 * 70.0 / 72));
  // Turned half round, what was ahead of the origin is nearer the eye and left becomes right.
  op.lift = 0, op.yaw = 180;
  client::q3_figure_view(mesh, box, op, false, 100, seen);
  CHECK(near(seen[1], 68) && near(seen[0], 1 * 70.0 / 68));
  // Fitted: a head fills seven tenths of the picture's height, another figure half, its box's
  // middle on the eye line.
  op.away = 0, op.yaw = 0;
  px = client::q3_figure_view(mesh, box, op, true, 100, seen);
  CHECK(near(px, 100 / (2 * 0.7 * 10)));
  CHECK(near(seen[6 + 2], 0));  // the point at the box's middle height, at the origin's depth
  px = client::q3_figure_view(mesh, box, op, false, 100, seen);
  CHECK(near(px, 100 / (2 * 0.5 * 10)));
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

TEST(a_figure_already_built_is_drawn_once_until_its_turn_or_its_size_changes) {
  client::Q3HudArt art;
  client::Q3HudFigures figures;
  client::Q3HudFigures::Built& built = figures.built["models/box.md3"];
  built.mesh.pos = {-4, -4, -4, 4, -4, -4, 0, 4, 4};
  built.mesh.st = {0, 0, 1, 0, 0, 1};
  built.mesh.rect = {0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 2, 2};
  built.mesh.idx = {0, 1, 2};
  built.mesh.tex.assign(16, 255);
  built.mesh.tw = built.mesh.th = 2;
  built.box = client::q3_figure_box(built.mesh);
  hud::Q3HudOp op;
  op.kind = hud::Q3HudOp::Kind::figure;
  op.name = "models/box.md3";
  op.yaw = 90, op.away = 40;
  const ui::Image* first = client::q3_hud_figure(figures, art, op, 0, 32);
  CHECK(first != nullptr && first->width == 32 && first->height == 32 && figures.drawn == 1);
  bool inked = false;
  for (size_t i = 3; i < first->rgba.size(); i += 4) inked = inked || first->rgba[i] != 0;
  CHECK(inked);
  const uint64_t was = first->revision;
  CHECK(client::q3_hud_figure(figures, art, op, 0, 32) == first && figures.drawn == 1);
  op.yaw = 100;
  CHECK(client::q3_hud_figure(figures, art, op, 0, 32) == first && figures.drawn == 2);
  CHECK(first->revision == was + 1);  // the same picture, to be uploaded again
  CHECK(client::q3_hud_figure(figures, art, op, 0, 64)->width == 64 && figures.drawn == 3);
  // Another place in the list keeps its own picture.
  CHECK(client::q3_hud_figure(figures, art, op, 1, 32) != first && figures.drawn == 4);
}

}  // namespace
