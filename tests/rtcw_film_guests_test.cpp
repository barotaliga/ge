// games/shooters_edge/games/rtcw/client/rtcw_film_guests.hpp: Wolfenstein's people lent to another
// game's film: each named with his runs, the same runs whatever he holds, his own script's clip in
// each, baked into one model with a frame for every one the film counts.
//
// ge:summary Test: Wolfenstein's figures lent to another game's film and baked with their guns
// ge:keywords test rtcw film guests lend_rtcw_people rtcw_open_guest baked runs held gun
// ge:skill shooter morph testing
#include "shooters_edge/games/rtcw/client/rtcw_film_guests.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "check.hpp"
#include "morph/bone_model.hpp"
#include "morph/compressed.hpp"
#include "morph/write.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_film.hpp"
#include "vfs/zip.hpp"

namespace cl = shooters_edge::client;
namespace ct = ge::classic::content;
namespace mo = ge::morph;

namespace {

constexpr int kFrames = 110;

// The plate he is made of, held by his lower bone.
mo::BoneModel::Surface plate() {
  mo::BoneModel::Surface made;
  made.name = "u_body";
  made.fewest_vertices = 4;
  made.weights = {{0, 1, {0, 0, 0}}, {0, 1, {4, 0, 0}}, {0, 1, {0, 4, 0}}, {0, 1, {4, 4, 0}}};
  made.vertices.resize(made.weights.size(), {{0, 0, 1}, {}, 0, 1});
  for (uint32_t n = 0; auto& corner : made.vertices) corner.first_weight = n++;
  made.indices = {0, 1, 2, 2, 1, 3};
  made.collapse = {0, 0, 1, 2};
  made.bone_refs = {0};
  return made;
}

// A plate that slides a unit along with every frame, so its place tells which one is shown; his
// head and his gun hang on the bone over it.
mo::BoneModel body() {
  constexpr float kSlide = 1, kReach = 20;
  mo::BoneModel out;
  out.bones = {{"root", -1, 0, 0, false}, {"arm", 0, 0, 10, true}};
  out.tags = {{"tag_weapon", 1}, {"tag_head", 1}};
  out.surfaces.push_back(plate());
  out.frames.resize(kFrames);
  for (float along = 0; auto& shown : out.frames) {
    shown.radius = kReach;
    shown.root = {along, 0, 0};
    shown.bones.assign(out.bones.size(), {{}, {-90, 0}});
    along += kSlide;
  }
  return out;
}

std::vector<uint8_t> bytes_of(const std::string& text) { return {text.begin(), text.end()}; }

constexpr const char* kTable =
    "VERSION 2 SKELETAL STARTANIMS\n"
    "rests 0 10 10 20 0\nstrolls 10 10 10 20 60\nruns 20 8 8 20 200\nguards 30 10 10 20 0\n"
    "fires 40 5 0 20 0\ndeath_1 50 40 0 20 0\ndeath_2 90 10 0 20 0\n"
    "crawls 100 0 0 0 0\n"
    "ENDANIMS\n";
constexpr const char* kScript =
    "ANIMATIONS\n"
    "STATE RELAXED { idle { default { both rests\n} } walk { default { both strolls\n} } }\n"
    "STATE ALERT { idle { default { both guards\n} } walk { default { both strolls\n} } }\n"
    "STATE COMBAT { idle { default { both guards\n} } run { default { both runs\n} }\n"
    "  walkcr { default { both crawls\n} } }\n"
    "STATECHANGES\n"
    "EVENTS\nfireweapon { default { torso fires\n} }\n"
    "death { default { both death_1\n both death_2\n} }\n";

ct::SearchPath packs() {
  mo::Model part = mo::sample_model();
  part.skins.clear();
  part.skin_paths = {"a.tga"};
  const std::vector<uint8_t> gun = mo::write_model_compressed(part);
  const ge::assets::Image grey{4, 4, std::vector<uint8_t>(64, 90)};
  std::vector<std::pair<std::string, std::vector<uint8_t>>> in = {
      {"a.tga", ge::assets::encode_tga(grey)},
      {"models/weapons2/mp40/mp40.mdc", gun},
      {"models/weapons2/thompson/thompson.mdc", gun},
      {"models/weapons2/mp40/ss_mp40.mdc", gun}};
  for (const std::string at : {"models/players/infantryss/", "models/players/multi_axis/"}) {
    in.emplace_back(at + "body.mds", mo::write_bone_model(body()));
    in.emplace_back(at + "wolfanim.cfg", bytes_of(kTable));
    in.emplace_back(at + "wolfanim.script", bytes_of(kScript));
  }
  in.emplace_back("models/players/infantryss/body_default.skin", bytes_of("u_body,\"a.tga\"\n"));
  for (const std::string as : {"soldier", "medic", "engineer", "lieutenant"})
    in.emplace_back("models/players/multi_axis/body_red" + as + "1.skin",
                    bytes_of("u_body,\"a.tga\"\n"));
  ct::SearchPath f;
  std::string error;
  CHECK_MSG(ct::add_archive(f, "pak0.pk3", ge::vfs::write_stored_zip(in), error), error);
  return f;
}

// Where the body stands on the frame `k` into the run `name`, as the film counts them.
float stands(const ct::OpenedModel& m, const std::vector<cl::FilmClip>& clips,
             const std::string& name, int k) {
  const auto it = std::ranges::find(clips, name, &cl::FilmClip::name);
  CHECK_MSG(it != clips.end(), name);
  if (it == clips.end()) return -1;
  const auto frame = static_cast<size_t>(it->first) + static_cast<size_t>(k);
  CHECK(frame < m.morph.frames.size());
  CHECK(m.morph.frames[frame].name == name + std::to_string(k + 1));
  return m.morph.frames[frame].positions[0];
}

}  // namespace

TEST(each_of_them_is_lent_with_the_runs_his_model_has_whatever_he_holds) {
  const ct::SearchPath files = packs();
  cl::FilmCast cast;
  cl::rtcw_film_cast(cast);
  std::vector<cl::FilmFigure> figures;
  std::vector<std::vector<cl::FilmClip>> clips;
  cast.lend(files, figures, clips);
  CHECK(figures.size() == 5 && clips.size() == 5);  // the campaign's one, a side's four classes
  if (figures.size() != 5) return;
  CHECK(figures[0].name == "infantryss" && figures[0].holds == "mp40" && !figures[0].arms_hang);
  CHECK(figures[1].name == "axis_soldier" && figures[1].arms_hang);
  CHECK(figures[1].model != figures[2].model);  // each class by the clothes it wears
  const cl::FilmShot* const gun = cast.shot("mp40");
  CHECK(gun != nullptr && !gun->carried.empty());
  if (gun == nullptr) return;

  const uint32_t part = mo::sample_model().vertex_count();
  for (size_t who = 0; who < 2; ++who) {
    int frames = 0;
    for (const cl::FilmClip& c : clips[who]) {
      CHECK(c.first == frames && c.count > 0);
      frames += c.count;
    }
    std::string error;
    ct::OpenedModel armed, bare;
    CHECK_MSG(cl::rtcw_open_guest(files, {.held = gun->carried}, figures[who].model, armed, error),
              error);
    CHECK_MSG(cl::rtcw_open_guest(files, {}, figures[who].model, bare, error), error);
    CHECK(armed.morph.frames.size() == static_cast<size_t>(frames));
    CHECK(bare.morph.frames.size() == static_cast<size_t>(frames));
    CHECK(armed.morph.vertex_count() == 4 + part && bare.morph.vertex_count() == 4);
    if (armed.morph.frames.size() != static_cast<size_t>(frames)) return;
    // A gun the packs hold only as the campaign has it: a match's man holds that one.
    const cl::FilmShot* const other = cast.shot("thompson");
    CHECK(other != nullptr);
    if (other == nullptr) return;
    ct::OpenedModel lent;
    CHECK_MSG(cl::rtcw_open_guest(files, {.held = other->carried}, figures[who].model, lent, error),
              error);
    CHECK(lent.morph.vertex_count() == 4 + part);
    // On guard with a gun; at ease with none, where his program has him so.
    CHECK(std::fabs(stands(armed, clips[who], "stand", 0) - 30) < 0.1f);
    CHECK(std::fabs(stands(bare, clips[who], "stand", 0) - (who == 0 ? 0 : 30)) < 0.1f);
    CHECK(std::fabs(stands(armed, clips[who], "run", 3) - 23) < 0.1f);
    // A move his table names with no frames, and one his script lacks: no run of his.
    for (const char* lacks : {"crwalk", "swim"})
      CHECK(std::ranges::find(clips[who], lacks, &cl::FilmClip::name) == clips[who].end());
    // A longer clip is sampled to its end.
    const auto falls = std::ranges::find(clips[who], "deatha", &cl::FilmClip::name);
    CHECK(falls != clips[who].end() && falls->count == 16 && !falls->loops);
    CHECK(std::fabs(stands(armed, clips[who], "deatha", 15) - 89) < 0.1f);
    CHECK(std::ranges::find(clips[who], "deathb", &cl::FilmClip::name) != clips[who].end());
    CHECK(std::ranges::find(clips[who], "deathc", &cl::FilmClip::name) == clips[who].end());
  }
}

TEST(a_dress_nobody_packed_is_refused_by_its_file) {
  ct::OpenedModel m;
  std::string error;
  CHECK(!cl::rtcw_open_guest(packs(), {}, "models/players/nobody/body_default.skin", m, error));
  CHECK_MSG(error.find("nobody") != std::string::npos, error);
  CHECK(!cl::rtcw_file_marks("models/players/loper/body_default.skin").empty());
  CHECK(cl::rtcw_file_marks("models/players/infantryss/body_default.skin").empty());
}
