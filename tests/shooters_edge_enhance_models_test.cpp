// The models stage's pieces (games/shooters_edge/enhance/models.hpp, replace.hpp): a model
// of a dull piece and a glowing one (a torch's stick and its painted flame) loses the glowing piece
// whole and keeps the dull one exactly; a model with nothing glowing comes back as it was; and the
// replacement table names its rows' files once; a figure's largest piece is kept without what it
// holds.
//
// ge:summary Tests dropping a model's glowing pieces and the table of replaced effects
// ge:keywords test enhance models drop-glowing fullbright replace effect torch
// ge:skill enhance testing
#include <algorithm>
#include <array>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "assets/pcx.hpp"
#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/enhance/models.hpp"
#include "shooters_edge_quick_drawer.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace ce = ge::enhance;
namespace mo = ge::morph;
namespace fs = std::filesystem;

namespace {

// Two copies of the fixture body side by side as one model: the first reads the skin's top half
// (dull), the second its bottom half (fullbright, as a painted flame is).
mo::Model stick_and_flame() {
  const mo::Model one = mo::sample_model();
  mo::Model m = one;
  mo::Skin& s = m.skins[0];
  s.height *= 2;
  s.indices.assign(size_t(s.width) * size_t(s.height), 12);
  for (size_t i = s.indices.size() / 2; i < s.indices.size(); i++) s.indices[i] = 240;
  m.skins.resize(1);
  const uint32_t n = one.vertex_count();
  int files = 0;
  for (const int v : one.source_vertex) files = std::max(files, v + 1);
  for (size_t v = 0; v < n; v++) m.st[v * 2 + 1] = one.st[v * 2 + 1] / 2;
  for (size_t v = 0; v < n; v++) {
    m.st.insert(m.st.end(), {one.st[v * 2], 0.5f + one.st[v * 2 + 1] / 2});
    m.source_vertex.push_back(one.source_vertex[v] + files);
  }
  for (const uint32_t i : one.indices) m.indices.push_back(i + n);
  for (size_t f = 0; f < m.frames.size(); f++) {
    std::vector<float>& p = m.frames[f].positions;
    for (size_t v = 0; v < n; v++)
      p.insert(p.end(), {one.frames[f].positions[v * 3] + 100, one.frames[f].positions[v * 3 + 1],
                         one.frames[f].positions[v * 3 + 2]});
  }
  return m;
}

}  // namespace

TEST(drop_glowing_removes_the_glowing_piece_only) {
  const mo::Model m = stick_and_flame();
  const mo::Model one = mo::sample_model();
  const mo::Model d = ge::classic::drop_glowing(m);
  // The dull piece is kept whole, as it was; the fullbright piece is gone.
  CHECK(d.indices == one.indices);
  CHECK(d.vertex_count() == one.vertex_count() && d.source_vertex == one.source_vertex);
  for (size_t f = 0; f < d.frames.size(); f++)
    CHECK(d.frames[f].positions ==
          std::vector<float>(m.frames[f].positions.begin(),
                             m.frames[f].positions.begin() + long(one.vertex_count()) * 3));
  // One glowing triangle in a piece of eight (under a quarter) keeps the piece.
  mo::Model spotted = stick_and_flame();
  mo::Skin& skin = spotted.skins[0];
  for (size_t i = skin.indices.size() / 2; i < skin.indices.size(); i++) skin.indices[i] = 12;
  const size_t first = one.indices.size();  // the second piece's first triangle
  float u = 0, v = 0;
  for (size_t k = 0; k < 3; k++) {
    u += spotted.st[size_t(spotted.indices[first + k]) * 2] / 3;
    v += spotted.st[size_t(spotted.indices[first + k]) * 2 + 1] / 3;
  }
  skin.indices[size_t(int(v * float(skin.height))) * size_t(skin.width) +
               size_t(int(u * float(skin.width)))] = 240;
  CHECK(one.indices.size() / 3 >= 4);
  CHECK(ge::classic::drop_glowing(spotted).indices.size() == spotted.indices.size());
}

TEST(drop_glowing_keeps_a_model_without_glow) {
  mo::Model m = mo::sample_model();
  for (uint8_t& i : m.skins[0].indices) i = 12;
  const mo::Model d = ge::classic::drop_glowing(m);
  CHECK(d.indices == m.indices && d.st == m.st);
  CHECK(d.frames[1].positions == m.frames[1].positions);
}

TEST(largest_piece_keeps_the_body_and_drops_what_it_holds) {
  // The fixture body and a gun of one triangle of its own beside it: the gun goes, the body stays
  // whole and as it was.
  const mo::Model one = mo::sample_model();
  mo::Model m = one;
  const uint32_t n = one.vertex_count();
  int files = 0;
  for (const int v : one.source_vertex) files = std::max(files, v + 1);
  for (uint32_t k = 0; k < 3; k++) {
    const uint32_t v = one.indices[k];
    m.st.insert(m.st.end(), {one.st[size_t(v) * 2], one.st[size_t(v) * 2 + 1]});
    m.source_vertex.push_back(files + int(k));
    m.indices.push_back(n + k);
    for (size_t f = 0; f < m.frames.size(); f++) {
      const float* q = &one.frames[f].positions[size_t(v) * 3];
      m.frames[f].positions.insert(m.frames[f].positions.end(), {q[0] + 40, q[1], q[2]});
    }
  }
  const mo::Model body = ge::classic::largest_piece(m);
  CHECK(body.indices == one.indices && body.st == one.st);
  CHECK(body.source_vertex == one.source_vertex);
  for (size_t f = 0; f < body.frames.size(); f++)
    CHECK(body.frames[f].positions == one.frames[f].positions);
  // A figure of one piece comes back whole.
  CHECK(ge::classic::largest_piece(one).indices == one.indices);
}

TEST(painted_flash_finds_the_piece_that_stands_out_on_one_frame) {
  // The fixture body and a small triangle of its own, folded into a point's width but for one
  // frame.
  const mo::Model one = mo::sample_model();
  const auto with_flash = [&](size_t shown) {
    mo::Model m = one;
    while (m.frames.size() < 5) m.frames.push_back(m.frames.back());
    int files = 0;
    for (const int v : one.source_vertex) files = std::max(files, v + 1);
    for (uint32_t k = 0; k < 3; k++) {
      m.st.insert(m.st.end(), {0.0f, 0.0f});
      m.source_vertex.push_back(files + int(k));
      m.indices.push_back(one.vertex_count() + k);
      for (size_t f = 0; f < m.frames.size(); f++)
        m.frames[f].positions.insert(m.frames[f].positions.end(),
                                     {40 + float(k) * (f == shown ? 6.0f : 0.5f), 0, 0});
    }
    return m;
  };
  const ge::classic::PaintedFlash flash = ge::classic::painted_flash(with_flash(3));
  CHECK(flash.frame == 3 && flash.ahead == 2);
  const uint32_t n = one.vertex_count();
  CHECK(flash.vertices == std::vector<uint32_t>({n, n + 1, n + 2}));
  CHECK(ge::classic::painted_flash(with_flash(99)).frame == -1);  // never stands out
  CHECK(ge::classic::painted_flash(one).frame == -1);             // one piece alone
}

TEST(without_arms_drops_what_reaches_ahead_or_swings_out_to_a_side) {
  // The fixture body with one more triangle placed by `at` on each frame: it goes when it stands
  // ahead and up on the standing frame, or out to a side and up on a frame the figure moves in;
  // lowered under the heights, it stays.
  const mo::Model one = mo::sample_model();
  using At = std::array<float, 3> (*)(const mo::Frame&);
  const auto with_extra = [&](At at) {
    mo::Model m = one;
    const uint32_t n = one.vertex_count();
    for (uint32_t k = 0; k < 3; k++) {
      const uint32_t v = one.indices[k];
      m.st.insert(m.st.end(), {one.st[size_t(v) * 2], one.st[size_t(v) * 2 + 1]});
      m.source_vertex.push_back(one.source_vertex[v]);
      m.indices.push_back(n + k);
      for (mo::Frame& f : m.frames) {
        const std::array<float, 3> p = at(f);
        f.positions.insert(f.positions.end(), p.begin(), p.end());
      }
    }
    return m;
  };
  float most = 0;
  for (const mo::Frame& f : one.frames)
    for (const float p : f.positions) most = std::max(most, p < 0 ? -p : p);
  ge::classic::ArmsCut cut;
  cut.ahead = cut.side = most + 1;
  cut.above = cut.side_above = 5;
  const size_t whole = one.indices.size() + 3;
  CHECK(ge::classic::without_arms(
            with_extra([](const mo::Frame&) { return std::array<float, 3>{1000, 0, 10}; }), cut)
            .indices == one.indices);
  CHECK(ge::classic::without_arms(
            with_extra([](const mo::Frame&) { return std::array<float, 3>{1000, 0, 1}; }), cut)
            .indices.size() == whole);
  // Out to the left on the last frame only: it goes when that frame is one he runs in, and stays
  // when it is not (the fixture's "grow2").
  mo::Model runs = with_extra([](const mo::Frame& f) {
    return std::array<float, 3>{0, f.name == "grow2" ? 1000.0f : 0.0f, 10};
  });
  CHECK(ge::classic::without_arms(runs, cut).indices.size() == whole);
  runs.frames.back().name = "run2";
  CHECK(ge::classic::without_arms(runs, cut).indices == one.indices);
}

TEST(replacements_name_each_file_once) {
  std::set<std::string> paths;
  for (const ge::classic::Replacement& r : ge::classic::kReplacements) {
    CHECK(paths.insert(std::string(r.path)).second);
    CHECK(!r.effect.empty() && !r.why.empty());
    CHECK(ge::classic::replacement_of(r.path) == &r);
  }
  CHECK(ge::classic::replacement_of("progs/flame.mdl")->effect == "fire.wall_torch");
  CHECK(ge::classic::replacement_of("progs/player.mdl") == nullptr);
}

TEST(model_name_is_the_path_under_its_kinds_folder) {
  CHECK(ge::classic::model_name("progs/armor.mdl") == "armor");
  CHECK(ge::classic::model_name("progs/s_light.spr") == "s_light");
  CHECK(ge::classic::model_name("models/items/armor/tris.md2") == "items/armor/tris");
  CHECK(ge::classic::model_name("sprites/s_bfg1.sp2") == "s_bfg1");
}

TEST(q2_models_keep_their_own_names_and_their_outside_skins_and_frames) {
  // Two models both called tris in their folders, their skins PCX pictures in the pack, and a
  // sprite whose frames are pictures too: each lands in its own place with its pictures.
  const ge::classic::content::Profile& q2 = *ge::classic::content::find_profile("q2");
  mo::Model m = mo::sample_model();
  const mo::Skin skin = m.skins[0];
  m.skins.clear();
  m.skin_width = skin.width;
  m.skin_height = skin.height;
  m.skin_paths = {"models/items/armor/skin.pcx"};
  const auto pcx_of = [](int w, int h, uint8_t index) {
    ge::assets::IndexedImage img;
    img.width = w, img.height = h;
    img.indices.assign(size_t(w) * size_t(h), index);
    img.palette.assign(768, 0);
    return ge::assets::encode_pcx(img);
  };
  mo::Model health = m;
  health.skin_paths = {"models/items/health/skin.pcx"};
  mo::Sprite sp = mo::sample_sprite();
  for (mo::SpriteFrame& f : sp.frames) {
    f.picture = "sprites/flash" + std::to_string(&f - sp.frames.data()) + ".pcx";
    f.indices.clear();
  }
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {std::string(q2.palette), pcx_of(8, 8, 1)},
      {"models/items/armor/tris.md2", mo::write_model2(m)},
      {"models/items/armor/skin.pcx", pcx_of(skin.width, skin.height, 40)},
      {"models/items/health/tris.md2", mo::write_model2(health)},
      {"sprites/flash.sp2", mo::write_sprite2(sp)}};
  for (const mo::SpriteFrame& f : sp.frames) files.push_back({f.picture, pcx_of(8, 8, 50)});
  std::vector<uint8_t> pack;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pack, &error), error);
  ge::classic::Palette palette;
  for (size_t i = 0; i < palette.rgb.size(); i++) palette.rgb[i] = uint8_t(i);
  const fs::path dir = fs::temp_directory_path() / "ge_ce_q2_models_test";
  ge::test::clear_dir(dir);
  ce::ModelStats stats;
  ce::EnhanceOptions t;
  t.scale = 1;
  t.draw = ge::test::quick_drawer;
  ce::ModelOptions o;
  o.skin_scale = 1;
  CHECK_MSG(ce::enhance_models(pack, palette, dir, o, t, &stats, &error, q2), error);
  CHECK(stats.models == 2 && stats.sprites == 1);
  CHECK(fs::exists(dir / "models" / "items_armor_tris.glb"));
  CHECK(fs::exists(dir / "models" / "items_health_tris.glb"));
  // The armour's skin came from its picture; the health's names one the pack lacks: no skin.
  // The first is kept under the picture's own path, and listed there.
  CHECK(fs::exists(dir / "upscaled/models/items/armor/skin.png"));
  CHECK(!fs::exists(dir / "upscaled/models/items/health/skin.png"));
  std::vector<ge::assets::Image> big;
  CHECK(ge::classic::cached_skins(dir, ge::classic::model_name("models/items/armor/tris.md2"),
                                  uint32_t(skin.width), uint32_t(skin.height), &big) &&
        big.size() == 1);
  for (size_t f = 0; f < sp.frames.size(); f++) {
    CHECK(
        fs::exists(dir / "sprites" / "flash" / ((f < 10 ? "0" : "") + std::to_string(f) + ".png")));
  }
  ge::test::clear_dir(dir);
}

// Quake II's explosion models and the BFG's burst are the engine's explosion's to draw in their
// place, as Quake's explosion sprite is.
TEST(quake_two_s_explosions_are_the_engine_s) {
  for (const char* path : {"models/objects/r_explode/tris.md2", "models/objects/explode/tris.md2",
                           "sprites/s_bfg2.sp2"}) {
    const ge::classic::Replacement* r = ge::classic::replacement_of(path);
    CHECK(r != nullptr && r->effect == "explosion" && r->keep_glowing);
  }
  CHECK(ge::classic::replacement_of("models/objects/smoke/tris.md2") ==
        nullptr);  // a hit's puff: its own
}
