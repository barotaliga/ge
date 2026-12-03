// LAB `morph-joined`: A THIRD-FAMILY MODEL'S PARTS JOINED BY THEIR TAGS. Two small models made
// here (a post whose top tips and rises over two frames, and a vane of two surfaces) are written
// by the fixture writer, read back, and the vane hung on the post's tag while the post is
// blended between its frames (tags.hpp, blend.hpp): drawn at the older frame, halfway, and the
// newer one.
//
// The numbers: the files' bytes, the surfaces, tags and frames read back; how far a direction
// lands from itself through the file's two-byte packing, at worst, and how far off unit length; how
// far the vane's place halfway lies from the middle of the tag's two places; a skin file's pairs
// and the material it picks for each surface; and the level of detail a model of three levels is
// drawn at, by how far off it stands. Everything is made here, so the pictures and the digest are
// the same everywhere.
//
// ge:summary Lab: third-family models joined by a tag, blended between frames, levels by distance
// ge:keywords lab morph morph-joined tag hung_on tag_between blend_frames packed-normal skin-file
// ge:keywords detail_level md3 third-family
// ge:skill morph labs
// ge:test tests/morph_tags_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "lab/lab.hpp"
#include "lab/model_view.hpp"
#include "lab/raster.hpp"
#include "morph/blend.hpp"
#include "morph/read.hpp"
#include "morph/skin_file.hpp"
#include "morph/tags.hpp"
#include "morph/write.hpp"

namespace mo = ge::morph;
namespace lab = ge::lab;
namespace libm = ge::core::libm;

namespace {

constexpr double kPi = 3.14159265358979323846;

// A ring of `sides` corners of radius `r` at height `z`, appended to `at`.
void ring(std::vector<float>& at, int sides, float r, float z, float lean) {
  for (int i = 0; i < sides; ++i) {
    const double turn = 2 * kPi * i / sides;
    at.insert(at.end(), {r * float(libm::cos(turn)) + lean, r * float(libm::sin(turn)), z});
  }
}

// Each vertex's direction from the faces round it, packed as the file packs one.
std::vector<uint16_t> packed_ways(const std::vector<float>& p, const std::vector<uint32_t>& idx) {
  std::vector<float> sum(p.size(), 0.0f);
  for (size_t t = 0; t + 2 < idx.size(); t += 3) {
    const float* a = &p[size_t(idx[t]) * 3];
    const float* b = &p[size_t(idx[t + 1]) * 3];
    const float* c = &p[size_t(idx[t + 2]) * 3];
    const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const float e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                        e1[0] * e2[1] - e1[1] * e2[0]};
    for (size_t k = 0; k < 3; ++k) {
      for (size_t j = 0; j < 3; ++j) sum[size_t(idx[t + k]) * 3 + j] += n[j];
    }
  }
  std::vector<uint16_t> out;
  for (size_t v = 0; v * 3 < sum.size(); ++v) {
    float* n = &sum[v * 3];
    const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int k = 0; k < 3; ++k) n[k] /= len > 0 ? len : 1.0f;
    out.push_back(mo::pack_normal(n));
  }
  return out;
}

// A six-sided post 40 units tall; on its second frame its top leans 10 units forward and its
// tag, on the top, rises 6 and tips a quarter of a right angle with it.
mo::Model post() {
  constexpr int kSides = 6;
  mo::Model m;
  for (int row = 0; row < 2; ++row) {
    for (int i = 0; i < kSides; ++i) {
      m.st.push_back(float(i) / kSides);
      m.st.push_back(float(row));
    }
  }
  for (uint32_t i = 0; i < kSides; ++i) {
    const uint32_t j = (i + 1) % kSides;
    for (const uint32_t v : {i, j, kSides + j, i, kSides + j, kSides + i}) m.indices.push_back(v);
  }
  mo::Surface side;
  side.name = "post";
  side.materials.push_back("models/lab/post.tga");
  side.vertex_count = kSides * 2;
  side.index_count = uint32_t(m.indices.size());
  m.surfaces.push_back(side);
  m.tag_names = {"tag_top"};
  for (int f = 0; f < 2; ++f) {
    mo::Frame frame;
    frame.name = f == 0 ? "rest" : "lean";
    ring(frame.positions, kSides, 8, 0, 0);
    ring(frame.positions, kSides, 5, f == 0 ? 40.0f : 46.0f, f == 0 ? 0.0f : 10.0f);
    frame.packed_normals = packed_ways(frame.positions, m.indices);
    frame.min = {-8, -8, 0};
    frame.max = {18, 8, 46};
    mo::TagPose top;
    top.origin = {f == 0 ? 0.0f : 10.0f, 0, f == 0 ? 40.0f : 46.0f};
    if (f == 1) {  // tipped forward about the left axis
      const float c = float(libm::cos(kPi / 8)), s = float(libm::sin(kPi / 8));
      top.axis = {{{c, 0, -s}, {0, 1, 0}, {s, 0, c}}};
    }
    frame.tags.push_back(top);
    m.frames.push_back(std::move(frame));
  }
  return m;
}

// A vane of two surfaces: a flat blade pointing forward and a short grip under it.
mo::Model vane() {
  mo::Model m;
  mo::Frame frame;
  frame.name = "vane";
  const float blade[4][3] = {{0, -6, 0}, {26, 0, 0}, {0, 6, 0}, {0, 0, 5}};
  const float grip[4][3] = {{-3, -3, -8}, {3, -3, -8}, {0, 3, -8}, {0, 0, 0}};
  const uint32_t faces[12] = {0, 1, 3, 1, 2, 3, 2, 0, 3, 0, 2, 1};
  const char* names[2] = {"v_blade", "v_grip"};
  for (int part = 0; part < 2; ++part) {
    mo::Surface s;
    s.name = names[part];
    s.materials.push_back(std::string("models/lab/") + (part == 0 ? "blade" : "grip") + ".tga");
    s.first_vertex = uint32_t(frame.positions.size() / 3);
    s.vertex_count = 4;
    s.first_index = uint32_t(m.indices.size());
    s.index_count = 12;
    for (const auto& corner : part == 0 ? blade : grip) {
      frame.positions.insert(frame.positions.end(), corner, corner + 3);
      m.st.insert(m.st.end(), {corner[0] / 26, corner[1] / 6});
    }
    for (const uint32_t i : faces) m.indices.push_back(s.first_vertex + i);
    m.surfaces.push_back(s);
  }
  frame.packed_normals = packed_ways(frame.positions, m.indices);
  frame.min = {-3, -6, -8};
  frame.max = {26, 6, 5};
  m.frames.push_back(std::move(frame));
  return m;
}

// `mesh` (a model between frames) standing at `at`, appended to `s` as the labs' shape: z up
// becomes y up, a unit a centimetre; a vertex's material is its surface's number plus `first`.
void add_to(lab::Shape& s, const mo::Model& m, const mo::Blended& mesh, const mo::TagPose& at,
            uint8_t first) {
  const auto turned = [&](const float* q, bool place, std::vector<float>& out) {
    float w[3];
    for (size_t k = 0; k < 3; ++k) {
      w[k] = (place ? at.origin[k] : 0.0f) + q[0] * at.axis[0][k] + q[1] * at.axis[1][k] +
             q[2] * at.axis[2][k];
    }
    const float scale = place ? 0.01f : 1.0f;
    out.insert(out.end(), {w[0] * scale, w[2] * scale, -w[1] * scale});
  };
  for (size_t part = 0; part < m.surfaces.size(); ++part) {
    const mo::Surface& surface = m.surfaces[part];
    for (uint32_t i = 0; i < surface.index_count; ++i) {
      const size_t v = m.indices[surface.first_index + i];
      turned(&mesh.positions[v * 3], true, s.pos);
      turned(&mesh.directions[v * 3], false, s.nrm);
      s.part.push_back(uint8_t(first + part));
      s.top.push_back(0);
      s.idx.push_back(uint32_t(s.idx.size()));
    }
  }
}

void run(lab::Lab& lab) {
  const std::vector<uint8_t> post_file = mo::write_model3(post());
  const std::vector<uint8_t> vane_file = mo::write_model3(vane());
  mo::Model base, hung;
  std::string error;
  if (!mo::read_model(post_file, "post.md3", &base, &error) ||
      !mo::read_model(vane_file, "vane.md3", &hung, &error)) {
    lab.fail(error, "next: the writer and the reader disagree; run tests/morph_read_test.cpp");
    return;
  }
  lab.metric("post.file-bytes", double(post_file.size()), "bytes");
  lab.metric("vane.file-bytes", double(vane_file.size()), "bytes");
  lab.metric("post.frames", double(base.frames.size()), "count");
  lab.metric("post.tags", double(base.tag_names.size()), "count");
  lab.metric("post.surfaces", double(base.surfaces.size()), "count");
  lab.metric("vane.surfaces", double(hung.surfaces.size()), "count");
  lab.metric("vane.triangles", double(hung.indices.size()) / 3.0, "count");

  // A direction through the file's packing: the worst miss over a sweep of the sphere.
  double worst = 0, long_or_short = 0;
  for (int a = 0; a <= 36; ++a) {
    for (int b = 0; b < 72; ++b) {
      const double tip = kPi * a / 36, round = 2 * kPi * b / 72;
      const float way[3] = {float(libm::sin(tip) * libm::cos(round)),
                            float(libm::sin(tip) * libm::sin(round)), float(libm::cos(tip))};
      float back[3];
      mo::unpack_normal(mo::pack_normal(way), back);
      // The angle between the two, by the chord between them once `back` is of unit length
      // (the table leaves it a little off).
      const double len = std::sqrt(double(back[0]) * back[0] + double(back[1]) * back[1] +
                                   double(back[2]) * back[2]);
      double chord = 0;
      for (int k = 0; k < 3; ++k) {
        const double d = double(way[k]) - double(back[k]) / len;
        chord += d * d;
      }
      worst = std::max(worst, 2 * libm::asin(std::min(1.0, std::sqrt(chord) / 2)) * 180 / kPi);
      long_or_short = std::max(long_or_short, std::fabs(len - 1));
    }
  }
  lab.metric("packed-direction.worst-miss", worst, "degrees");
  lab.metric("packed-direction.off-unit-length", long_or_short, "length");

  // The vane's place halfway between the frames against the middle of the tag's two places.
  mo::TagPose first, last, half;
  mo::tag_between(base, "tag_top", 0, 1, 0, &first);
  mo::tag_between(base, "tag_top", 0, 1, 1, &last);
  mo::tag_between(base, "tag_top", 0, 1, 0.5f, &half);
  double off = 0;
  for (size_t k = 0; k < 3; ++k) {
    off = std::max(off, std::fabs(double(half.origin[k]) -
                                  (double(first.origin[k]) + double(last.origin[k])) / 2));
  }
  lab.metric("tag.halfway-off-the-middle", off, "units");
  if (mo::tag_index(base, "tag_none") != -1 || mo::tag_index(base, "TAG_TOP") != -1 ||
      mo::tag_index(base, "tag_top") != 0) {
    lab.fail("a tag is not found by its own name, letter for letter, and by no other",
             "next: read tag_index (genres/morph/tags.cpp)");
  }

  // A skin file: the blade dressed anew, the grip left to the model's own material.
  const mo::SkinFile skin = mo::read_skin_file("v_blade,models/lab/blade_red.tga\ntag_top,\n");
  lab.metric("skin.pairs", double(skin.pairs.size()), "count");
  lab::LabTable dressed{
      "The vane's surfaces and their materials", {"surface", "its own", "by the skin file"}, {}};
  for (const mo::Surface& surface : hung.surfaces) {
    dressed.rows.push_back({surface.name, std::string(mo::surface_material(surface, nullptr, 0)),
                            std::string(mo::surface_material(surface, &skin, 0))});
  }
  lab.table(dressed);

  // The level of detail of a model with three levels, by how far ahead it stands (a view 73.74
  // degrees tall).
  const float reach = mo::frame_reach(base.frames[0]);
  const float upright = float(1.0 / libm::tan(73.74 * kPi / 360));
  lab::LabTable levels{
      "The post's level of detail by distance, of three", {"units ahead", "level"}, {}};
  for (const float ahead : {50.0f, 200.0f, 400.0f, 600.0f, 1000.0f, 2000.0f}) {
    levels.rows.push_back(
        {std::to_string(int(ahead)), std::to_string(mo::detail_level(3, reach, ahead, upright))});
  }
  lab.table(levels);
  lab.metric("post.reach", reach, "units");

  ge::assets::Model look;
  look.materials.push_back({"post", {0.45f, 0.47f, 0.52f}});
  look.materials.push_back({"blade", {0.75f, 0.30f, 0.22f}});
  look.materials.push_back({"grip", {0.30f, 0.55f, 0.35f}});
  constexpr int kW = 300, kH = 320;
  lab::Picture pic = lab::create_picture(kW * 3, kH, {24, 26, 32});
  lab::Shape shapes[3];
  const float backs[3] = {1.0f, 0.5f, 0.0f};
  for (int i = 0; i < 3; ++i) {
    mo::Blended mesh;
    mo::blend_frames(base, 0, 1, backs[i], &mesh);
    add_to(shapes[i], base, mesh, {}, 0);
    mo::TagPose tag;
    mo::tag_between(base, "tag_top", 0, 1, 1.0f - backs[i], &tag);
    mo::blend_frames(hung, 0, 0, 0, &mesh);
    add_to(shapes[i], hung, mesh, mo::hung_on({}, tag), 1);
  }
  const lab::ViewCam cam = lab::orbit_cam(lab::shape_box(shapes[2]), 60, 15);
  for (int i = 0; i < 3; ++i) {
    lab::ViewStyle style;
    style.wire = true;
    style.floor = false;
    lab::draw_shape(pic, i * kW, 0, kW, kH, cam, look, shapes[i], style);
  }
  lab.shot({"joined",
            "A VANE HUNG ON A POST'S TAG: THE OLDER FRAME, HALFWAY, THE NEWER",
            "The post leans and grows between its two frames; the vane sits on the tag on its "
            "top and tips with it.",
            "the vane stays on the post's top in all three and tips forward as the post leans; "
            "the middle picture lies between the other two",
            {{"frames", "rest, lean"}, {"tag", "tag_top"}}},
           pic);
}

const lab::LabSpec kSpec{
    "morph-joined",
    lab::LabKind::picture,
    "plugin:morph",
    "genres/morph/tags.hpp",
    "morph",
    "Does a third-family model keep its surfaces, tags and directions through a file, and does a "
    "part hung on a tag follow it between two frames?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
