// The compressed vertex model (kits/morph/compressed.hpp): the direction table's rings, a tag's
// angles turned into axes, a model written with base and compressed frames read back into the
// same view (positions within the format's steps, normals within a ring's step, tags in place),
// and the damage it refuses.
//
// ge:summary Tests the compressed vertex model: the table, tag axes, a round trip, refusals
// ge:keywords test morph mdc idpc compressed-frame base-frame normal-table tag_axes
// ge:skill morph testing
#include <cmath>
#include <cstring>
#include <string>

#include "check.hpp"
#include "morph/compressed.hpp"
#include "morph/read.hpp"
#include "morph/tags.hpp"

namespace mo = ge::morph;

namespace {

bool near(float a, float b, float within) { return std::fabs(a - b) <= within; }

// Four corners, one surface, three frames: at rest, nudged (fits a compressed frame), and moved
// far (a new base); one tag that moves and turns.
mo::Model tetra() {
  mo::Model m;
  m.st = {0, 0, 1, 0, 0, 1, 1, 1};
  m.indices = {0, 1, 2, 0, 2, 3, 0, 3, 1, 1, 3, 2};
  m.source_vertex = {0, 1, 2, 3};
  mo::Surface s;
  s.name = "body";
  s.materials = {"models/fixture/skin.tga"};
  s.vertex_count = 4;
  s.index_count = 12;
  m.surfaces = {s};
  m.skin_paths = {"models/fixture/skin.tga"};
  m.tag_names = {"tag_head"};
  const float rest[12] = {0, 0, 0, 16, 0, 0, 0, 16, 0, 0, 0, 16};
  for (int f = 0; f < 3; f++) {
    mo::Frame fr;
    fr.name = "f" + std::to_string(f);
    for (int i = 0; i < 12; i++) {
      float v = rest[i];
      if (f == 1) v += (i % 3 == 0) ? 1.5f : -0.75f;
      if (f == 2) v += 40.0f;
      fr.positions.push_back(v);
    }
    for (int v = 0; v < 4; v++) {
      const float n[3] = {f == 1 ? 1.0f : 0.0f, 0, f == 1 ? 0.0f : 1.0f};
      fr.packed_normals.push_back(mo::pack_normal(n));
    }
    mo::TagPose t;
    t.origin = {float(f) * 2, 1, 24};
    if (f > 0) t.axis = mo::tag_axes(0, 90, 0);
    fr.tags = {t};
    m.frames.push_back(fr);
  }
  return m;
}

int32_t word_at(const std::vector<uint8_t>& b, size_t at) {
  int32_t v;
  std::memcpy(&v, b.data() + at, 4);
  return v;
}

}  // namespace

TEST(the_direction_table_rings_the_up_axis) {
  const auto first = mo::compressed_normal(0);
  CHECK(near(first[0], 1, 1e-6f) && near(first[1], 0, 1e-6f) && near(first[2], 0, 1e-6f));
  // The equator's eighth point is a quarter turn round; the first ring below starts at index 32.
  const auto quarter = mo::compressed_normal(8);
  CHECK(near(quarter[1], 1, 1e-6f));
  CHECK(mo::compressed_normal(32)[2] < 0 && mo::compressed_normal(144)[2] > 0);
  // The last ring is the nearest the top, 11.25 degrees from it.
  CHECK(
      near(mo::compressed_normal(252)[2], float(std::cos(11.25 * 3.14159265358979 / 180)), 1e-6f));
  for (int i = 0; i < 256; i++) {
    const auto d = mo::compressed_normal(i);
    CHECK(near(d[0] * d[0] + d[1] * d[1] + d[2] * d[2], 1, 1e-5f));
  }
}

TEST(a_tags_angles_turn_into_forward_left_and_up) {
  const auto rest = mo::tag_axes(0, 0, 0);
  CHECK(rest[0][0] == 1 && rest[1][1] == 1 && rest[2][2] == 1);
  const auto turned = mo::tag_axes(0, 90, 0);
  CHECK(near(turned[0][1], 1, 1e-6f) && near(turned[1][0], -1, 1e-6f) &&
        near(turned[2][2], 1, 1e-6f));
  // Pitch down tips forward below the plane; roll right lifts the left axis.
  CHECK(mo::tag_axes(30, 0, 0)[0][2] < 0);
  CHECK(mo::tag_axes(0, 0, 30)[1][2] > 0);
}

TEST(a_compressed_model_reads_back_into_the_same_view) {
  const mo::Model m = tetra();
  const std::vector<uint8_t> file = mo::write_model_compressed(m);
  // The surface keeps two base frames (0 and 2) and one compressed frame (1).
  const size_t surface = size_t(word_at(file, 104));
  CHECK(word_at(file, surface + 72) == 1);
  CHECK(word_at(file, surface + 76) == 2);
  mo::Model back;
  std::string error;
  CHECK(mo::read_model(file, "fixture.mdc", &back, &error));
  CHECK(error.empty());
  CHECK(back.frames.size() == 3 && back.vertex_count() == 4 && back.indices == m.indices);
  CHECK(back.surfaces.size() == 1 && back.surfaces[0].name == "body");
  CHECK(back.skin_paths == m.skin_paths && back.tag_names == m.tag_names);
  for (size_t f = 0; f < 3; f++) {
    for (size_t i = 0; i < 12; i++)
      CHECK(near(back.frames[f].positions[i], m.frames[f].positions[i], 1.0f / 128 + 0.025f));
    for (size_t v = 0; v < 4; v++) {
      float got[3], want[3];
      mo::unpack_normal(back.frames[f].packed_normals[v], got);
      mo::unpack_normal(m.frames[f].packed_normals[v], want);
      CHECK(got[0] * want[0] + got[1] * want[1] + got[2] * want[2] > 0.98f);
    }
    const mo::TagPose& t = back.frames[f].tags[0];
    for (size_t k = 0; k < 3; k++) {
      CHECK(near(t.origin[k], m.frames[f].tags[0].origin[k], 1.0f / 64));
      for (size_t a = 0; a < 3; a++)
        CHECK(near(t.axis[k][a], m.frames[f].tags[0].axis[k][a], 1e-3f));
    }
  }
  // A base frame comes back exactly as the file's 64ths hold it.
  CHECK(back.frames[2].positions[3] == 56.0f);
}

TEST(a_damaged_compressed_model_is_refused) {
  const std::vector<uint8_t> file = mo::write_model_compressed(tetra());
  std::string error;
  mo::Model out;
  std::vector<uint8_t> bad = file;
  bad[4] = 3;
  CHECK(!mo::read_model(bad, "v3.mdc", &out, &error) &&
        error.find("version 3") != std::string::npos);
  // A frame naming a base frame the surface lacks.
  bad = file;
  const size_t surface = size_t(word_at(file, 104));
  const size_t base_of = surface + size_t(word_at(file, surface + 112));
  bad[base_of] = 9;
  error.clear();
  CHECK(!mo::read_model(bad, "base.mdc", &out, &error) &&
        error.find("names base frame 9") != std::string::npos);
  // Cut short.
  bad.assign(file.begin(), file.end() - 10);
  error.clear();
  CHECK(!mo::read_model(bad, "short.mdc", &out, &error) && !error.empty());
}
