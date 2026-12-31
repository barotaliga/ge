// Another game's figure posed off this game's player (rtcw_worn_figure.hpp).
//
// ge:summary Worn figures: runs cut, the run that suits picked, eased and placed; three-part ones
// ge:keywords rtcw classic-remix worn-figure frame-run stance ease one-piece tag_weapon
// ge:skill render classic
// ge:test tests/rtcw_worn_figure_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_worn_figure.hpp"

#include <algorithm>
#include <cctype>

#include "morph/tags.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace mo = ge::morph;
using Kind = models::FrameKind;

constexpr int32_t kBeatMs = 100;  // a frame of a figure of one piece
constexpr int32_t kFiresMs = 500, kFlinchMs = 400, kForgottenMs = 1000;
constexpr int32_t kLiesStill = 0x2, kCrouches = 0x20, kFiring = 0x100;

constexpr uint32_t bit(gc::RtcwMovetype way) { return 1U << static_cast<uint32_t>(way); }
constexpr uint32_t kStill = bit(gc::kRtcwMoveIdle) | bit(gc::kRtcwMoveIdleCrouched) |
                            bit(gc::kRtcwMoveTurnLeft) | bit(gc::kRtcwMoveTurnRight);
constexpr uint32_t kBack = bit(gc::kRtcwMoveWalkBack) | bit(gc::kRtcwMoveWalkCrouchedBack) |
                           bit(gc::kRtcwMoveRunBack) | bit(gc::kRtcwMoveSwimBack);
constexpr uint32_t kSwim = bit(gc::kRtcwMoveSwim) | bit(gc::kRtcwMoveSwimBack);
constexpr uint32_t kWalk = bit(gc::kRtcwMoveWalk) | bit(gc::kRtcwMoveWalkBack);

std::string low(std::string_view text) {
  std::string out(text);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

// "run3" is of "run"; of three digits the first tells which: "pain203" is of "pain2".
std::string stem(std::string_view name) {
  constexpr std::string_view kDigits = "0123456789";
  const size_t last = name.find_last_not_of(kDigits);
  const size_t letters = last == std::string_view::npos ? 0 : last + 1;
  constexpr size_t kNumbered = 3;
  return low(name.substr(0, letters + (name.size() - letters >= kNumbered ? 1 : 0)));
}

bool goes_round(Kind kind) { return kind == Kind::stand || kind == Kind::run; }

// The run that suits best: of the kind, then of the posture, then of the stance.
int32_t suits(const std::vector<RtcwWornRun>& runs, Kind kind, bool crouched,
              std::string_view stance, int32_t variant) {
  const bool blade = stance == "ax";
  const auto fits = [&](const RtcwWornRun& run, int strict) {
    if (run.kind != kind) return false;
    if (strict > 1 && kind == Kind::attack && !run.stem.starts_with(stance)) return false;
    if (strict > 0 && run.stem.starts_with("ax") != blade) return false;
    return run.crouched == crouched;
  };
  for (int strict = 2; strict >= 0; --strict) {
    std::vector<int32_t> found;
    for (size_t i = 0; i < runs.size(); ++i)
      if (fits(runs[i], strict)) found.push_back(static_cast<int32_t>(i));
    if (!found.empty()) return found[static_cast<size_t>(std::max(variant, 0)) % found.size()];
  }
  return crouched ? suits(runs, kind, false, stance, variant) : -1;
}

// The frame `beat` beats into `run`, round again or held at its last.
int32_t frame_at(const RtcwWornRun& run, int32_t beat, bool round) {
  return run.first + (round ? beat % run.count : std::min(beat, run.count - 1));
}

mo::FramePair ease(const std::vector<RtcwWornRun>& runs, const RtcwWornAsk& ask, bool fresh,
                   RtcwWornClock& clock) {
  const RtcwWornDoing& d = ask.does;
  const Kind wanted = d.acts != Kind::none ? d.acts : d.feet;
  int32_t pick = suits(runs, wanted, d.crouched, ask.stance, clock.fall);
  Kind kind = wanted;
  for (const Kind next : {Kind::run, Kind::stand}) {
    if (pick >= 0) break;
    kind = next;
    if (next == Kind::run && wanted != Kind::jump) continue;
    pick = suits(runs, next, d.crouched, ask.stance, 0);
  }
  if (pick < 0) return {};
  const RtcwWornRun& run = runs[static_cast<size_t>(pick)];
  if (fresh || pick != clock.run) {
    clock.left = fresh ? run.first : clock.at;
    clock.run = pick;
    clock.from_ms = ask.now_ms;
    if (fresh && d.acts == Kind::death) clock.from_ms -= (run.count + 1) * kBeatMs;
  }
  const int32_t since = std::max(ask.now_ms - clock.from_ms, 0);
  const int32_t beat = since / kBeatMs;
  const bool round = goes_round(kind) || kind == Kind::attack;
  mo::FramePair pair;
  pair.from = beat == 0 ? clock.left : frame_at(run, beat - 1, round);
  pair.to = frame_at(run, beat, round);
  pair.part = static_cast<float>(since % kBeatMs) / static_cast<float>(kBeatMs);
  clock.at = pair.to;
  return pair;
}

// Where a man of one piece stands: turned as the player looks along the ground, and larger.
mo::TagPose stands(const gc::RtcwFigureTold& told) {
  const float level[3] = {0, told.angles[1], 0};
  mo::TagPose at;
  at.axis = g3::figure_axes(level);
  for (auto& way : at.axis)
    for (float& c : way) c *= kRtcwWornScale;
  at.origin[2] = g3::kFigureFootDrop * (kRtcwWornScale - 1);
  return at;
}

void pose_whole(const RtcwWornFigure& f, const RtcwWornAsk& ask, bool fresh, RtcwWornClock& clock,
                gc::RtcwPosedFigure* out) {
  const mo::TagPose at = stands(*ask.told);
  const mo::FramePair frames = ease(f.runs, ask, fresh, clock);
  gc::add_rtcw_model(f.body, frames, at, "body", out, &f.dress[static_cast<size_t>(ask.side)]);
  out->feet = gc::rtcw_feet_in(f.feet, f.body, frames, at);
  if (!f.weapon.levels.empty()) {
    const auto last = static_cast<int32_t>(f.weapon.levels[0].frames.size()) - 1;
    const mo::FramePair with{std::min(frames.from, last), std::min(frames.to, last), frames.part};
    gc::add_rtcw_model(f.weapon, with, at, "weapon", out);
  }
  constexpr float kAhead = 26, kUp = 8;  // where his shots leave him
  out->has_muzzle = ask.pose->weapon != nullptr;
  for (size_t i = 0; i < 3; ++i)
    out->muzzle[i] = at.origin[i] + kAhead * at.axis[0][i] + kUp * at.axis[2][i];
}

#if SE_BUILT_Q3
int32_t legs_clip(const RtcwWornDoing& d) {
  if (d.feet == Kind::jump) return d.backwards ? gc::kQ3LegsJumpBack : gc::kQ3LegsJump;
  if (d.feet != Kind::run) return d.crouched ? gc::kQ3LegsIdleCrouched : gc::kQ3LegsIdle;
  if (d.swims) return gc::kQ3LegsSwim;
  if (d.crouched) return d.backwards ? gc::kQ3LegsBackCrouched : gc::kQ3LegsWalkCrouched;
  if (d.walks) return d.backwards ? gc::kQ3LegsBackWalk : gc::kQ3LegsWalk;
  return d.backwards ? gc::kQ3LegsBack : gc::kQ3LegsRun;
}

void pose_parts(const RtcwWornFigure& f, const RtcwWornAsk& ask, bool fresh, RtcwWornClock& clock,
                gc::RtcwPosedFigure* out) {
  constexpr std::array<std::array<int32_t, 2>, 3> kFalls{{{gc::kQ3AnimDeath1, gc::kQ3AnimDead1},
                                                          {gc::kQ3AnimDeath2, gc::kQ3AnimDead2},
                                                          {gc::kQ3AnimDeath3, gc::kQ3AnimDead3}}};
  const bool blade = ask.stance == "ax";
  int32_t legs = legs_clip(ask.does), torso = blade ? gc::kQ3TorsoStand2 : gc::kQ3TorsoStand;
  if (ask.does.acts == Kind::death) {
    if (fresh) clock.lay = true;
    legs = torso = kFalls[static_cast<size_t>(clock.fall) % kFalls.size()][clock.lay ? 1 : 0];
  } else {
    clock.lay = false;
    if (ask.shot_ms != clock.shot_ms) clock.again = !clock.again, clock.shot_ms = ask.shot_ms;
    const int32_t swing = blade ? gc::kQ3TorsoAttack2 : gc::kQ3TorsoAttack;
    const gc::Q3Clip& clip = f.table.clips[static_cast<size_t>(swing)];
    if (ask.shot_ms >= 0 && ask.now_ms - ask.shot_ms < clip.count * clip.frame_ms)
      torso = swing | (clock.again ? gc::kQ3AnimToggle : 0);
  }
  if (fresh) {
    gc::q3_reset_part(f.table, clock.legs, legs, ask.now_ms);
    gc::q3_reset_part(f.table, clock.torso, torso, ask.now_ms);
  }
  gc::q3_run_part(f.table, clock.legs, legs, ask.now_ms, 1);
  gc::q3_run_part(f.table, clock.torso, torso, ask.now_ms, 1);

  g3::FigurePose pose;
  pose.legs = ask.pose->legs_axes, pose.torso = ask.pose->torso_axes;
  pose.head = ask.pose->head_axes;
  pose.legs_frame = clock.legs.frame, pose.legs_before = clock.legs.before;
  pose.legs_back = clock.legs.back;
  pose.torso_frame = clock.torso.frame, pose.torso_before = clock.torso.before;
  pose.torso_back = clock.torso.back;
  const g3::FigurePlaces at =
      g3::place_figure(pose, f.legs.levels[0], f.torso.levels[0], {}, kRtcwWornScale);
  const auto pair = [](const g3::PartClock& part) {
    return mo::FramePair{part.before, part.frame, 1.0f - part.back};
  };
  const RtcwWornFigure::Dress& dress = f.dressed[static_cast<size_t>(ask.side)];
  gc::add_rtcw_model(f.legs, pair(clock.legs), at.legs, "legs", out, &dress.legs);
  out->feet = gc::rtcw_feet_in(f.feet, f.legs, pair(clock.legs), at.legs);
  gc::add_rtcw_model(f.torso, pair(clock.torso), at.torso, "torso", out, &dress.torso);
  gc::add_rtcw_model(f.head, {}, at.head, "head", out, &dress.head);

  mo::TagPose tag;
  const mo::FramePair arms = pair(clock.torso);
  if (!mo::tag_between(f.torso.levels[0], "tag_weapon", arms.from, arms.to, arms.part, &tag))
    return;
  mo::TagPose hand = mo::hung_on(at.torso, tag);
  for (auto& way : hand.axis)
    for (float& c : way) c *= ask.gun_scale / kRtcwWornScale;
  gc::add_rtcw_held(*ask.pose, hand, out);
}
#endif

}  // namespace

std::vector<RtcwWornRun> rtcw_worn_runs(std::span<const std::string> names) {
  std::vector<RtcwWornRun> out;
  for (size_t i = 0; i < names.size(); ++i) {
    std::string of = stem(names[i]);
    if (out.empty() || out.back().stem != of) {
      const bool crouched = of.starts_with("cr");
      out.push_back({.first = static_cast<int32_t>(i),
                     .stem = of,
                     .kind = models::frame_kind(crouched ? of.substr(2) : of),
                     .crouched = crouched});
    }
    ++out.back().count;
  }
  return out;
}

RtcwWornDoing rtcw_worn_doing(const gc::RtcwFigureTold& told, const gc::RtcwFigureMotion& motion,
                              const gc::RtcwClip* legs, int32_t now_ms) {
  constexpr float kCreeps = 40;
  RtcwWornDoing d;
  const uint32_t ways = legs != nullptr ? legs->movetypes : 0;
  const bool moves = ways != 0 ? (ways & kStill) == 0 : motion.speed > kCreeps;
  d.feet = moves ? Kind::run : Kind::stand;
  if (legs != nullptr && legs->name.find("jump") != std::string::npos) d.feet = Kind::jump;
  d.crouched = (told.flags & kCrouches) != 0;
  d.backwards = (ways & kBack) != 0 && (ways & ~kBack) == 0;
  d.swims = (ways & kSwim) != 0 && (ways & ~kSwim) == 0;
  d.walks = (ways & kWalk) != 0 && (ways & ~kWalk) == 0;
  const auto within = [now_ms](int32_t since, int32_t span) {
    return since >= 0 && now_ms - since < span;
  };
  if (told.dead) {
    d.acts = Kind::death;
    d.variant = told.legs_anim & (gc::kRtcwAnimToggle - 1);
  } else if ((told.flags & kFiring) != 0 || within(motion.shot_ms, kFiresMs)) {
    d.acts = Kind::attack;
  } else if (within(motion.hurt_ms, kFlinchMs)) {
    d.acts = Kind::pain;
  }
  return d;
}

std::string_view rtcw_worn_stance(std::string_view weapon) {
  struct Row {
    std::string_view word, stance;
  };
  // The first word found tells.
  static constexpr auto kRows = std::to_array<Row>({
      {"axe", "ax"},          {"gauntlet", "ax"},       {"knife", "ax"},
      {"nailgun", "nail"},    {"machinegun", "nail"},   {"chaingun", "nail"},
      {"plasma", "nail"},     {"hyperblaster", "nail"}, {"mp40", "nail"},
      {"thompson", "nail"},   {"sten", "nail"},         {"venom", "nail"},
      {"fg42", "nail"},       {"launcher", "rock"},     {"panzerfaust", "rock"},
      {"grenade", "rock"},    {"dynamite", "rock"},     {"bfg", "rock"},
      {"lightning", "light"}, {"flame", "light"},       {"tesla", "light"},
  });
  const std::string name = low(weapon);
  for (const Row& row : kRows)
    if (name.find(row.word) != std::string::npos) return row.stance;
  return "shot";
}

int32_t rtcw_worn_side(std::string_view look) {
  if (look.starts_with("multi_axis/")) return 1;
  return look.starts_with("multi/") ? 2 : 0;
}

void pose_rtcw_worn(const RtcwWornFigure& figure, const RtcwWornAsk& ask, RtcwWornClock& clock,
                    gc::RtcwPosedFigure* out) {
  *out = {};
  const bool fresh = clock.seen_ms < 0 || ask.now_ms < clock.seen_ms ||
                     ask.now_ms - clock.seen_ms > kForgottenMs ||
                     (ask.does.acts == Kind::death && (ask.told->flags & kLiesStill) != 0);
  clock.seen_ms = ask.now_ms;
  // A body falls one way, whatever clip this game goes on to play on it.
  if (ask.does.acts != Kind::death)
    clock.fall = -1;
  else if (clock.fall < 0)
    clock.fall = ask.does.variant;
  if (!figure.runs.empty()) return pose_whole(figure, ask, fresh, clock, out);
#if SE_BUILT_Q3
  if (!figure.legs.levels.empty() && !figure.torso.levels.empty())
    pose_parts(figure, ask, fresh, clock, out);
#endif
}

}  // namespace shooters_edge::client
