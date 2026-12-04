// A small Quake III figure as files (q3_figure_fixture.hpp).
//
// ge:summary The fixture figure's boxes, tags, skin files, table and pictures
// ge:keywords q3 q3-figure fixture q3_figure_fixture box tag skin-file animation-config
// ge:skill classic morph
// ge:test tests/classic_content_q3_figure_files_test.cpp
#include "shooters_edge/classic/content/q3_figure_fixture.hpp"

#include <array>
#include <initializer_list>
#include <string>
#include <utility>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "morph/model.hpp"
#include "morph/write.hpp"

namespace ge::classic::content {

namespace {

using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

std::vector<uint8_t> bytes_of(std::string_view text) { return {text.begin(), text.end()}; }

// A box of one surface, four corners a side so each side keeps its own direction, drawn with
// `material`; `frames` frames, every second one lifted by `bob`.
morph::Model box(const std::array<float, 3>& min, const std::array<float, 3>& max,
                 const std::string& surface, const std::string& material, int frames, float bob) {
  morph::Model m;
  std::vector<float> rest;
  std::vector<uint16_t> ways;
  for (int axis = 0; axis < 3; ++axis) {
    for (int side = 0; side < 2; ++side) {
      const int u = (axis + 1) % 3, v = (axis + 2) % 3;
      float way[3] = {};
      way[axis] = side == 0 ? -1.0f : 1.0f;
      const auto base = uint32_t(rest.size() / 3);
      for (int corner = 0; corner < 4; ++corner) {
        const bool far_u = corner == 1 || corner == 2, far_v = corner >= 2;
        float at[3];
        at[axis] = side == 0 ? min[size_t(axis)] : max[size_t(axis)];
        at[u] = far_u ? max[size_t(u)] : min[size_t(u)];
        at[v] = far_v ? max[size_t(v)] : min[size_t(v)];
        rest.insert(rest.end(), at, at + 3);
        ways.push_back(morph::pack_normal(way));
        m.st.push_back(far_u ? 1.0f : 0.0f);
        m.st.push_back(far_v ? 1.0f : 0.0f);
      }
      // Counter-clockwise seen from outside: the far side as laid out, the near side reversed.
      const uint32_t order[2][6] = {{0, 2, 1, 0, 3, 2}, {0, 1, 2, 0, 2, 3}};
      for (const uint32_t i : order[side]) m.indices.push_back(base + i);
    }
  }
  morph::Surface part;
  part.name = surface;
  part.materials.push_back(material);
  part.vertex_count = uint32_t(rest.size() / 3);
  part.index_count = uint32_t(m.indices.size());
  m.surfaces.push_back(part);
  m.frames.resize(size_t(frames));
  for (int f = 0; f < frames; ++f) {
    morph::Frame& frame = m.frames[size_t(f)];
    frame.name = "f" + std::to_string(f);
    frame.positions = rest;
    const float lift = f % 2 == 1 ? bob : 0.0f;
    for (size_t i = 2; i < frame.positions.size(); i += 3) frame.positions[i] += lift;
    frame.min = {min[0], min[1], min[2] + lift};
    frame.max = {max[0], max[1], max[2] + lift};
    frame.packed_normals = ways;
  }
  return m;
}

// A tag of `name` on every frame at `at`, lifted with the frame by `bob`, its axes the model's.
void add_tag(morph::Model& m, const std::string& name, const std::array<float, 3>& at, float bob) {
  m.tag_names.push_back(name);
  for (size_t f = 0; f < m.frames.size(); ++f) {
    morph::TagPose pose;
    pose.origin = {at[0], at[1], at[2] + (f % 2 == 1 ? bob : 0.0f)};
    for (int k = 0; k < 3; ++k) pose.axis[k][k] = 1;
    m.frames[f].tags.push_back(pose);
  }
}

// A 16 × 16 picture of two tones in checks of four.
std::vector<uint8_t> checks(uint8_t r, uint8_t g, uint8_t b) {
  assets::Image img;
  img.width = img.height = 16;
  img.rgba.resize(size_t{16} * 16 * 4);
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 16; ++x) {
      const int tone = ((x / 4 + y / 4) % 2) != 0 ? 4 : 3;
      uint8_t* t = &img.rgba[size_t(y * 16 + x) * 4];
      t[0] = uint8_t(r * tone / 4), t[1] = uint8_t(g * tone / 4), t[2] = uint8_t(b * tone / 4);
      t[3] = 255;
    }
  }
  return assets::encode_tga(img);
}

}  // namespace

std::string q3_table_fixture() {
  // The whole body's six clips, the torso's seven after them, the legs' twelve numbered on.
  std::string text = "sex m\nfootsteps normal\n";
  int first = 0;
  for (int clip = 0; clip < 25; ++clip) {
    const bool held = clip < 6;
    text += std::to_string(first) + " " + std::to_string(kFixtureClipFrames) + " " +
            (held ? "0" : std::to_string(kFixtureClipFrames)) + " 10\n";
    first += kFixtureClipFrames;
  }
  return text;
}

Files q3_figure_fixture(std::string_view model, bool coarser) {
  const std::string dir = "models/players/" + std::string(model) + "/";
  morph::Model legs = box({-6, -8, -24}, {6, 8, 0}, "l_legs", "", kFixtureLegsFrames, 1);
  add_tag(legs, "tag_torso", {0, 0, 0}, 1);
  morph::Model torso = box({-7, -10, 0}, {7, 10, 22}, "u_torso", "", kFixtureTorsoFrames, 0);
  add_tag(torso, "tag_torso", {0, 0, 0}, 0);
  add_tag(torso, "tag_head", {0, 0, 22}, 0);
  add_tag(torso, "tag_weapon", {8, -12, 14}, 0);
  morph::Model head = box({-5, -5, 0}, {5, 5, 10}, "h_head", "", 1, 0);
  add_tag(head, "tag_head", {0, 0, 0}, 0);

  Files files;
  files.emplace_back(dir + "lower.md3", morph::write_model3(legs));
  if (coarser) files.emplace_back(dir + "lower_1.md3", morph::write_model3(legs));
  files.emplace_back(dir + "upper.md3", morph::write_model3(torso));
  files.emplace_back(dir + "head.md3", morph::write_model3(head));
  files.emplace_back(dir + "lower_default.skin",
                     bytes_of("l_legs," + dir + "legs.tga\ntag_torso,\n"));
  files.emplace_back(
      dir + "upper_default.skin",
      bytes_of("u_torso," + dir + "torso.tga\ntag_head,\ntag_weapon,\ntag_torso,\n"));
  files.emplace_back(dir + "head_default.skin",
                     bytes_of("h_head," + dir + "face.tga\ntag_head,\n"));
  files.emplace_back(dir + "animation.cfg", bytes_of(q3_table_fixture()));
  files.emplace_back(dir + "legs.tga", checks(70, 90, 200));
  files.emplace_back(dir + "torso.tga", checks(200, 80, 60));
  files.emplace_back(dir + "face.tga", checks(230, 190, 150));
  files.emplace_back(dir + "icon_default.tga", checks(230, 190, 150));
  return files;
}

Files q3_things_fixture() {
  Files files;
  const auto thing = [&](const std::string& name, const std::array<float, 3>& min,
                         const std::array<float, 3>& max, const std::string& picture,
                         std::initializer_list<std::pair<const char*, std::array<float, 3>>> tags) {
    morph::Model m = box(min, max, "thing", picture, 1, 0);
    for (const auto& [tag, at] : tags) add_tag(m, tag, at, 0);
    files.emplace_back(name, morph::write_model3(m));
  };
  const std::string metal = "models/fixture/metal.tga", glow = "models/fixture/glow.tga";
  thing("models/powerups/armor/armor_yel.md3", {-10, -10, 0}, {10, 10, 14}, metal, {});
  thing("models/powerups/health/mega_cross.md3", {-6, -2, 0}, {6, 2, 12}, glow, {});
  thing("models/powerups/health/mega_sphere.md3", {-9, -9, -3}, {9, 9, 15}, metal, {});
  thing("models/powerups/instant/quad.md3", {-5, -5, 0}, {5, 5, 16}, glow, {});
  thing("models/powerups/instant/quad_ring.md3", {-12, -12, -1}, {12, 12, 1}, metal, {});
  thing("models/flags/r_flag.md3", {-1, -8, 0}, {1, 8, 40}, glow, {});
  // A weapon's model is made about its grip, so its middle lies ahead of where it is held.
  thing("models/weapons2/machinegun/machinegun.md3", {-2, -2, -3}, {22, 2, 3}, metal,
        {{"tag_barrel", {22, 0, 0}}, {"tag_flash", {30, 0, 0}}});
  thing("models/weapons2/machinegun/machinegun_barrel.md3", {0, -1, -1}, {8, 1, 1}, metal, {});
  thing("models/weapons2/machinegun/machinegun_flash.md3", {0, -4, -4}, {6, 4, 4}, glow, {});
  // The hands the viewer's own weapon hangs on: where the grip is before the eye.
  thing("models/weapons2/machinegun/machinegun_hand.md3", {-1, -1, -1}, {1, 1, 1}, metal,
        {{"tag_weapon", {10, -6, -8}}});
  thing("models/weapons2/lightning/lightning.md3", {-2, -3, -3}, {20, 3, 3}, metal,
        {{"tag_flash", {20, 0, 0}}});
  thing("models/weapons2/lightning/lightning_flash.md3", {0, -4, -4}, {6, 4, 4}, glow, {});
  thing("models/weapons2/rocketl/rocketl.md3", {-4, -4, -4}, {26, 4, 4}, metal, {});
  thing("models/ammo/rocket/rocket.md3", {-8, -2, -2}, {8, 2, 2}, metal, {});
  thing("models/ammo/grenade1.md3", {-3, -3, -3}, {3, 3, 3}, metal, {});
  // What a shot leaves where it ends, a bolt's crackle, the teleport's flash.
  thing("models/weaphits/bullet.md3", {0, -3, -3}, {2, 3, 3}, glow, {});
  thing("models/weaphits/ring02.md3", {0, -8, -8}, {1, 8, 8}, glow, {});
  thing("models/weaphits/crackle.md3", {-6, -6, -6}, {6, 6, 6}, glow, {});
  thing("models/misc/telep.md3", {-16, -16, 0}, {16, 16, 56}, glow, {});
  // Some of the pieces of a body burst apart: either head, and what is thrown once and twice.
  thing("models/weapons2/shells/m_shell.md3", {-2, -1, -1}, {2, 1, 1}, metal, {});
  thing("models/weapons2/shells/s_shell.md3", {-3, -1, -1}, {3, 1, 1}, metal, {});
  thing("models/gibs/skull.md3", {-4, -4, -4}, {4, 4, 4}, metal, {});
  thing("models/gibs/brain.md3", {-3, -3, -3}, {3, 3, 3}, metal, {});
  thing("models/gibs/abdomen.md3", {-6, -5, -4}, {6, 5, 4}, metal, {});
  thing("models/gibs/leg.md3", {-9, -3, -3}, {9, 3, 3}, metal, {});
  files.emplace_back(metal, checks(150, 150, 140));
  files.emplace_back(glow, checks(240, 220, 90));
  return files;
}

}  // namespace ge::classic::content
