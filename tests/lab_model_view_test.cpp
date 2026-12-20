// engine/lab's model view, sheets and reference sheets over the test model: a shape posed from
// a clip, the levels of detail read off the meshes' names, a joint's region, the camera framing
// the whole box, faces turned away left undrawn, a material's picture drawn through uv with its
// cut-outs, and a reference file parsed and laid out.
//
// ge:summary Tests the labs' model view, the model sheets and the reference sheets
// ge:keywords test lab model-view shape lod region orbit framing reference parse_refs sheet
// ge:keywords textured uv cut-out
// ge:skill labs testing
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "assets/pose.hpp"
#include "assets/test_model.hpp"
#include "check.hpp"
#include "lab/model_compare.hpp"
#include "lab/model_sheets.hpp"
#include "lab/model_view.hpp"
#include "lab/png.hpp"
#include "temp_dir.hpp"

using namespace ge::lab;
namespace a = ge::assets;
namespace fs = std::filesystem;

namespace {

constexpr Rgba kBack{24, 26, 32};

// Pixels in [x0, x0 + w) x [y0, y0 + h) that are not the background.
int drawn(const Picture& p, int x0, int y0, int w, int h) {
  int n = 0;
  for (int y = y0; y < y0 + h; ++y) {
    for (int x = x0; x < x0 + w; ++x) {
      const uint8_t* c = &p.rgba[(size_t(y) * size_t(p.width) + size_t(x)) * 4];
      n += (c[0] != kBack.r || c[1] != kBack.g || c[2] != kBack.b) ? 1 : 0;
    }
  }
  return n;
}

ViewStyle plain() {
  ViewStyle s;
  s.floor = false;
  s.background = kBack;
  return s;
}

// A 1 m square facing +z, its uv across it, of material 0; and a model whose material 0 has a
// picture four texels wide: red, red, blue, blue, the last alpha `last_alpha`.
Shape square(bool uv) {
  Shape s;
  s.pos = {-0.5f, 0, 0, 0.5f, 0, 0, 0.5f, 1, 0, -0.5f, 1, 0};
  s.nrm = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
  s.part = {0, 0, 0, 0};
  s.top = {0, 0, 0, 0};
  if (uv) s.uv = {0, 1, 1, 1, 1, 0, 0, 0};
  s.idx = {0, 1, 2, 0, 2, 3};
  return s;
}
a::Model pictured(int32_t texture, uint8_t last_alpha) {
  a::Model m;
  m.materials.push_back({});
  m.materials[0].texture = texture;
  a::Image im;
  im.width = 4;
  im.height = 1;
  im.rgba = {230, 20, 20, 255, 230, 20, 20, 255, 20, 20, 230, 255, 20, 20, 230, last_alpha};
  m.images.push_back(im);
  return m;
}
Picture draw_square(const a::Model& m, const Shape& s) {
  Picture p = create_picture(64, 64, kBack);
  draw_shape(p, 0, 0, 64, 64, axis_cam(shape_box(s), "front"), m, s, plain());
  return p;
}
// Pixels whose red (blue) is well over their blue (red).
void reds_and_blues(const Picture& p, int* reds, int* blues) {
  *reds = *blues = 0;
  for (size_t i = 0; i + 3 < p.rgba.size(); i += 4) {
    *reds += p.rgba[i] > p.rgba[i + 2] + 60 ? 1 : 0;
    *blues += p.rgba[i + 2] > p.rgba[i] + 60 ? 1 : 0;
  }
}

}  // namespace

TEST(a_material_picture_colours_the_faces_through_uv) {
  const Picture tex = draw_square(pictured(0, 255), square(true));
  int reds = 0, blues = 0;
  reds_and_blues(tex, &reds, &blues);
  CHECK_MSG(reds > 300 && blues > 300, std::to_string(reds) + " red, " + std::to_string(blues));
  CHECK_MSG(std::abs(reds - blues) <= reds / 10,
            std::to_string(reds) + " red against " + std::to_string(blues) + " blue");
  // Without uv, or without a picture, the square is its material's plain colour, byte for byte
  // as before pictures were drawn.
  const Picture plain_sq = draw_square(pictured(-1, 255), square(false));
  CHECK(draw_square(pictured(0, 255), square(false)).rgba == plain_sq.rgba);
  CHECK(draw_square(pictured(-1, 255), square(true)).rgba == plain_sq.rgba);
  CHECK(draw_square(pictured(5, 255), square(true)).rgba == plain_sq.rgba);
  reds_and_blues(plain_sq, &reds, &blues);
  CHECK(reds == 0 && blues == 0);
}

TEST(a_texel_under_half_alpha_is_not_drawn) {
  const int whole = drawn(draw_square(pictured(0, 255), square(true)), 0, 0, 64, 64);
  const int cut = drawn(draw_square(pictured(0, 0), square(true)), 0, 0, 64, 64);
  // The last texel is a quarter of the square; bilinear blends it into its neighbours, so the
  // hole is an eighth to a quarter of it.
  CHECK_MSG(cut < whole * 15 / 16 && cut > whole * 5 / 8,
            std::to_string(cut) + " of " + std::to_string(whole) + " px drawn");
}

TEST(a_shape_keeps_its_meshes_uv) {
  a::Model m = a::make_test_model();
  CHECK(shape_at(m, -1, 0).uv.empty());
  a::Mesh& first = m.meshes[0];
  first.uv.assign(size_t{first.vertex_count()} * 2, 0.25f);
  const Shape s = shape_at(m, -1, 0);
  CHECK(s.uv.size() == s.part.size() * 2);
  CHECK(s.uv[0] == 0.25f && s.uv[1] == 0.25f);
}

TEST(a_shape_is_every_vertex_posed) {
  const a::Model m = a::make_test_model();
  size_t vertices = 0, indices = 0;
  for (const a::Mesh& mesh : m.meshes) {
    vertices += mesh.vertex_count();
    indices += mesh.indices.size();
  }
  const Shape rest = shape_at(m, -1, 0);
  CHECK(rest.part.size() == vertices && rest.top.size() == vertices);
  CHECK(rest.pos.size() == vertices * 3 && rest.idx.size() == indices);
  CHECK(rest.bones.size() == m.joints.size());
  // The limb stands 1 m tall from the origin at rest; the wave bends it, so its box moves.
  const a::Box box = shape_box(rest);
  CHECK(std::fabs(box.min[1]) < 1e-4 && box.max[1] > 0.99f);
  const Shape bent = shape_at(m, a::find_clip(m, "wave"), 0.5);
  CHECK(std::fabs(shape_box(bent).max[0] - box.max[0]) > 0.05f);
}

TEST(levels_of_detail_come_from_the_names) {
  a::Model m = a::make_test_model();
  const size_t first = m.meshes.size();
  a::Mesh coarse = m.meshes[0];
  coarse.name = m.meshes[0].name + ".lod1";
  m.meshes.push_back(coarse);
  a::Mesh far = m.meshes[0];
  far.name = m.meshes[0].name + "_lod2";
  m.meshes.push_back(far);
  const LodGroups lods = lod_groups(m);
  CHECK(lods.most == 3);
  CHECK(lods.names.size() == first);
  CHECK(lods.levels[0][1] == static_cast<int>(first));
  CHECK(lods.levels[0][2] == static_cast<int>(first) + 1);
  // A group with fewer levels gives its last at a deeper one.
  const std::vector<int> at2 = meshes_at_lod(lods, 2);
  CHECK(at2.size() == first && at2[0] == static_cast<int>(first) + 1);
  for (size_t g = 1; g < first; ++g) CHECK(at2[g] == static_cast<int>(g));
}

TEST(a_region_is_the_skin_a_joint_moves_most) {
  const a::Model m = a::make_test_model();
  const Shape rest = shape_at(m, -1, 0);
  float centre[3], radius = 0;
  CHECK(region_of(m, rest, a::find_joint(m, "fin"), 0, centre, &radius));
  // The fin sits on the wrist, high on the limb; the root's own skin is low.
  CHECK(centre[1] > 0.7f && radius > 0 && radius < 0.4f);
  float low[3], r2 = 0;
  CHECK(region_of(m, rest, a::find_joint(m, "root"), 0, low, &r2));
  CHECK(low[1] < centre[1]);
  CHECK(!region_of(m, rest, 99, 0, low, &r2));
}

TEST(the_orbit_frames_the_whole_model) {
  const a::Model m = a::make_test_model();
  const Shape rest = shape_at(m, -1, 0);
  const a::Box box = shape_box(rest);
  for (double az : {0.0, 45.0, 90.0, 200.0}) {
    Picture p = create_picture(96, 96, kBack);
    draw_shape(p, 0, 0, 96, 96, orbit_cam(box, az, 15), m, rest, plain());
    const int all = drawn(p, 0, 0, 96, 96);
    const int inner = drawn(p, 2, 2, 92, 92);
    CHECK_MSG(all > 200, "az " + std::to_string(az) + ": " + std::to_string(all) + " px drawn");
    CHECK_MSG(all == inner, "az " + std::to_string(az) + ": the model touches the panel's edge");
  }
}

TEST(the_front_and_the_back_are_mirrors) {
  // Orthographic from the front and the back, the limb at rest is the same silhouette mirrored:
  // a face turned away is never drawn, so each side shows only its own faces.
  const a::Model m = a::make_test_model();
  const Shape rest = shape_at(m, -1, 0);
  const a::Box box = shape_box(rest);
  Picture front = create_picture(64, 64, kBack), back = create_picture(64, 64, kBack);
  draw_shape(front, 0, 0, 64, 64, axis_cam(box, "front"), m, rest, plain());
  draw_shape(back, 0, 0, 64, 64, axis_cam(box, "back"), m, rest, plain());
  const int f = drawn(front, 0, 0, 64, 64), b = drawn(back, 0, 0, 64, 64);
  CHECK(f > 100);
  CHECK_MSG(std::abs(f - b) <= f / 20, std::to_string(f) + " vs " + std::to_string(b));
}

TEST(the_sheets_are_their_sizes) {
  const a::Model m = a::make_test_model();
  const Shape rest = shape_at(m, -1, 0);
  const Picture turn = turntable_sheet(m, rest, 0, 64);
  CHECK(turn.width == 4 * 64 && turn.height == 2 * (64 + 14));
  const Picture axes = axes_sheet(m, rest, 0, 64);
  CHECK(axes.width == 4 * 64);
  std::string missing;
  const std::vector<int> joints = detail_joints(m, "fin,nose", 8, &missing);
  CHECK(joints.size() == 1 && missing == "nose");
  CHECK(!detail_joints(m, "", 8, &missing).empty());
  std::vector<size_t> tris;
  lod_sheet(m, [&](int) { return shape_at(m, -1, 0); }, 1, 0, 64, &tris);
  CHECK(tris.size() == 1 && tris[0] == rest.idx.size() / 3);
}

TEST(a_reference_file_reads_and_lays_out) {
  const fs::path dir = fs::temp_directory_path() / "ge_lab_model_view_test";
  fs::create_directories(dir);
  Picture photo = create_picture(80, 120, {200, 200, 210});
  CHECK(write_png((dir / "ref.png").string(), photo));
  {
    std::ofstream f(dir / "refs.txt");
    f << "# a comment\n\n";
    f << "ref=ref.png crop=10,20,40,60 az=0..90:30 el=5 pose=rest label=\"THE LIMB\"\n";
    f << "ref=ref.png az=45\n";
  }
  std::vector<RefRow> rows;
  std::string error;
  CHECK_MSG(parse_refs((dir / "refs.txt").string(), rows, &error), error);
  CHECK(rows.size() == 2);
  CHECK(rows[0].azimuths.size() == 4 && rows[0].azimuths[3] == 90);
  CHECK(rows[0].crop[2] == 40 && rows[0].label == "THE LIMB" && rows[0].elevation == 5);
  CHECK(rows[1].pose == "rest" && rows[1].azimuths.size() == 1);

  const a::Model m = a::make_test_model();
  const PoseFn pose_of = [&](const std::string& pose, int, Shape& shape, double* fy,
                             std::string* err) {
    if (pose != "rest") {
      *err = "no pose " + pose;
      return false;
    }
    shape = shape_at(m, -1, 0);
    *fy = 0;
    return true;
  };
  Picture sheet;
  CHECK_MSG(reference_sheet(rows, m, pose_of, 60, ViewStyle{}, sheet, &error), error);
  // The first row: a 40 x 60 crop at 60 px tall, then four panels as wide.
  CHECK(sheet.width >= 6 + 40 * 5 + 6 * 5);
  CHECK(sheet.height > 2 * 60);

  {
    std::ofstream f(dir / "bad.txt");
    f << "ref=ref.png zoom=2\n";
  }
  rows.clear();
  CHECK(!parse_refs((dir / "bad.txt").string(), rows, &error));
  CHECK(error.find("zoom") != std::string::npos);
  ge::test::clear_dir(dir);
}
