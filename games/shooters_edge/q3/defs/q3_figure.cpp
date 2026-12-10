// The figure's table reader, its parts' clocks, the swing and the pose (q3_figure.hpp).
//
// ge:summary Reads a figure's animation table and runs its clocks, swings and pose
// ge:keywords q3 q3-figure animation-table read_q3_anim_table q3_run_part q3_swing q3_pose_figure
// ge:keywords q3_place_figure clip backlerp lean pain-twitch
// ge:skill classic morph
// ge:test tests/classic_q3_figure_test.cpp
#include "shooters_edge/q3/defs/q3_figure.hpp"

#include <cmath>
#include <cstdlib>
#include <iterator>

#include "brush/material_lex.hpp"
#include "morph/tags.hpp"
#include "shooter/vec.hpp"

namespace ge::classic {

namespace {

using Words = brush::material_lex::Cursor;

constexpr size_t kLongestTable = 19999;  // a table this long or longer is refused

bool same_word(std::string_view word, std::string_view lower) {
  if (word.size() != lower.size()) return false;
  for (size_t i = 0; i < word.size(); ++i) {
    const char c = word[i] >= 'A' && word[i] <= 'Z' ? char(word[i] + 32) : word[i];
    if (c != lower[i]) return false;
  }
  return true;
}

// A word's leading number, as C reads one; none is 0.
double real_of(std::string_view word) {
  const std::string z(word);
  return std::strtod(z.c_str(), nullptr);
}
int32_t whole_of(std::string_view word) {
  const std::string z(word);
  return static_cast<int32_t>(std::strtol(z.c_str(), nullptr, 10));
}

// A frame's time from frames a second (none: one a second), cut to whole milliseconds.
int32_t frame_time(std::string_view rate) {
  auto each_second = float(real_of(rate));
  if (each_second == 0) each_second = 1;
  const float ms = 1000 / each_second;
  return ms > -2.0e9f && ms < 2.0e9f ? int32_t(ms) : 0;
}

// The settings a table may open with.
struct Setting {
  std::string_view word;
  void (*read)(Words& words, Q3AnimTable& table);
};
constexpr Setting kSettings[] = {
    {"footsteps",
     [](Words& words, Q3AnimTable& table) {
       struct Kind {
         std::string_view word;
         Q3Footsteps steps;
       };
       static constexpr Kind kKinds[] = {
           {"default", Q3Footsteps::normal}, {"normal", Q3Footsteps::normal},
           {"boot", Q3Footsteps::boot},      {"flesh", Q3Footsteps::flesh},
           {"mech", Q3Footsteps::mech},      {"energy", Q3Footsteps::energy}};
       const std::string_view named = words.word();
       for (const Kind& kind : kKinds) {
         if (same_word(named, kind.word)) table.footsteps = kind.steps;
       }
     }},
    {"headoffset",
     [](Words& words, Q3AnimTable& table) {
       for (float& part : table.head_offset) part = float(real_of(words.word()));
     }},
    {"sex",
     [](Words& words, Q3AnimTable& table) {
       const std::string_view named = words.word();
       const char first = named.empty() ? '\0' : char(named[0] | 0x20);
       table.voice = first == 'f'   ? Q3Voice::female
                     : first == 'n' ? Q3Voice::neuter
                                    : Q3Voice::male;
     }},
    {"fixedlegs", [](Words&, Q3AnimTable& table) { table.fixed_legs = true; }},
    {"fixedtorso", [](Words&, Q3AnimTable& table) { table.fixed_torso = true; }},
};

bool refused(std::string* why, std::string_view what) {
  if (why != nullptr) *why = std::string("the animation table ") + std::string(what);
  return false;
}

// Whole turns taken off `a - b` until it is within half a turn either way.
float apart(float a, float b) {
  float d = a - b;
  if (!(std::fabs(d) < 3.6e6f)) return 0;
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return d;
}

// An angle brought into one turn on the 65536 steps a view's angle is sent in.
float on_steps(float degrees) {
  const int steps = int(double(degrees) * (65536 / 360.0)) & 65535;
  return float((360.0 / 65536) * steps);
}

Q3Axes axes_of(const float angles[3]) {
  const shooter::ViewAxes v = shooter::angle_vectors({angles[0], angles[1], angles[2]});
  return {{{v.forward.x, v.forward.y, v.forward.z},
           {0.0f - v.right.x, 0.0f - v.right.y, 0.0f - v.right.z},
           {v.up.x, v.up.y, v.up.z}}};
}

// Moves the part on to its next frame; false when its clip has no frame time.
bool next_frame(const Q3Clip& clip, Q3PartClock& part, int32_t now_ms, float speed) {
  part.before = part.frame;
  part.before_at = part.frame_at;
  if (clip.frame_ms == 0) return false;
  part.frame_at = now_ms < part.clip_from ? part.clip_from : part.before_at + clip.frame_ms;
  const int32_t steps = (part.frame_at - part.clip_from) / clip.frame_ms;
  bool held = false;
  part.frame = q3_clip_frame(clip, int32_t(float(steps) * speed), &held);
  // A clip that holds its last frame, and one the clock has run past, may change at once.
  if (held || now_ms > part.frame_at) part.frame_at = now_ms;
  return true;
}

}  // namespace

bool read_q3_anim_table(std::string_view text, Q3AnimTable* out, std::string* why) {
  *out = Q3AnimTable{};
  text = text.substr(0, text.find('\0'));
  if (text.empty()) return refused(why, "is empty");
  if (text.size() >= kLongestTable) return refused(why, "is 19999 characters or longer");
  Words words(text, 0);
  for (;;) {
    const std::string_view word = words.word();
    if (word.empty()) {
      if (words.at_end()) return refused(why, "lists no clip: no word of it begins with a digit");
      continue;
    }
    if (word[0] >= '0' && word[0] <= '9') {
      words = Words(text, words.word_at());
      break;
    }
    for (const Setting& setting : kSettings) {
      if (same_word(word, setting.word)) setting.read(words, *out);
    }
  }

  int32_t torso_only = 0;  // the frames the torso alone has before the legs' own in the file
  for (int32_t a = 0; a < kQ3AnimFileCount; ++a) {
    std::string_view row[4];
    int got = 0;
    for (; got < 4; ++got) {
      row[got] = words.word();
      if (row[got].empty()) break;
    }
    const bool team_gesture = a >= kQ3TorsoGetFlag;
    if (got == 0 && team_gesture) {
      out->clips[size_t(a)] = out->clips[kQ3TorsoGesture];
      out->clips[size_t(a)].backwards = false;
      continue;
    }
    if (got < 4) {
      return refused(why, "ends at clip " + std::to_string(a) + " of " +
                              std::to_string(int(kQ3AnimFileCount)) +
                              ": each is four numbers (first frame, frames, repeat, rate)");
    }
    Q3Clip& clip = out->clips[size_t(a)];
    clip.first = whole_of(row[0]);
    if (a == kQ3LegsWalkCrouched) torso_only = clip.first - out->clips[kQ3TorsoGesture].first;
    if (a >= kQ3LegsWalkCrouched && !team_gesture) clip.first -= torso_only;
    const int32_t count = whole_of(row[1]);
    clip.backwards = count < 0;
    clip.count = clip.backwards ? -count : count;
    clip.repeat = whole_of(row[2]);
    clip.frame_ms = clip.lead_ms = frame_time(row[3]);
  }

  const auto reversed = [&](Q3Anim of) {
    Q3Clip clip = out->clips[of];
    clip.backwards = true;
    return clip;
  };
  out->clips[kQ3LegsBackCrouched] = reversed(kQ3LegsWalkCrouched);
  out->clips[kQ3LegsBackWalk] = reversed(kQ3LegsWalk);
  out->clips[kQ3FlagRun] = {0, 16, 16, 1000 / 15, 1000 / 15, false};
  out->clips[kQ3FlagStand] = {16, 5, 0, 1000 / 20, 1000 / 20, false};
  out->clips[kQ3FlagStandToRun] = {16, 5, 1, 1000 / 15, 1000 / 15, true};
  return true;
}

int32_t q3_clip_frame(const Q3Clip& clip, int32_t step, bool* held) {
  *held = false;
  if (step >= clip.count) {
    if (clip.repeat != 0) {
      step = clip.count - clip.repeat + (step - clip.count) % clip.repeat;
    } else {
      step = clip.count - 1;
      *held = true;
    }
  }
  return clip.backwards ? clip.first + clip.count - 1 - step : clip.first + step;
}

void q3_reset_part(const Q3AnimTable& table, Q3PartClock& part, int32_t anim, int32_t now_ms) {
  const int32_t which = anim & ~kQ3AnimToggle;
  if (which < 0 || which >= kQ3AnimCount) return;
  const Q3Clip& clip = table.clips[size_t(which)];
  part.playing = anim;
  part.frame_at = part.before_at = now_ms;
  part.clip_from = now_ms + clip.lead_ms;
  part.frame = part.before = clip.first;
}

void q3_run_part(const Q3AnimTable& table, Q3PartClock& part, int32_t anim, int32_t now_ms,
                 float speed) {
  const int32_t which = anim & ~kQ3AnimToggle;
  if (which < 0 || which >= kQ3AnimCount) return;
  const Q3Clip& clip = table.clips[size_t(which)];
  if (anim != part.playing) {
    part.playing = anim;
    part.clip_from = part.frame_at + clip.lead_ms;
  }
  if (now_ms >= part.frame_at && !next_frame(clip, part, now_ms, speed)) return;
  // A frame more than a fifth of a second ahead is a clock that jumped back.
  if (part.frame_at > now_ms + 200) part.frame_at = now_ms;
  if (part.before_at > now_ms) part.before_at = now_ms;
  const int32_t span = part.frame_at - part.before_at;
  part.back = span == 0 ? 0.0f : float(1.0 - double(float(now_ms - part.before_at) / float(span)));
}

void q3_swing(float to, float slack, float limit, float rate, int32_t frame_ms, Q3Swing& swing) {
  if (!swing.turning) {
    const float behind = apart(swing.angle, to);
    swing.turning = behind > slack || behind < -slack;
    if (!swing.turning) return;
  }
  const float left = apart(to, swing.angle);
  const float reach = std::fabs(left);
  const float pace = double(reach) < double(slack) * 0.5 ? 0.5f : reach < slack ? 1.0f : 2.0f;
  float step = float(frame_ms) * pace * rate;
  if (step >= reach) {
    step = reach;
    swing.turning = false;
  }
  swing.angle = on_steps(swing.angle + (left < 0 ? -step : step));
  const float still = apart(to, swing.angle);
  if (still > limit) swing.angle = on_steps(to - (limit - 1));
  if (still < -limit) swing.angle = on_steps(to + (limit - 1));
}

void q3_figure_hurt(Q3FigureMemory& memory, int32_t now_ms) {
  memory.pain_at = now_ms;
  memory.pain_side = !memory.pain_side;
}

Q3FigurePose q3_pose_figure(const Q3AnimTable& table, const Q3FigureInput& in,
                            Q3FigureMemory& memory) {
  const int32_t legs_clip = in.legs_anim & ~kQ3AnimToggle;
  const bool at_rest =
      legs_clip == kQ3LegsIdle && (in.torso_anim & ~kQ3AnimToggle) == kQ3TorsoStand;
  if (!at_rest) {
    memory.torso_yaw.turning = memory.torso_pitch.turning = memory.legs_yaw.turning = true;
  }
  const float head[3] = {in.view[0], on_steps(in.view[1]), in.view[2]};
  const bool steered =
      !in.dead && in.move_dir >= 0 && in.move_dir < int(std::size(kQ3LegsTurnByMove));
  const int turn = steered ? kQ3LegsTurnByMove[in.move_dir] : 0;
  const auto trail = [&](float to, const Q3Trail& rule, Q3Swing& part) {
    q3_swing(to, rule.slack, rule.limit, rule.rate, in.frame_ms, part);
  };
  const Q3Trail torso_yaw{kQ3TorsoYawTrail.slack, kQ3TorsoYawTrail.limit, in.swing_rate};
  const Q3Trail legs_yaw{kQ3LegsYawTrail.slack, kQ3LegsYawTrail.limit, in.swing_rate};
  trail(float(double(head[1]) + kQ3TorsoShare * turn), torso_yaw, memory.torso_yaw);
  trail(head[1] + float(turn), legs_yaw, memory.legs_yaw);
  const float half_turn = 180, whole_turn = 360;
  const float pitch = head[0] > half_turn ? head[0] - whole_turn : head[0];
  trail(pitch * kQ3TorsoPitchShare, kQ3TorsoPitchTrail, memory.torso_pitch);

  float legs[3] = {0, memory.legs_yaw.angle, 0};
  float torso[3] = {table.fixed_torso ? 0.0f : memory.torso_pitch.angle, memory.torso_yaw.angle, 0};
  // The lean: a twentieth of a degree for each unit a second, along and across the legs.
  shooter::Vec3f way{in.velocity[0], in.velocity[1], in.velocity[2]};
  if (const float speed = shooter::normalize(way); speed != 0) {
    const float lean = speed * kQ3LeanASpeed;
    const Q3Axes stance = axes_of(legs);
    const auto along = [&](size_t axis) {
      return way.x * stance[axis][0] + way.y * stance[axis][1] + way.z * stance[axis][2];
    };
    legs[2] -= lean * along(1);
    legs[0] += lean * along(0);
  }
  if (table.fixed_legs) {
    legs[0] = 0;
    legs[1] = torso[1];
    legs[2] = 0;
  }
  if (const int32_t since = in.now_ms - memory.pain_at; since < kQ3PainTwitchMs) {
    const auto fading = float(1.0 - double(float(since) / float(kQ3PainTwitchMs)));
    torso[2] += memory.pain_side ? kQ3PainTwitchRoll * fading : -(kQ3PainTwitchRoll * fading);
  }

  Q3FigurePose pose;
  const float head_own[3] = {apart(head[0], torso[0]), apart(head[1], torso[1]),
                             apart(head[2], torso[2])};
  const float torso_own[3] = {apart(torso[0], legs[0]), apart(torso[1], legs[1]),
                              apart(torso[2], legs[2])};
  pose.legs = axes_of(legs);
  pose.torso = axes_of(torso_own);
  pose.head = axes_of(head_own);

  // The clocks run after the turn, so legs that turn on the spot shuffle this very frame.
  const float speed = in.haste ? 1.5f : 1.0f;
  const bool shuffles = memory.legs_yaw.turning && legs_clip == kQ3LegsIdle;
  q3_run_part(table, memory.legs, shuffles ? int32_t(kQ3LegsTurn) : in.legs_anim, in.now_ms, speed);
  q3_run_part(table, memory.torso, in.torso_anim, in.now_ms, speed);
  if (in.still) return pose;  // every frame 0, nothing of another showing
  pose.legs_frame = memory.legs.frame;
  pose.legs_before = memory.legs.before;
  pose.legs_back = memory.legs.back;
  pose.torso_frame = memory.torso.frame;
  pose.torso_before = memory.torso.before;
  pose.torso_back = memory.torso.back;
  return pose;
}

Q3FigurePlaces q3_place_figure(const Q3FigurePose& pose, const morph::Model& legs,
                               const morph::Model& torso, const std::array<float, 3>& origin) {
  Q3FigurePlaces at;
  at.legs.origin = origin;
  at.legs.axis = pose.legs;
  morph::TagPose tag, own;
  morph::tag_between(legs, "tag_torso", pose.legs_before, pose.legs_frame, 1.0f - pose.legs_back,
                     &tag);
  own.axis = pose.torso;
  at.torso = morph::hung_on(at.legs, tag, own);
  morph::tag_between(torso, "tag_head", pose.torso_before, pose.torso_frame, 1.0f - pose.torso_back,
                     &tag);
  own.axis = pose.head;
  at.head = morph::hung_on(at.torso, tag, own);
  return at;
}

}  // namespace ge::classic
