// Return to Castle Wolfenstein characters loaded through the kit's readers and posed: a clip's
// frames at a moment, a skeletal body with its head and a belt hung on its tags, the scale, the
// blink surface, the weapon in the hand with its flash, and a figure with a file that does not
// read.
//
// ge:summary Tests a Return to Castle Wolfenstein character loaded and posed from fixture files
// ge:keywords rtcw figure load pose clip-frames skeletal head accessory scale blink
// ge:keywords held-weapon flash
// ge:skill classic testing
// test-links: ge_classic
#include <cmath>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "morph/bone_model.hpp"
#include "morph/write.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

namespace {

namespace cl = ge::classic;
namespace mo = ge::morph;

using Files = std::map<std::string, std::vector<uint8_t>>;

std::vector<uint8_t> text(const std::string& s) { return {s.begin(), s.end()}; }

ge::gen3::LodFind finder(const Files& files) {
  return [&files](const std::string& name, std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(name);
    return it == files.end() ? std::span<const uint8_t>() : std::span<const uint8_t>(it->second);
  };
}

// A pelvis and a spine 10 up from it carrying a head tag; a belt tag on the pelvis. Two frames,
// the root 2 higher on the second. One triangle on the spine named `u_body`, one `h_blink`.
mo::BoneModel body() {
  mo::BoneModel m;
  m.bones = {{"pelvis", -1, 0, 0, false}, {"spine", 0, 1, 10, false}};
  for (int f = 0; f < 2; f++) {
    mo::BoneModel::Frame fr;
    fr.root = {0, 0, float(f) * 2};
    fr.radius = 20;
    fr.bones.resize(2);
    for (auto& b : fr.bones) b.toward = {-90, 0};
    m.frames.push_back(fr);
  }
  for (const char* name : {"u_body", "h_blink"}) {
    mo::BoneModel::Surface s;
    s.name = name;
    s.fewest_vertices = 3;
    const float offsets[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (const auto& o : offsets) {
      mo::BoneModel::Vertex vx;
      vx.normal = {1, 0, 0};
      vx.first_weight = uint32_t(s.weights.size());
      vx.weight_count = 1;
      s.weights.push_back({1, 1, {o[0], o[1], o[2]}});
      s.vertices.push_back(vx);
    }
    s.indices = {0, 1, 2};
    s.collapse = {0, 0, 1};
    s.bone_refs = {0, 1};
    m.surfaces.push_back(s);
  }
  m.tags = {{"tag_head", 1}, {"tag_bright", 0}, {"tag_weapon", 1}};
  return m;
}

// A third-family model of one triangle `size` across and one surface `name`.
mo::Model piece(float size, const char* name) {
  mo::Model m;
  m.st = {0, 0, 1, 0, 0, 1};
  m.indices = {0, 1, 2};
  m.source_vertex = {0, 1, 2};
  mo::Frame f;
  f.positions = {0, 0, 0, size, 0, 0, 0, size, 0};
  m.frames = {f};
  mo::Surface s;
  s.name = name;
  s.materials = {"own.tga"};
  s.vertex_count = 3;
  s.index_count = 3;
  m.surfaces = {s};
  return m;
}

Files guard(float scale) {
  const std::string dir = "models/players/guard/";
  Files f;
  f[dir + "head_default.skin"] = text("h_head,models/players/guard/head.tga\n");
  f[dir + "head.mdc"] = mo::write_model3(piece(4, "h_head"));  // only the compressed form
  f[dir + "body_default.skin"] = text(
      "u_body,models/players/guard/body.tga\nh_blink,models/players/guard/lid.tga\n"
      "md3_beltr,belt.md3\n" +
      (scale > 0 ? "playerscale," + std::to_string(scale) + "\n" : std::string()));
  f[dir + "body.mds"] = mo::write_bone_model(body());
  f[dir + "belt.md3"] = mo::write_model3(piece(2, "belt"));
  f[dir + "wolfanim.cfg"] = text("VERSION 2\nSKELETAL\nSTARTANIMS\nstand 0 2 2 10 0\nENDANIMS\n");
  return f;
}

const cl::RtcwMesh* mesh(const cl::RtcwPosedFigure& p, const std::string& part,
                         const std::string& surface) {
  for (const cl::RtcwMesh& m : p.meshes)
    if (m.part == part && m.surface == surface) return &m;
  return nullptr;
}

bool near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

}  // namespace

TEST(a_clip_reaches_its_frames_after_its_lead_in_and_loops) {
  cl::RtcwClip c;
  c.first = 10;
  c.frames = 4;
  c.loop_frames = 2;
  c.frame_ms = 100;
  c.initial_ms = 50;
  mo::FramePair p = cl::rtcw_clip_frames(c, 20);
  CHECK(p.from == 10 && p.to == 10);
  p = cl::rtcw_clip_frames(c, 100);
  CHECK(p.from == 10 && p.to == 11 && near(p.part, 0.5f));
  p = cl::rtcw_clip_frames(c, 50 + 350);  // frames 3 then 4: 4 goes round to the loop's first
  CHECK(p.from == 13 && p.to == 12 && near(p.part, 0.5f));
  c.loop_frames = 0;
  p = cl::rtcw_clip_frames(c, 2000);
  CHECK(p.from == 13 && p.to == 13);
  // A frame longer than a fifth of a second is never waited for whole: the clock lets no frame
  // stand further ahead than that, so the next one shows at once when its time comes.
  c.frame_ms = 250;
  c.initial_ms = 250;
  c.loop_frames = 2;
  p = cl::rtcw_clip_frames(c, 250);
  CHECK(p.from == 10 && p.to == 11 && near(p.part, 1.0f));
}

TEST(a_skeletal_figure_loads_through_the_kit_and_hangs_its_parts) {
  const Files files = guard(0);
  cl::RtcwFigure fig;
  std::string why;
  CHECK_MSG(cl::load_rtcw_figure(finder(files), "guard", "default", "default",
                                 cl::RtcwFigureFallback::kSinglePlayer, cl::RtcwRelease::kSingle,
                                 &fig, &why),
            why);
  CHECK(fig.files.skeletal);
  CHECK(fig.has_table && fig.table.clips.size() == 1);
  CHECK(!fig.head.model.levels.empty());
  CHECK(!fig.acc[size_t(cl::RtcwAcc::kBeltLeft)].model.levels.empty());

  cl::RtcwFigurePose pose;
  pose.legs_clip = pose.torso_clip = 0;
  pose.legs_ms = pose.torso_ms = 0;
  cl::RtcwPosedFigure posed;
  cl::pose_rtcw_figure(fig, pose, &posed);
  const cl::RtcwMesh* b = mesh(posed, "body", "u_body");
  CHECK(b != nullptr && b->material == "models/players/guard/body.tga");
  CHECK(mesh(posed, "body", "h_blink") == nullptr);
  // The head stands on the spine's tag, 10 above the pelvis.
  const cl::RtcwMesh* h = mesh(posed, "head", "h_head");
  CHECK(h != nullptr && near(h->positions[2], 10) && near(h->positions[3], 4));
  CHECK(h->material == "models/players/guard/head.tga");
  // The belt in the left slot hangs on the pelvis's tag, its own material (no skin).
  const cl::RtcwMesh* belt = mesh(posed, "tag_bright", "belt");
  CHECK(belt != nullptr && near(belt->positions[2], 0) && belt->material == "own.tga");

  pose.blink = true;
  pose.legs_ms = pose.torso_ms = 150;  // the lead-in, then half way: the root 1 up
  cl::pose_rtcw_figure(fig, pose, &posed);
  CHECK(mesh(posed, "body", "h_blink") != nullptr);
  h = mesh(posed, "head", "h_head");
  CHECK(h != nullptr && near(h->positions[2], 11));
}

TEST(the_scale_scales_every_part_and_keeps_the_feet_down) {
  const Files files = guard(0.5f);
  cl::RtcwFigure fig;
  std::string why;
  CHECK_MSG(cl::load_rtcw_figure(finder(files), "guard", "default", "default",
                                 cl::RtcwFigureFallback::kSinglePlayer, cl::RtcwRelease::kSingle,
                                 &fig, &why),
            why);
  cl::RtcwPosedFigure posed;
  cl::pose_rtcw_figure(fig, {}, &posed);
  const cl::RtcwMesh* h = mesh(posed, "head", "h_head");
  // 24 * (1 - 0.5) lower, and the spine's 10 and the head's 4 halved.
  CHECK(h != nullptr && near(h->positions[2], -12 + 5) && near(h->positions[3], 2));
}

TEST(the_weapon_hangs_on_tag_weapon_at_its_own_size_and_its_flash_on_the_gun) {
  Files files = guard(0.5f);
  mo::Model gun = piece(8, "gun");
  gun.tag_names = {"tag_flash"};
  mo::TagPose muzzle;
  muzzle.origin = {8, 0, 0};
  gun.frames[0].tags = {muzzle};
  files["models/weapons2/mp40/mp40.md3"] = mo::write_model3(gun);
  files["models/weapons2/mp40/mp40_flash.mdc"] = mo::write_model3(piece(1, "flash"));
  cl::RtcwFigure fig;
  std::string why;
  CHECK_MSG(cl::load_rtcw_figure(finder(files), "guard", "default", "default",
                                 cl::RtcwFigureFallback::kSinglePlayer, cl::RtcwRelease::kSingle,
                                 &fig, &why),
            why);
  cl::RtcwHeldWeapon held;
  // A skeletal model the files lack: the third-person one is drawn.
  CHECK_MSG(cl::load_rtcw_weapon(finder(files),
                                 {.third_person = "models/weapons2/mp40/mp40.md3",
                                  .skeletal = "models/weapons2/mp40/ss_mp40.md3",
                                  .spun_barrel = false},
                                 true, &held, &why),
            why);
  CHECK(held.gun_path == "models/weapons2/mp40/mp40.md3");
  CHECK(!held.flash.levels.empty() && held.barrel.levels.empty());

  cl::RtcwFigurePose pose;
  pose.weapon = &held;
  cl::RtcwPosedFigure posed;
  cl::pose_rtcw_figure(fig, pose, &posed);
  CHECK(mesh(posed, "flash", "flash") == nullptr);  // not firing
  const cl::RtcwMesh* g = mesh(posed, "weapon", "gun");
  // On the spine's tag (12 lower, the spine's 10 halved), the gun at its own 8 across.
  CHECK(g != nullptr && near(g->positions[2], -7) && near(g->positions[3], 8));
  CHECK(g->material == "own.tga");

  pose.flash = true;
  pose.flash_roll = 90;
  cl::pose_rtcw_figure(fig, pose, &posed);
  const cl::RtcwMesh* fl = mesh(posed, "flash", "flash");
  // At the muzzle, 8 along the gun; rolled a quarter turn, its side points up.
  CHECK(fl != nullptr && near(fl->positions[0], 8) && near(fl->positions[2], -7));
  CHECK(near(fl->positions[6], 8) && near(fl->positions[7], 0) && near(fl->positions[8], -6));

  CHECK(!cl::load_rtcw_weapon(finder(files),
                              {.third_person = "models/weapons2/none/none.md3", .skeletal = ""},
                              false, &held, &why));
  CHECK_MSG(why.find("none.md3") != std::string::npos, why);
}

TEST(the_lopers_spinner_turns_on_tag_spinner_and_stops_when_dead) {
  CHECK_BITS(cl::rtcw_spinner_yaw(1000, false), -300.0f);
  CHECK_BITS(cl::rtcw_spinner_yaw(1000, true), 0.0f);

  const Files guard_files = guard(0);
  Files files;
  for (const auto& [name, bytes] : guard_files)
    files["models/players/loper/" + name.substr(name.rfind('/') + 1)] = bytes;
  mo::BoneModel b = body();
  b.tags.push_back({"tag_spinner", 1});
  files["models/players/loper/body.mds"] = mo::write_bone_model(b);
  files["models/players/loper/spinner.mdc"] = mo::write_model3(piece(5, "blades"));

  cl::RtcwFigure fig;
  std::string why;
  CHECK_MSG(cl::load_rtcw_figure(finder(files), "loper", "default", "default",
                                 cl::RtcwFigureFallback::kSinglePlayer, cl::RtcwRelease::kSingle,
                                 &fig, &why),
            why);
  CHECK(!fig.spinner.levels.empty());
  cl::RtcwFigurePose pose;
  pose.spinner_yaw = 90;
  cl::RtcwPosedFigure posed;
  cl::pose_rtcw_figure(fig, pose, &posed);
  const cl::RtcwMesh* sp = mesh(posed, "spinner", "blades");
  // On the spine's tag, 10 up; a quarter turn takes its x side round to y.
  CHECK(sp != nullptr && near(sp->positions[2], 10));
  CHECK(near(sp->positions[3], 0) && near(sp->positions[4], 5));

  // A figure from any other folder carries none.
  cl::RtcwFigure guard_fig;
  CHECK_MSG(cl::load_rtcw_figure(finder(guard_files), "guard", "default", "default",
                                 cl::RtcwFigureFallback::kSinglePlayer, cl::RtcwRelease::kSingle,
                                 &guard_fig, &why),
            why);
  CHECK(guard_fig.spinner.levels.empty());
}

TEST(a_chosen_file_that_does_not_read_fails_the_load_with_its_name) {
  Files files = guard(0);
  files["models/players/guard/body.mds"] = text("not a body");
  cl::RtcwFigure fig;
  std::string why;
  CHECK(!cl::load_rtcw_figure(finder(files), "guard", "default", "default",
                              cl::RtcwFigureFallback::kSinglePlayer, cl::RtcwRelease::kSingle, &fig,
                              &why));
  CHECK_MSG(why.find("body.mds") != std::string::npos, why);
}
