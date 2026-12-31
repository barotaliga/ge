// LAB `rtcw-held`: Return to Castle Wolfenstein's weapons as their holder sees them
// (client/rtcw_held.hpp), loaded from the game's own packs and drawn on the CPU from the eye: each
// weapon standing, shooting (its flash just lit) and half way through its reload.
//
// `--content` is the game's base folder (its .pk3 files); `--weapons` keeps some of them (numbers
// of `RtcwWeapon`, comma separated), `--fov` is the picture's width in degrees. `--side=axis` or
// `allies` draws a match's own instead: the weapons with an arm in their model and the classes'
// tools (RtcwHeldTool). It needs the packs, so it has no smoke run.
//
// ge:summary Lab: Return to Castle Wolfenstein's first-person weapons drawn as their holder sees
// ge:keywords lab rtcw rtcw_held first-person view-weapon hands reload flash class-tools
// ge:skill classic labs
// ge:test tests/rtcw_held_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/model.hpp"
#include "core/libm/libm.hpp"
#include "lab/lab.hpp"
#include "lab/model_view.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_held.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_shape.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace ct = ge::classic::content;
namespace gc = ge::classic;
namespace lab = ge::lab;
namespace labs = shooters_edge::labs;

constexpr int kPanelW = 320, kPanelH = 240, kWeaponsAcross = 2;

struct Moment {
  const char* name;
  int32_t clip, ms;  // the clip and how far into it (below 0: half way)
};
constexpr Moment kMoments[] = {
    {"idle", gc::kRtcwHandsIdle1, 500},
    {"shot", gc::kRtcwHandsAttack1, 20},
    {"reload", gc::kRtcwHandsReload1, -1},
};
constexpr int kMomentCount = int(std::size(kMoments));

gc::RtcwPosedFigure pose_at(const cl::RtcwHeldModel& held, const Moment& m, bool axis) {
  const ge::gen3::FigureClip& clip = held.clips[size_t(m.clip)].clip;
  const int32_t ms = m.ms >= 0 ? m.ms : clip.count * clip.frame_ms / 2;
  cl::RtcwHeldClock clock;
  for (int32_t at = 0; at <= ms; at += 5) cl::run_rtcw_held(held, {at, m.clip}, clock);
  cl::RtcwHeldPose pose;
  cl::rtcw_held_pieces(
      held, clock, cl::rtcw_held_place(held.weapon, {}),
      {.owns_scope = true, .shot_ms = m.clip == gc::kRtcwHandsAttack1 ? ms : 1000, .axis = axis},
      &pose);
  gc::RtcwPosedFigure out;
  for (const cl::RtcwHeldPiece& p : pose.pieces)
    gc::add_rtcw_model(*p.model, p.frames, p.at, p.part, &out);
  return out;
}

std::string name_of(int32_t weapon) {
  constexpr const char* kTools[] = {"Syringe", "Med pack", "Ammo pack", "Pliers", "Smoke grenade"};
  if (weapon >= gc::kRtcwWeaponCount) return kTools[weapon - gc::kRtcwWeaponCount];
  return std::string(gc::rtcw_sp_items()[size_t(gc::rtcw_sp_find_weapon_item(weapon))].pickup_name);
}

// All that a holder sees in the campaign, or what a match draws otherwise.
std::vector<int32_t> all_weapons(bool match) {
  if (match)
    return {gc::kRtcwWeaponKnife,    gc::kRtcwWeaponMauser, gc::kRtcwWeaponMp40,
            gc::kRtcwWeaponThompson, cl::kRtcwHeldSyringe,  cl::kRtcwHeldMedPack,
            cl::kRtcwHeldAmmoPack,   cl::kRtcwHeldPliers,   cl::kRtcwHeldSmokeGrenade};
  std::vector<int32_t> out;
  for (int32_t w = 1; w < gc::kRtcwWeaponCount; ++w)
    if (!gc::rtcw_sp_items()[size_t(gc::rtcw_sp_find_weapon_item(w))].models[1].empty())
      out.push_back(w);
  return out;
}

void run(lab::Lab& l) {
  ct::SearchPath files;
  std::string error;
  const std::string side = l.arg("side");
  const bool match = !side.empty(), axis = side == "axis";
  if (!labs::rtcw_lab_files(l.arg("content"), match, files, error)) {
    l.fail("rtcw-held: " + error, "next: pass --content=<the game's folder of .pk3 files>");
    return;
  }
  const ge::gen3::LodFind find = [&files](const std::string& name, std::vector<uint8_t>& store) {
    return ct::find_file(files, name, store);
  };
  std::vector<int32_t> weapons;
  for (const std::string& name : labs::rtcw_lab_names(l.arg("weapons")))
    weapons.push_back(std::clamp(std::atoi(name.c_str()), 1, int(cl::kRtcwHeldCount) - 1));
  if (weapons.empty()) weapons = all_weapons(match);
  const gc::RtcwRelease release = match ? gc::RtcwRelease::kMulti : gc::RtcwRelease::kSingle;

  const int rows = (int(weapons.size()) + kWeaponsAcross - 1) / kWeaponsAcross;
  const int across = std::min(int(weapons.size()), kWeaponsAcross) * kMomentCount;
  lab::Picture sheet = lab::create_picture(across * kPanelW, rows * kPanelH, {24, 26, 32});
  lab::LabTable table{"Weapons", {"weapon", "parts", "flash", "reload ms", "fault"}, {}};
  const double half = l.arg_num("fov") * (3.14159265358979323846 / 360.0);
  lab::ViewCam cam;
  cam.eye[2] = 0;
  cam.target[2] = 1;
  cam.fov_deg = 2 * ge::core::libm::atan(ge::core::libm::tan(half) * kPanelH / kPanelW) * 180 /
                3.14159265358979323846;
  lab::ViewStyle style;
  style.floor = false;
  int loaded = 0;
  for (size_t i = 0; i < weapons.size(); ++i) {
    cl::RtcwHeldModel held;
    std::string why;
    const std::string name = name_of(weapons[i]);
    const bool ok = cl::load_rtcw_held(find, weapons[i], &held, &why, release);
    const auto parts = std::count_if(held.parts.begin(), held.parts.end(),
                                     [](const auto& p) { return !p.levels.empty(); });
    const ge::gen3::FigureClip& reload = held.clips[gc::kRtcwHandsReload1].clip;
    table.rows.push_back({name, std::to_string(parts), held.flash.levels.empty() ? "-" : "yes",
                          std::to_string(reload.count * reload.frame_ms), why});
    if (!ok) continue;
    ++loaded;
    const int x0 = int(i) % kWeaponsAcross * kMomentCount * kPanelW;
    const int y0 = int(i) / kWeaponsAcross * kPanelH;
    for (int m = 0; m < kMomentCount; ++m) {
      lab::Shape shape;
      ge::assets::Model look;
      labs::rtcw_lab_shape(files, pose_at(held, kMoments[m], axis).meshes, &shape, &look);
      const int x = x0 + m * kPanelW;
      lab::draw_shape(sheet, x, y0, kPanelW, kPanelH, cam, look, shape, style);
      lab::draw_text(sheet, x + 4, y0 + 4, name + ", " + kMoments[m].name, {230, 230, 230});
    }
  }
  l.table(table);
  l.metric("weapons", double(weapons.size()), "count");
  l.metric("loaded", double(loaded), "count");
  l.shot({"held",
          "RTCW WEAPONS IN HAND",
          "Every weapon as its holder sees it: standing, 20 ms into a shot, and half way "
          "through its reload, its hands and moving parts hung on the hands' tags.",
          "a gun low in the view with hands on it, a flash at its muzzle in the middle picture "
          "(none on blades, grenades, the Sten, the flamethrower and the Tesla), no part loose",
          {{"fov", l.arg("fov")}, {"side", match ? side : "campaign"}}},
         sheet);
}

const lab::LabSpec kSpec{
    "rtcw-held",
    lab::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/games/rtcw/client/rtcw_held (the first-person weapon)",
    "classic",
    "Does every weapon stand in its holder's view with its hands and parts in place?",
    {
        {"content", "", "the game's base folder of .pk3 files"},
        {"weapons", "", "the weapons' numbers (empty: all)"},
        {"side", "", "axis or allies: a match's own models and tools (empty: the campaign's)"},
        {"fov", "90", "the view's width, degrees"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
