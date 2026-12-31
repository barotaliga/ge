// Another game's figure in Quake III Arena's window: runs, the frame picked, the figures read
// (q3_worn_figure.hpp).
//
// ge:summary Another game's one-piece figure in Quake III Arena's window: runs, pose, reading
// ge:keywords q3 remix cr_player worn-figure frame-runs stem axe crouch
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/games/q3/client/q3_worn_figure.hpp"

#include <algorithm>
#include <cstddef>

#include "shooters_edge/games/q3/client/q3_worn_things.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;
using models::FrameKind;

constexpr int32_t kFramesPerSecond = 10;  // both games' figures step at their servers' pace

// A frame name's stem: lower case, less its trailing digits, of a tail of three or more the first
// kept (a variant: "pain2" of "pain203").
std::string stem_of(std::string_view name) {
  size_t end = name.size();
  while (end > 0 && name[end - 1] >= '0' && name[end - 1] <= '9') --end;
  if (name.size() - end >= 3) ++end;
  std::string out(name.substr(0, end));
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  return out;
}

bool axe_run(const Q3FigureRun& r) { return r.stem.starts_with("ax"); }

// The `nth` run of `kind` (counted round), among those named for the axe when `axe` holds and the
// figure has any, else among the others; -1: the figure has none of the kind.
int pick(std::span<const Q3FigureRun> runs, FrameKind kind, bool axe, int nth) {
  std::vector<int> of_axe, others;
  for (size_t i = 0; i < runs.size(); ++i)
    if (runs[i].kind == kind) (axe_run(runs[i]) ? of_axe : others).push_back(int(i));
  const std::vector<int>& from = axe && !of_axe.empty() ? of_axe : others.empty() ? of_axe : others;
  if (from.empty()) return -1;
  return from[size_t(nth) % from.size()];
}

int named(std::span<const Q3FigureRun> runs, std::string_view stem) {
  for (size_t i = 0; i < runs.size(); ++i)
    if (runs[i].stem == stem) return int(i);
  return -1;
}

}  // namespace

std::vector<Q3FigureRun> q3_figure_runs(std::span<const std::string> names) {
  std::vector<Q3FigureRun> runs;
  for (size_t i = 0; i < names.size(); ++i) {
    std::string stem = stem_of(names[i]);
    if (!runs.empty() && runs.back().stem == stem) {
      ++runs.back().count;
      continue;
    }
    runs.push_back({int(i), 1, std::move(stem), models::frame_kind(names[i])});
  }
  return runs;
}

Q3WornPose q3_worn_pose(std::span<const Q3FigureRun> runs, int32_t legs_anim, int32_t torso_anim,
                        Q3WornClock& clock, int32_t now_ms) {
  if (runs.empty()) return {};
  const int32_t legs = legs_anim & ~gc::kQ3AnimToggle, torso = torso_anim & ~gc::kQ3AnimToggle;
  const bool axe = torso == gc::kQ3TorsoAttack2 || torso == gc::kQ3TorsoStand2;
  int run = -1;
  int32_t driver = legs_anim;
  bool loops = false, dead = false;
  if (legs >= gc::kQ3AnimDeath1 && legs <= gc::kQ3AnimDead3) {
    const int nth = (legs - gc::kQ3AnimDeath1) / 2;
    dead = (legs - gc::kQ3AnimDeath1) % 2 == 1;
    run = pick(runs, FrameKind::death, axe, nth);
    // A death and the lying still after it are one run: the clock goes on from the death's start.
    driver = gc::kQ3AnimDeath1 + nth * 2;
  } else if (torso == gc::kQ3TorsoAttack || torso == gc::kQ3TorsoAttack2) {
    run = pick(runs, FrameKind::attack, axe, 0);
    driver = torso_anim;
  } else if (legs == gc::kQ3LegsJump || legs == gc::kQ3LegsJumpBack) {
    run = pick(runs, FrameKind::jump, axe, 0);
  }
  if (run < 0) {
    const bool crouched = legs == gc::kQ3LegsIdleCrouched || legs == gc::kQ3LegsWalkCrouched ||
                          legs == gc::kQ3LegsBackCrouched;
    const bool moving = legs == gc::kQ3LegsWalkCrouched || legs == gc::kQ3LegsBackCrouched ||
                        legs == gc::kQ3LegsWalk || legs == gc::kQ3LegsRun ||
                        legs == gc::kQ3LegsBack || legs == gc::kQ3LegsBackWalk ||
                        legs == gc::kQ3LegsSwim || legs == gc::kQ3LegsJump ||
                        legs == gc::kQ3LegsJumpBack;
    if (crouched) run = named(runs, moving ? "crwalk" : "crstnd");
    if (run < 0) run = pick(runs, moving ? FrameKind::run : FrameKind::stand, axe, 0);
    if (run < 0) run = pick(runs, FrameKind::stand, axe, 0);
    loops = true;
    driver = -1;  // a loop goes on through its legs' restarts
  }
  if (run < 0) return {};
  if (run != clock.run || driver != clock.driver) {
    // Another run, or its clip started again: it starts at its first frame.
    clock.run = run;
    clock.driver = driver;
    clock.start_ms = now_ms;
  }
  const Q3FigureRun& r = runs[size_t(run)];
  const int32_t elapsed = std::max(0, now_ms - clock.start_ms);
  const int32_t step = elapsed * kFramesPerSecond / 1000;
  const float part = float(elapsed * kFramesPerSecond % 1000) / 1000.0f;
  if (loops) {
    const int a = int(step % r.count), b = int((step + 1) % r.count);
    return {r.first + a, r.first + b, 1.0f - part};
  }
  if (dead || step + 1 >= r.count) {
    const int last = r.first + r.count - 1;
    return {last, last, 0};
  }
  return {r.first + int(step), r.first + int(step) + 1, 1.0f - part};
}

std::vector<Q3WornFigure> q3_read_worn_figures(const ThingsRead& r) {
  std::vector<Q3WornFigure> out;
  for (const profiles::RemixFigure& row : profiles::kRemixFigures) {
    if (row.played != "q3") continue;
    const std::string folder(row.folder);
    const std::string file =
        !row.file.empty() ? std::string(row.file) : "players/" + folder + "/tris.md2";
    Q3WornFigure f;
    f.folder = folder;
    const std::string dir = "players/" + folder + "/";
    const std::string skin = row.skin.empty()      ? std::string()
                             : file.ends_with('/') ? std::string(row.skin)
                                                   : dir + std::string(row.skin) + ".pcx";
    if (!q3_read_any_thing(r, file, f.body, 0, skin) || f.body.model.levels.empty()) continue;
    std::vector<std::string> names;
    for (const auto& frame : f.body.model.levels[0].frames) names.push_back(frame.name);
    f.runs = q3_figure_runs(names);
    // A figure kept in its own folder holds its weapon beside it, frame for frame.
    if (row.file.empty())
      f.has_weapon = q3_read_any_thing(r, dir + "weapon.md2", f.weapon, 0, dir + "weapon.pcx");
    out.push_back(std::move(f));
  }
  return out;
}

const Q3WornFigure* q3_worn_figure(const std::vector<Q3WornFigure>& figures,
                                   std::string_view folder) {
  if (folder.empty()) return nullptr;
  for (const Q3WornFigure& f : figures)
    if (f.folder == folder) return &f;
  return nullptr;
}

}  // namespace shooters_edge::client
