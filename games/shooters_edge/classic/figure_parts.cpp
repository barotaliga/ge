// A figure of three parts baked into one model of whole-body runs (figure_parts.hpp).
//
// ge:summary Bakes a third-family figure's legs, torso and head into one model's runs
// ge:keywords figure_parts bake runs tag_torso tag_head joined-figure
// ge:skill classic morph
// ge:test tests/classic_held_parts_test.cpp
#include "shooters_edge/classic/figure_parts.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "morph/tags.hpp"
#include "shooters_edge/classic/held_parts.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"
#endif

namespace ge::classic {
#if SE_BUILT_Q3
namespace {

namespace mo = ge::morph;

// A run baked: its name, the legs' clip and the torso's, and which drives its length.
struct Run {
  const char* name;
  int32_t legs, torso;
  bool torso_drives;
};

constexpr Run kRuns[] = {
    {"stand", kQ3LegsIdle, kQ3TorsoStand, false},
    {"run", kQ3LegsRun, kQ3TorsoStand, false},
    {"attack", kQ3LegsIdle, kQ3TorsoAttack, true},
    {"jump", kQ3LegsJump, kQ3TorsoStand, false},
    {"deatha", kQ3AnimDeath1, kQ3AnimDeath1, false},
    {"deathb", kQ3AnimDeath2, kQ3AnimDeath2, false},
    {"deathc", kQ3AnimDeath3, kQ3AnimDeath3, false},
};

// The part's frame `k` steps into `clip` (round it, backwards where it plays so).
int clip_frame(const Q3Clip& clip, int k) {
  if (clip.count <= 0) return clip.first;
  const int step = k % clip.count;
  return clip.first + (clip.backwards ? clip.count - 1 - step : step);
}

}  // namespace

bool figure_parts(const content::SearchPath& files, std::string_view model,
                  content::OpenedModel& out, std::string& error, const bsp::MaterialBook* book) {
  out = {};
  error.clear();
  content::Q3FigureAsk ask;
  ask.model = std::string(model);
  content::Q3FigureFiles fig;
  if (!content::open_q3_figure(files, ask, fig, error)) return false;
  if (fig.legs.levels.empty() || fig.torso.levels.empty() || fig.head.levels.empty()) {
    error = "the figure " + ask.model + " lacks a part";
    return false;
  }
  const mo::Model& legs = fig.legs.levels[0];
  const mo::Model& torso = fig.torso.levels[0];
  const mo::Model& head = fig.head.levels[0];
  JoinedPart lp{&legs, &fig.legs_skin, {}, {}};
  JoinedPart tp{&torso, &fig.torso_skin, {}, {}};
  JoinedPart hp{&head, &fig.head_skin, {}, {}};
  std::vector<std::string> names;
  for (const Run& r : kRuns) {
    const Q3Clip& lc = fig.table.clips[size_t(r.legs)];
    const Q3Clip& tc = fig.table.clips[size_t(r.torso)];
    const int whole = std::max(1, r.torso_drives ? tc.count : lc.count);
    const int n = std::min(whole, kMostRunFrames);
    for (int k = 0; k < n; ++k) {
      const int at = k * whole / n;  // a longer clip sampled evenly
      const int lf = clip_frame(lc, r.torso_drives ? k : at);
      const int tf = clip_frame(tc, r.torso_drives ? at : k);
      mo::TagPose on_legs, on_torso;
      if (!mo::tag_between(legs, "tag_torso", lf, lf, 1, &on_legs) ||
          !mo::tag_between(torso, "tag_head", tf, tf, 1, &on_torso)) {
        error = "the figure " + ask.model + " lacks its tags";
        return false;
      }
      const mo::TagPose torso_at = mo::hung_on(mo::TagPose{}, on_legs);
      lp.frames.push_back(lf);
      lp.places.push_back(mo::TagPose{});
      tp.frames.push_back(tf);
      tp.places.push_back(torso_at);
      hp.frames.push_back(0);
      hp.places.push_back(mo::hung_on(torso_at, on_torso));
      names.push_back(std::string(r.name) + std::to_string(k + 1));
    }
  }
  const JoinedPart parts[] = {lp, tp, hp};
  if (!join_parts(files, parts, names, out, error, book)) {
    if (error.empty()) error = "the figure " + ask.model + " has no surfaces";
    return false;
  }
  return true;
}

#else

// A build without Quake III Arena holds no third-family figure to bake.
bool figure_parts(const content::SearchPath&, std::string_view, content::OpenedModel& out,
                  std::string& error, const bsp::MaterialBook*) {
  out = {};
  error.clear();
  return false;
}

#endif

}  // namespace ge::classic
