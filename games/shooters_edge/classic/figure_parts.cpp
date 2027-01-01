// A figure of three parts baked into one model of whole-body runs (figure_parts.hpp).
//
// ge:summary Bakes a third-family figure's legs, torso and head into one model's runs
// ge:keywords figure_parts bake runs tag_torso tag_head joined-figure
// ge:skill classic morph
// ge:test tests/classic_held_parts_test.cpp
#include "shooters_edge/classic/figure_parts.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <span>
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

// A run baked: its name, the legs' clip and the torso's, and which drives its length. The first
// `kWindowRuns` are all a window's frame map asks for; a film plays the others too.
struct Run {
  const char* name;
  int32_t legs, torso;
  bool torso_drives;
  bool torso_ends = false;  // the torso stays on its clip's last frame
};

constexpr Run kRuns[] = {
    {"stand", kQ3LegsIdle, kQ3TorsoStand, false},
    {"run", kQ3LegsRun, kQ3TorsoStand, false},
    {"attack", kQ3LegsIdle, kQ3TorsoAttack, true},
    {"jump", kQ3LegsJump, kQ3TorsoStand, false},
    {"deatha", kQ3AnimDeath1, kQ3AnimDeath1, false},
    {"deathb", kQ3AnimDeath2, kQ3AnimDeath2, false},
    {"deathc", kQ3AnimDeath3, kQ3AnimDeath3, false},
    {"walk", kQ3LegsWalk, kQ3TorsoStand, false},
    {"back", kQ3LegsBack, kQ3TorsoStand, false},
    {"crouch", kQ3LegsIdleCrouched, kQ3TorsoStand, false},
    {"crwalk", kQ3LegsWalkCrouched, kQ3TorsoStand, false},
    {"swim", kQ3LegsSwim, kQ3TorsoStand, false},
    {"land", kQ3LegsLand, kQ3TorsoStand, false},
    {"gesture", kQ3LegsIdle, kQ3TorsoGesture, true},
    {"swing", kQ3LegsIdle, kQ3TorsoAttack2, true},
    // With nothing in his hands ("empty" and the run it stands for): they hang where he lets go.
    {"emptystand", kQ3LegsIdle, kQ3TorsoDrop, false, true},
    {"emptywalk", kQ3LegsWalk, kQ3TorsoDrop, false, true},
    {"emptyrun", kQ3LegsRun, kQ3TorsoDrop, false, true},
};
constexpr size_t kWindowRuns = 7;

int whole_of(const Run& r, const Q3AnimTable& table) {
  return std::max(1, table.clips[size_t(r.torso_drives ? r.torso : r.legs)].count);
}

// The part's frame `k` steps into `clip` (round it, backwards where it plays so).
int clip_frame(const Q3Clip& clip, int k) {
  if (clip.count <= 0) return clip.first;
  const int step = k % clip.count;
  return clip.first + (clip.backwards ? clip.count - 1 - step : step);
}

}  // namespace

std::vector<FilmRun> figure_runs(const Q3AnimTable& table) {
  std::vector<FilmRun> out;
  int first = 0;
  for (const Run& r : kRuns) {
    const Q3Clip& led = table.clips[size_t(r.torso_drives ? r.torso : r.legs)];
    const int whole = whole_of(r, table), n = std::min(whole, kMostFilmFrames);
    out.push_back({.name = r.name,
                   .first = first,
                   .count = n,
                   .seconds = std::max(0.05, whole * led.frame_ms / 1000.0),
                   .loops = led.repeat > 0});
    first += n;
  }
  return out;
}

bool figure_parts(const content::SearchPath& files, std::string_view model,
                  content::OpenedModel& out, std::string& error, const bsp::MaterialBook* book) {
  return figure_parts(files, FigureBake{.model = std::string(model)}, out, error, book);
}

bool figure_parts(const content::SearchPath& files, const FigureBake& bake,
                  content::OpenedModel& out, std::string& error, const bsp::MaterialBook* book) {
  out = {};
  error.clear();
  content::Q3FigureAsk ask;
  ask.model = bake.model;
  if (!bake.skin.empty()) ask.skin = ask.head_skin = bake.skin;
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
  // What it holds hangs on its hands; a weapon the files lack is not held.
  content::OpenedModel held;
  std::string why;
  const bool holds = !bake.weapon.empty() && content::open_model(files, bake.weapon, held, why) &&
                     held.form == content::ModelForm::morph;
  JoinedPart wp{&held.morph, nullptr, {0}, {}};
  std::vector<std::string> names;
  for (const Run& r : std::span(kRuns).first(bake.film ? std::size(kRuns) : kWindowRuns)) {
    const Q3Clip& lc = fig.table.clips[size_t(r.legs)];
    const Q3Clip& tc = fig.table.clips[size_t(r.torso)];
    const int whole = whole_of(r, fig.table);
    const int n = std::min(whole, bake.film ? kMostFilmFrames : kMostRunFrames);
    for (int k = 0; k < n; ++k) {
      const int at = k * whole / n;  // a longer clip sampled evenly
      const int lf = clip_frame(lc, r.torso_drives ? k : at);
      const int tf = clip_frame(tc, r.torso_ends ? tc.count - 1 : r.torso_drives ? at : k);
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
      mo::TagPose in_hand;
      if (holds && !mo::tag_between(torso, "tag_weapon", tf, tf, 1, &in_hand)) {
        error = "the figure " + ask.model + " has no hand";
        return false;
      }
      wp.places.push_back(mo::hung_on(torso_at, in_hand));
      names.push_back(std::string(r.name) + std::to_string(k + 1));
    }
  }
  const JoinedPart parts[] = {lp, tp, hp, wp};
  if (!join_parts(files, std::span(parts).first(holds ? 4 : 3), names, out, error, book)) {
    if (error.empty()) error = "the figure " + ask.model + " has no surfaces";
    return false;
  }
  return true;
}

#else

// A build without Quake III Arena holds no third-family figure to bake.
bool figure_parts(const content::SearchPath&, const FigureBake&, content::OpenedModel& out,
                  std::string& error, const bsp::MaterialBook*) {
  out = {};
  error.clear();
  return false;
}
bool figure_parts(const content::SearchPath&, std::string_view, content::OpenedModel& out,
                  std::string& error, const bsp::MaterialBook*) {
  out = {};
  error.clear();
  return false;
}

#endif

}  // namespace ge::classic
