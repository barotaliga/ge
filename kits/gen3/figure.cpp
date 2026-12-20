// A figure in motion (figure.hpp): clips, part clocks, the swing and the tag chain.
//
// ge:summary A figure's clip frames, part clocks, swing and tag chain worked out
// ge:keywords gen3 figure clip_frame run_part swing place_figure angle_apart on_angle_steps
// ge:skill gen3 morph
// ge:test tests/gen3_figure_test.cpp
#include "gen3/figure.hpp"

#include <cmath>

#include "shooter/vec.hpp"

namespace ge::gen3 {

namespace {

// Moves the part on to its next frame; false when its clip has no frame time.
bool next_frame(const FigureClip& clip, PartClock& part, int32_t now_ms, float speed) {
  part.before = part.frame;
  part.before_at = part.frame_at;
  if (clip.frame_ms == 0) return false;
  part.frame_at = now_ms < part.clip_from ? part.clip_from : part.before_at + clip.frame_ms;
  const int32_t steps = (part.frame_at - part.clip_from) / clip.frame_ms;
  bool held = false;
  part.frame = clip_frame(clip, int32_t(float(steps) * speed), &held);
  // A clip that holds its last frame, and one the clock has run past, may change at once.
  if (held || now_ms > part.frame_at) part.frame_at = now_ms;
  return true;
}

}  // namespace

int32_t clip_frame(const FigureClip& clip, int32_t step, bool* held) {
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

void reset_part(const FigureClip& clip, PartClock& part, int32_t playing, int32_t now_ms) {
  part.playing = playing;
  part.frame_at = part.before_at = now_ms;
  part.clip_from = now_ms + clip.lead_ms;
  part.frame = part.before = clip.first;
}

void run_part(const FigureClip& clip, PartClock& part, int32_t playing, int32_t now_ms,
              float speed) {
  if (playing != part.playing) {
    part.playing = playing;
    part.clip_from = part.frame_at + clip.lead_ms;
  }
  if (now_ms >= part.frame_at && !next_frame(clip, part, now_ms, speed)) return;
  // A frame more than a fifth of a second ahead is a clock that jumped back.
  if (part.frame_at > now_ms + 200) part.frame_at = now_ms;
  if (part.before_at > now_ms) part.before_at = now_ms;
  const int32_t span = part.frame_at - part.before_at;
  part.back = span == 0 ? 0.0f : float(1.0 - double(float(now_ms - part.before_at) / float(span)));
}

float angle_apart(float a, float b) {
  float d = a - b;
  if (!(std::fabs(d) < 3.6e6f)) return 0;
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return d;
}

float on_angle_steps(float degrees) {
  const int steps = int(double(degrees) * (65536 / 360.0)) & 65535;
  return float((360.0 / 65536) * steps);
}

void swing(float to, float slack, float limit, float rate, int32_t frame_ms, Swing& swing) {
  if (!swing.turning) {
    const float behind = angle_apart(swing.angle, to);
    swing.turning = behind > slack || behind < -slack;
    if (!swing.turning) return;
  }
  const float left = angle_apart(to, swing.angle);
  const float reach = std::fabs(left);
  const float pace = double(reach) < double(slack) * 0.5 ? 0.5f : reach < slack ? 1.0f : 2.0f;
  float step = float(frame_ms) * pace * rate;
  if (step >= reach) {
    step = reach;
    swing.turning = false;
  }
  swing.angle = on_angle_steps(swing.angle + (left < 0 ? -step : step));
  const float still = angle_apart(to, swing.angle);
  if (still > limit) swing.angle = on_angle_steps(to - (limit - 1));
  if (still < -limit) swing.angle = on_angle_steps(to + (limit - 1));
}

FigureAxes figure_axes(const float angles[3]) {
  const shooter::ViewAxes v = shooter::angle_vectors({angles[0], angles[1], angles[2]});
  return {{{v.forward.x, v.forward.y, v.forward.z},
           {0.0f - v.right.x, 0.0f - v.right.y, 0.0f - v.right.z},
           {v.up.x, v.up.y, v.up.z}}};
}

FigurePlaces place_figure(const FigurePose& pose, const morph::Model& legs,
                          const morph::Model& torso, const std::array<float, 3>& origin,
                          float scale, std::string_view torso_tag, std::string_view head_tag) {
  FigurePlaces at;
  at.legs.origin = origin;
  at.legs.axis = pose.legs;
  if (scale != 1) {
    for (auto& axis : at.legs.axis) {
      for (float& c : axis) c *= scale;
    }
    at.legs.origin[2] -= kFigureFootDrop * (1 - scale);
  }
  morph::TagPose tag, own;
  morph::tag_between(legs, torso_tag, pose.legs_before, pose.legs_frame, 1.0f - pose.legs_back,
                     &tag);
  own.axis = pose.torso;
  at.torso = morph::hung_on(at.legs, tag, own);
  morph::tag_between(torso, head_tag, pose.torso_before, pose.torso_frame, 1.0f - pose.torso_back,
                     &tag);
  own.axis = pose.head;
  at.head = morph::hung_on(at.torso, tag, own);
  return at;
}

}  // namespace ge::gen3
