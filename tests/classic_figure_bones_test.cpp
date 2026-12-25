// A soldier on bones baked into one model's runs (classic/figure_bones.hpp): the clip table read,
// a run's frames off its clip, the head on the body's tag and the gun in his hand until he dies,
// a part the files lack left off, and a figure whose table lacks a clip refused with its name.
//
// ge:summary Test: a figure on bones baked into whole-body runs with its head and gun
// ge:keywords test figure_bones read_clip_table wolfanim soldier runs head gun dropped
// ge:skill classic morph testing
#include "shooters_edge/classic/figure_bones.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "check.hpp"
#include "morph/bone_model.hpp"
#include "morph/compressed.hpp"
#include "morph/write.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gc = ge::classic;
namespace ct = ge::classic::content;
namespace mo = ge::morph;

constexpr int kFrames = 9;

// A body of one triangle on a hip and a hand 10 over it, the root a unit further on each frame.
mo::BoneModel body() {
  mo::BoneModel m;
  m.bones = {{"hip", -1, 0, 0, false}, {"hand", 0, 0, 10, true}};
  for (int f = 0; f < kFrames; f++) {
    mo::BoneModel::Frame frame;
    frame.root = {float(f), 0, 0};
    frame.radius = 20;
    frame.bones.resize(2);
    for (auto& b : frame.bones) b.toward = {-90, 0};  // straight up
    m.frames.push_back(frame);
  }
  mo::BoneModel::Surface s;
  s.name = "u_body";
  s.fewest_vertices = 3;
  const float at[3][3] = {{0, 0, 0}, {4, 0, 0}, {0, 4, 0}};
  for (uint32_t v = 0; v < 3; v++) {
    mo::BoneModel::Vertex x;
    x.normal = {0, 0, 1};
    x.first_weight = v;
    x.weight_count = 1;
    s.vertices.push_back(x);
    s.weights.push_back({0, 1, {at[v][0], at[v][1], at[v][2]}});
  }
  s.indices = {0, 1, 2};
  s.collapse = {0, 0, 1};
  s.bone_refs = {0};
  m.surfaces = {s};
  m.tags = {{"tag_head", 1}, {"tag_weapon", 1}, {"tag_bright", 1}};
  return m;
}

std::vector<uint8_t> bytes_of(const std::string& text) { return {text.begin(), text.end()}; }

// Every run at frame 0, but `run` at 2 to 5 and the first death at 6 to 8.
std::string table(bool whole = true) {
  std::string t = "// a table\nSTAND_machinegun 0 1 0 20\nalert_run_2h 2 4 4 20\n";
  t += "firing_machinegun 0 1 0 20\njump_1step_2h 0 1 0 20\ndeath_machinegun_1 6 3 0 20\n";
  if (whole) t += "death_rifle_head_2 0 1 0 20\ndeath_gut 0 1 0 20\n";
  return t;
}

ct::SearchPath files(const std::string& clips, bool with_gun) {
  mo::Model part = mo::sample_model();
  part.skins.clear();
  part.skin_paths = {"a.tga"};
  const ge::assets::Image grey{4, 4, std::vector<uint8_t>(64, 90)};
  std::vector<std::pair<std::string, std::vector<uint8_t>>> in = {
      {"models/players/man/body.mds", mo::write_bone_model(body())},
      {"models/players/man/wolfanim.cfg", bytes_of(clips)},
      {"models/players/man/body_blue.skin",
       bytes_of("u_body,\"a.tga\"\nmd3_back,\"nothing.mdc\"\n")},
      // The head's own skin names its model.
      {"models/players/man/head_blue.skin", bytes_of("md3_part,\"head.mdc\"\nu_head,\"a.tga\"\n")},
      {"models/players/man/head.mdc", mo::write_model_compressed(part)},
      {"a.tga", ge::assets::encode_tga(grey)}};
  // What the campaign's skin files say: a packed model by its working name, a hat by a skin file
  // that names its model and picture, a belt; and a head no skin names, only pictures.
  mo::Model head = part;
  head.tag_names = {"tag_mouth"};
  for (mo::Frame& frame : head.frames) frame.tags.assign(1, mo::TagPose{});
  in.push_back({"models/players/man/acc/cap_model.mdc", mo::write_model_compressed(part)});
  in.push_back({"models/players/man/acc/belt.mdc", mo::write_model_compressed(part)});
  in.push_back({"models/players/man/helm.mdc", mo::write_model_compressed(head)});
  in.push_back({"models/players/man/body_worn.skin",
                bytes_of("u_body,\"a.tga\"\nmd3_beltr,acc/belt.md3\n")});
  in.push_back({"models/players/man/head_worn.skin",
                bytes_of("md3_part,helm.md3\nmd3_hat,\"acc/cap\"\nu_head,a.tga\n")});
  in.push_back({"models/players/man/acc/cap.skin", bytes_of("md3_part,cap_model.md3\nu,a.tga\n")});
  in.push_back({"models/players/man/head_bare.skin", bytes_of("tag_mouth,\nu_head,a.tga\n")});
  if (with_gun)
    in.push_back({"models/weapons2/thompson/thompson.mdc", mo::write_model_compressed(part)});
  ct::SearchPath f;
  std::string error;
  CHECK_MSG(ct::add_archive(f, "pak0.pk3", ge::vfs::write_stored_zip(in), error), error);
  return f;
}

}  // namespace

TEST(a_clip_table_is_read_by_name_the_first_of_a_name_standing) {
  const auto clips = gc::read_clip_table("// x 1 2\nWalk 10 5 0 20 // on\nwalk 90 5\nbad 3\n");
  CHECK(clips.size() == 1 && clips.at("walk").first == 10 && clips.at("walk").count == 5);
}

TEST(a_man_on_bones_is_one_model_of_runs_with_his_head_and_his_gun) {
  const ct::SearchPath f = files(table(), true);
  CHECK(gc::figure_bones_at(f, "models/players/man/"));
  CHECK(!gc::figure_bones_at(f, "models/players/nobody/"));
  ct::OpenedModel m;
  std::string error;
  CHECK_MSG(gc::figure_bones(f, "models/players/man/", "blue", m, error), error);
  const uint32_t part = mo::sample_model().vertex_count();
  CHECK(m.form == ct::ModelForm::morph && m.morph.vertex_count() == 3 + 2 * part);
  CHECK(m.morph.frames.size() == 1 + 4 + 1 + 1 + 3 + 1 + 1);
  if (m.morph.frames.size() != 12) return;
  CHECK(m.morph.frames[0].name == "stand1" && m.morph.frames[4].name == "run4" &&
        m.morph.frames[9].name == "deatha3");
  // Each frame is a group of its own: the window asks for a frame by its group's number.
  for (size_t k = 0; k < m.morph.frames.size(); k++) CHECK(m.morph.frames[k].group == int(k));
  // The body where its clip's frame has it.
  CHECK(std::fabs(m.morph.frames[1].positions[0] - 2) < 0.1f);
  CHECK(std::fabs(m.morph.frames[9].positions[0] - 8) < 0.1f);
  // How far the gun's points spread: a gun in his hand, a point once he has let go.
  const auto spread = [&](size_t frame) {
    const std::vector<float>& p = m.morph.frames[frame].positions;
    float lo = 1e9f, hi = -1e9f;
    for (size_t v = 3 + part; v < 3 + 2 * part; v++) {
      lo = std::min(lo, p[v * 3 + 2]);
      hi = std::max(hi, p[v * 3 + 2]);
    }
    return hi - lo;
  };
  CHECK(spread(0) > 1 && spread(9) < 0.1f);
  for (const mo::Frame& frame : m.morph.frames)
    for (const float x : frame.positions) CHECK(std::isfinite(x));
  // No gun in the files: he goes without.
  CHECK(gc::figure_bones(files(table(), false), "models/players/man/", "blue", m, error));
  CHECK(m.morph.vertex_count() == 3 + part);
}

TEST(a_man_whose_table_lacks_a_clip_is_refused_by_its_name) {
  ct::OpenedModel m;
  std::string error;
  CHECK(!gc::figure_bones(files(table(false), true), "models/players/man/", "blue", m, error));
  CHECK_MSG(error.find("death_rifle_head_2") != std::string::npos, error);
  error = "x";
  CHECK(!gc::figure_bones({}, "models/players/man/", "blue", m, error) && error.empty());
}

// Any runs at all: a clip spread over as many frames as asked, a run held at its end or going
// round, the torso by a clip of its own (in any spelling: capitals don't count), and nothing in the
// hands of one that names no weapon.
TEST(a_figure_is_baked_in_the_runs_it_is_dressed_for) {
  const gc::FigureRun runs[] = {
      {.name = "go", .legs = "alert_run_2h", .frames = 2},
      {.name = "fall", .legs = "death_machinegun_1", .frames = 2, .once = true},
      {.name = "both", .legs = "alert_run_2h", .torso = "death_MachineGun_1", .frames = 1}};
  gc::FigureDress dress{.folder = "models/players/man/", .skin = "blue", .runs = runs};
  const ct::SearchPath f = files(table(), true);
  ct::OpenedModel m;
  std::string error;
  CHECK_MSG(gc::figure_bones(f, dress, m, error), error);
  const uint32_t part = mo::sample_model().vertex_count();
  CHECK(m.morph.vertex_count() == 3 + part && m.morph.frames.size() == 5);
  if (m.morph.frames.size() != 5) return;
  const auto at = [&](size_t frame) { return m.morph.frames[frame].positions[0]; };
  CHECK(std::fabs(at(0) - 2) < 0.1f && std::fabs(at(1) - 4) < 0.1f);  // half the clip each
  CHECK(std::fabs(at(2) - 6) < 0.1f && std::fabs(at(3) - 8) < 0.1f);  // its first and its last
  CHECK(m.morph.frames[4].name == "both1");
  dress.weapon = "models/weapons2/thompson/thompson.mdc";
  CHECK(gc::figure_bones(f, dress, m, error) && m.morph.vertex_count() == 3 + 2 * part);
  dress.head = "nobody";  // a head's skin the files lack: no head, still a man
  CHECK(gc::figure_bones(f, dress, m, error) && m.morph.vertex_count() == 3 + part);
}

TEST(a_figure_wears_what_its_skin_files_name) {
  const gc::FigureRun runs[] = {{.name = "go", .legs = "alert_run_2h", .frames = 1}};
  gc::FigureDress dress{.folder = "models/players/man/", .skin = "worn", .runs = runs};
  const ct::SearchPath f = files(table(), true);
  const uint32_t part = mo::sample_model().vertex_count();
  ct::OpenedModel m;
  std::string error;
  CHECK_MSG(gc::figure_bones(f, dress, m, error), error);
  CHECK(m.morph.vertex_count() == 3 + 3 * part);  // the head, its cap and the belt
  dress.head = "bare";                            // the folder's own head, by no skin's word
  CHECK(gc::figure_bones(f, dress, m, error) && m.morph.vertex_count() == 3 + 2 * part);
}
