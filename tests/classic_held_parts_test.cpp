// A third-family weapon joined from its parts at the eye (games/shooters_edge/classic/
// held_parts.hpp): the weapon hung on its hands' tag_weapon and the barrel on the weapon's
// tag_barrel, every vertex moved where it then stands; each surface's picture in a band of the one
// skin; a weapon whose hands the files lack refused with the file named, one the files lack
// refused with no reason; a figure of three parts baked into one model's runs.
//
// ge:summary Tests a third-family weapon joined from its weapon, hands and barrel files
// ge:keywords test held_parts md3 tag_weapon tag_barrel hands atlas joined-model
// ge:skill classic testing
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "check.hpp"
#include "morph/compressed.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/figure_parts.hpp"
#include "shooters_edge/classic/held_parts.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_fixture.hpp"
#include "vfs/zip.hpp"

namespace ct = ge::classic::content;
namespace mo = ge::morph;

namespace {

// The sample octahedron with one tag placed at `at` on every frame, its picture `skin`.
mo::Model weapon(const char* tag, std::array<float, 3> at, const char* skin) {
  mo::Model m = mo::sample_model();
  m.skins.clear();
  m.skin_paths = {skin};
  if (tag != nullptr) {
    m.tag_names = {tag};
    for (mo::Frame& f : m.frames) f.tags = {mo::TagPose{at, {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}}};
  }
  return m;
}

// Hands of tags alone, their tag_weapon at `at`, turned a quarter about the upright.
mo::Model hands(std::array<float, 3> at) {
  mo::Model m;
  m.tag_names = {"tag_weapon"};
  m.frames.resize(1);
  m.frames[0].name = "rest";
  m.frames[0].tags = {mo::TagPose{at, {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}}}};
  return m;
}

// Within a 64th of a unit: the family keeps its positions in 64ths.
void near(float got, double want, double within) {
  CHECK_MSG(std::abs(double(got) - want) <= within,
            "got " + std::to_string(got) + ", want " + std::to_string(want));
}

ge::assets::Image picture(int w, int h, uint8_t grey) {
  return {w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, grey)};
}

ct::SearchPath files(bool with_barrel, bool with_hands) {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> in = {
      {"models/w/w.md3", mo::write_model3(weapon("tag_barrel", {4, 0, 0}, "models/w/w.tga"))},
      {"models/w/w.tga", ge::assets::encode_tga(picture(8, 4, 60))},
      {"models/w/b.tga", ge::assets::encode_tga(picture(4, 8, 200))}};
  if (with_hands) in.push_back({"models/w/w_hand.md3", mo::write_model3(hands({10, -4, -6}))});
  if (with_barrel)
    in.push_back(
        {"models/w/w_barrel.md3", mo::write_model3(weapon(nullptr, {}, "models/w/b.tga"))});
  ct::SearchPath f;
  std::string error;
  CHECK_MSG(ct::add_archive(f, "pak0.pk3", ge::vfs::write_stored_zip(in), error), error);
  return f;
}

// Compressed files of the fourth game's kind: hands of three frames whose weapon and second barrel
// ride tags of the hands', and the runs file that says frames 1 and 2 are its attack.
ct::SearchPath compressed_files(bool with_runs) {
  mo::Model grip;
  grip.tag_names = {"tag_weapon", "tag_barrel2"};
  grip.frames.resize(3);
  for (int k = 0; k < 3; ++k) {
    const float back = -float(k);  // the recoil: a unit back a frame
    grip.frames[size_t(k)].tags = {
        mo::TagPose{{10 + back, -4, -6}, {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}},
        mo::TagPose{{20 + back, -4, -6}, {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}}};
  }
  std::vector<std::pair<std::string, std::vector<uint8_t>>> in = {
      {"models/v/v.mdc", mo::write_model_compressed(weapon(nullptr, {}, "models/v/v.tga"))},
      {"models/v/v_hand.mdc", mo::write_model_compressed(grip)},
      {"models/v/v_barrel2.mdc", mo::write_model_compressed(weapon(nullptr, {}, "models/v/v.tga"))},
      {"models/v/v.tga", ge::assets::encode_tga(picture(8, 4, 60))}};
  if (with_runs) {
    const std::string runs =
        "// the runs\r\n\r\n0 1 1 0 // rest\r\n0 1 1 0\r\n1 2 15 0 // attack\r\n";
    in.push_back({"models/v/weapon.cfg", {runs.begin(), runs.end()}});
  }
  ct::SearchPath f;
  std::string error;
  CHECK_MSG(ct::add_archive(f, "pak0.pk3", ge::vfs::write_stored_zip(in), error), error);
  return f;
}

}  // namespace

TEST(a_compressed_weapon_is_joined_on_its_rest_and_its_attack) {
  const mo::Model own = mo::sample_model();
  const uint32_t n = own.vertex_count();
  ct::OpenedModel m;
  std::string error;
  double fps = -1;
  CHECK(ge::classic::joins_parts("models/v/v.mdc"));
  CHECK_MSG(
      ge::classic::held_parts(compressed_files(true), "models/v/v.mdc", m, error, nullptr, &fps),
      error);
  CHECK(fps == 15 && m.morph.frames.size() == 3 && m.morph.vertex_count() == 2 * n);
  CHECK(m.morph.frames[0].name == "joined" && m.morph.frames[2].name == "fire2");
  for (size_t k = 0; k < m.morph.frames.size(); ++k) {
    const std::vector<float>& p = m.morph.frames[k].positions;
    near(p[0], 10 - double(k) + own.frames[0].positions[0], 1.0 / 16);
    near(p[size_t(n) * 3], 20 - double(k) + own.frames[0].positions[0], 1.0 / 16);
  }
  // No runs file: its rest alone, and no pace told.
  CHECK_MSG(
      ge::classic::held_parts(compressed_files(false), "models/v/v.mdc", m, error, nullptr, &fps),
      error);
  CHECK(fps == 0 && m.morph.frames.size() == 1);
}

TEST(a_compressed_weapons_scripts_are_read_by_its_own_games_rules) {
  // `nofog` is a word of the compressed kind's game alone: the other kind's reader refuses it.
  const std::string script = "models/v/ring\n{\nnofog\n{\nmap models/v/v.tga\n}\n}\n";
  ct::SearchPath f;
  std::string error;
  CHECK_MSG(ct::add_archive(f, "pak0.pk3",
                            ge::vfs::write_stored_zip(
                                {{"scripts/models.shader", {script.begin(), script.end()}},
                                 {"models/v/v.tga", ge::assets::encode_tga(picture(8, 4, 60))}}),
                            error),
            error);
  const auto drawn = [&f](std::string_view weapon) {
    const ct::MaterialSet set = ct::open_materials(f, ge::classic::joined_material_options(weapon));
    return ge::classic::surface_picture(&set.book, "models/v/ring.tga");
  };
  CHECK(drawn("models/v/V.MDC") == "models/v/v.tga");
  CHECK(drawn("models/v/v.md3") == "models/v/ring.tga");
}

TEST(a_weapon_is_hung_on_its_hands_and_its_barrel_on_the_weapon) {
  const mo::Model own = mo::sample_model();
  const uint32_t n = own.vertex_count();
  ct::OpenedModel m;
  std::string error;
  CHECK(ge::classic::joins_parts("models/w/W.MD3") && !ge::classic::joins_parts("progs/a.mdl"));
  CHECK_MSG(ge::classic::held_parts(files(true, true), "models/w/w.md3", m, error), error);
  CHECK(m.form == ct::ModelForm::morph && m.morph.frames.size() == 1);
  CHECK(m.morph.vertex_count() == 2 * n && m.morph.indices.size() == 2 * own.indices.size());
  CHECK(m.morph.source_vertex.size() == std::size_t{2} * n);
  // The hands' tag turns the weapon a quarter (its forward is the eye's left) and moves it.
  const std::vector<float>& p = m.morph.frames[0].positions;
  for (uint32_t v = 0; v < n; ++v) {
    const float* q = &own.frames[0].positions[size_t(v) * 3];
    near(p[size_t(v) * 3 + 0], 10 - q[1], 1.0 / 64);
    near(p[size_t(v) * 3 + 1], -4 + q[0], 1.0 / 64);
    near(p[size_t(v) * 3 + 2], -6 + q[2], 1.0 / 64);
    // The barrel four units along the weapon's own forward: the eye's left.
    near(p[size_t(n + v) * 3 + 0], 10 - q[1], 1.0 / 64);
    near(p[size_t(n + v) * 3 + 1], -4 + 4 + q[0], 1.0 / 64);
  }
  // One skin: the weapon's picture over the barrel's, each surface's coordinates in its band.
  CHECK(m.skins.size() == 1 && m.skins[0].width == 8 && m.skins[0].height == 12);
  CHECK(m.skins[0].rgba[0] == 60 && m.skins[0].rgba[size_t(4 * 8 + 0) * 4] == 200);
  CHECK(m.skins[0].rgba[size_t(4 * 8 + 5) * 4 + 3] == 0);  // past the barrel's own width
  for (uint32_t v = 0; v < n; ++v) {
    CHECK(m.morph.st[size_t(v) * 2 + 1] <= 4.0f / 12);
    CHECK(m.morph.st[size_t(n + v) * 2 + 1] >= 4.0f / 12);
    CHECK(m.morph.st[size_t(n + v) * 2] <= 0.5f);
  }
}

TEST(a_weapon_without_a_barrel_file_is_the_weapon_alone) {
  ct::OpenedModel m;
  std::string error;
  CHECK_MSG(ge::classic::held_parts(files(false, true), "models/w/w.md3", m, error), error);
  CHECK(m.morph.vertex_count() == mo::sample_model().vertex_count());
  CHECK(m.skins.size() == 1 && m.skins[0].height == 4);
}

TEST(a_weapon_whose_hands_are_missing_is_refused_with_the_file) {
  ct::OpenedModel m;
  std::string error;
  CHECK(!ge::classic::held_parts(files(true, false), "models/w/w.md3", m, error));
  CHECK_MSG(error.find("models/w/w_hand.md3") != std::string::npos, error);
  // A weapon the files lack: no reason, as open_model says it.
  CHECK(!ge::classic::held_parts(files(true, true), "models/x/x.md3", m, error) && error.empty());
}

TEST(a_figure_of_three_parts_is_baked_into_one_models_runs) {
  ct::SearchPath f;
  std::string error;
  CHECK_MSG(ct::add_archive(f, "pak0.pk3",
                            ge::vfs::write_stored_zip(ct::q3_figure_fixture("sarge")), error),
            error);
  ct::OpenedModel m;
  CHECK_MSG(ge::classic::figure_parts(f, "sarge", m, error), error);
  CHECK(m.form == ct::ModelForm::morph && m.skins.size() == 1);
  // Seven runs of the fixture's two-frame clips, each named for its kind.
  CHECK(m.morph.frames.size() == 7 * std::size_t(ct::kFixtureClipFrames));
  CHECK(m.morph.frames[0].name == "stand1" && m.morph.frames[2].name == "run1");
  CHECK(m.morph.frames[4].name == "attack1" && m.morph.frames[13].name == "deathc2");
  // Every frame holds every vertex of the three parts; the legs bob, so two frames differ.
  const std::size_t n = m.morph.vertex_count();
  for (const mo::Frame& fr : m.morph.frames) CHECK(fr.positions.size() == n * 3);
  CHECK(m.morph.frames[0].positions != m.morph.frames[1].positions);
  // A figure the files lack: no reason.
  CHECK(!ge::classic::figure_parts(f, "nobody", m, error));
}

TEST(a_body_of_light_alone_is_drawn_and_a_mask_cuts_no_holes) {
  // His torso only adds light, half its picture dark; his legs' fourth channel is a mask; his head
  // has a sheen laid under his own picture.
  auto in = ct::q3_figure_fixture("sarge");
  const std::string dir = "models/players/sarge/";
  const auto lay = [&](const std::string& name, const ge::assets::Image& img) {
    for (auto& [file, bytes] : in)
      if (file == dir + name) bytes = ge::assets::encode_tga(img);
  };
  const auto plain = [](uint8_t grey, uint8_t alpha) {
    ge::assets::Image img = picture(8, 8, grey);
    for (size_t i = 3; i < img.rgba.size(); i += 4) img.rgba[i] = alpha;
    return img;
  };
  ge::assets::Image light = plain(0, 255);
  for (size_t i = 0; i < light.rgba.size() / 2; ++i)
    if (i % 4 != 3) light.rgba[i] = 150;
  lay("torso.tga", light);
  lay("legs.tga", plain(90, 40));
  lay("face.tga", plain(210, 255));
  in.push_back({dir + "sheen.tga", ge::assets::encode_tga(plain(30, 255))});
  const std::string script = dir + "torso\n{\n{\nmap " + dir + "torso.tga\nblendfunc add\n}\n}\n" +
                             dir + "face\n{\n{\nmap " + dir + "sheen.tga\n}\n{\nmap " + dir +
                             "face.tga\nblendfunc blend\n}\n}\n";
  in.push_back({"scripts/models.shader", {script.begin(), script.end()}});
  ct::SearchPath f;
  std::string error;
  CHECK_MSG(ct::add_archive(f, "pak0.pk3", ge::vfs::write_stored_zip(in), error), error);
  const ct::MaterialSet set = ct::open_materials(f, {});
  ct::OpenedModel m;
  CHECK_MSG(ge::classic::figure_parts(f, "sarge", m, error, &set.book), error);
  CHECK(m.skins.size() == 1);
  if (m.skins.empty()) return;
  int lit = 0, cut = 0, legs = 0, face = 0, sheen = 0, through = 0;
  const std::vector<uint8_t>& px = m.skins[0].rgba;
  for (size_t i = 0; i + 3 < px.size(); i += 4) {
    lit += px[i] == 150 && px[i + 3] == 255;
    cut += px[i] == 0 && px[i + 3] == 0;
    legs += px[i] == 90 && px[i + 3] == 255;
    through += px[i] == 90 && px[i + 3] != 255;
    face += px[i] == 210;
    sheen += px[i] == 30;
  }
  CHECK_MSG(lit > 0 && cut > 0, std::to_string(lit) + " lit, " + std::to_string(cut) + " cut");
  CHECK(legs > 0 && through == 0);
  CHECK(face > 0 && sheen == 0);
}
