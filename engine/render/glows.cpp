// Lamp glows: which lamps the eye may see, whose turn a line is, the fades and the sprites.
//
// ge:summary Lamp glows' bookkeeping: the cone and reach, the turns, the line, the fade, the sprites
// ge:keywords render glow lamp fade line-of-sight separating-axis budget round-robin
// ge:keywords update_glows glow_sprites glow_body_hides glow_share
// ge:skill render
// ge:test tests/render_glows_test.cpp
#include "render/glows.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "core/libm/libm.hpp"

namespace ge::render {

namespace {

namespace libm = core::libm;

constexpr double kLeastDepthM = 0.03;  // nearer than this along the eye's way nothing is drawn
constexpr double kConeSlackRad = 0.1;  // past the view's corner, so a lamp enters already weighed

// The camera's forward, and half the picture's width a metre away.
struct Lens {
  double fwd[3];
  double half_width;
  double half_height;
};

Lens lens_of(const FrameView& view, double aspect) {
  const CameraMatrices m = camera_matrices(view, aspect);
  Lens l{};
  for (int i = 0; i < 3; ++i) l.fwd[i] = -static_cast<double>(m.view.m[i * 4 + 2]);
  l.half_height = libm::tan(view.fov_y * 0.5);
  l.half_width = l.half_height * aspect;
  return l;
}

double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// How much of a one-way lamp's size an eye at `from_eye` (eye to lamp) gets.
double beam_part(const Glow& g, const double from_eye[3], double away) {
  if (g.beam_rad <= 0) return 1;
  if (away <= 0) return 0;
  double along = 0;
  for (int k = 0; k < 3; ++k) along -= g.beam[k] * from_eye[k] / away;
  const double off = libm::acos(std::clamp(along, -1.0, 1.0));
  const double part = std::max(0.0, 1 - off / g.beam_rad);
  return g.beam_whole_m > 0 && away > g.beam_whole_m ? part * g.beam_whole_m / away : part;
}

// The lamp's record, made if there is room; null when every place is a lamp of this frame.
KnownGlow* record_for(Glows& glows, uint64_t key) {
  auto before = [](const KnownGlow& k, uint64_t v) { return k.lamp.key < v; };
  auto it = std::lower_bound(glows.known.begin(), glows.known.end(), key, before);
  if (it != glows.known.end() && it->lamp.key == key) return &*it;
  if (glows.known.size() == kMaxGlows) {
    // The one longest off the list makes room.
    auto oldest = std::min_element(
        glows.known.begin(), glows.known.end(),
        [](const KnownGlow& a, const KnownGlow& b) { return a.listed < b.listed; });
    if (oldest->listed == glows.frame) return nullptr;
    glows.known.erase(oldest);
    it = std::lower_bound(glows.known.begin(), glows.known.end(), key, before);
  }
  it = glows.known.insert(it, KnownGlow{});
  it->lamp.key = key;
  return &*it;
}

}  // namespace

bool glow_body_hides(const GlowBody& body, const double eye[3], const double lamp[3]) {
  // Two convex shapes are apart when some axis parts their shadows: the box's three faces', then
  // the three square to the line and to one of the box's edges. Everything from the box's middle.
  const auto& r = body.half;
  double mid[3], arm[3];  // the line's middle, and from there to its end
  for (int k = 0; k < 3; ++k) {
    mid[k] = (eye[k] + lamp[k]) * 0.5 - body.middle[k];
    arm[k] = (lamp[k] - eye[k]) * 0.5;
    if (std::fabs(mid[k]) > r[k] + std::fabs(arm[k])) return false;
  }
  constexpr int kOthers[3][2] = {{1, 2}, {2, 0}, {0, 1}};
  return std::all_of(std::begin(kOthers), std::end(kOthers), [&](const int(&o)[2]) {
    const auto [u, v] = o;
    const double gap = std::fabs(mid[u] * arm[v] - mid[v] * arm[u]);
    return gap <= r[u] * std::fabs(arm[v]) + r[v] * std::fabs(arm[u]);
  });
}

float glow_share(const GlowLaw& law, float size, double depth_m) {
  if (depth_m <= kLeastDepthM) return 0;
  return static_cast<float>(law.steady * size + law.shrink_m / depth_m);
}

void reset_glows(Glows& glows) {
  glows.known.reserve(kMaxGlows);
  glows.queue.reserve(kMaxGlows);
  glows.known.clear();
  glows.queue.clear();
  glows.frame = 0;
  glows.time_s = 0;
  glows.lines = glows.waiting = 0;
}

void update_glows(Glows& glows, const GlowEye& eye, const GlowLaw& law, const GlowSight& sight,
                  std::span<const Glow> lamps) {
  const FrameView& view = eye.view;
  if (glows.frame > 0 && eye.time_s < glows.time_s) reset_glows(glows);
  const bool as_it_is = eye.cut || glows.frame == 0;
  const double dt = glows.frame == 0 ? 0 : eye.time_s - glows.time_s;
  glows.time_s = eye.time_s;
  ++glows.frame;
  glows.lines = glows.waiting = 0;
  glows.queue.clear();

  for (const Glow& g : lamps) {
    if (KnownGlow* k = record_for(glows, g.key)) {
      k->lamp = g;
      k->listed = glows.frame;
    }
  }

  const Lens lens = lens_of(view, eye.aspect);
  const double corner = libm::atan(
      std::sqrt(lens.half_width * lens.half_width + lens.half_height * lens.half_height));
  const double least_cos = libm::cos(law.cone_rad > 0 ? law.cone_rad : corner + kConeSlackRad);

  // An answer: a change of it leaves the strength where it was, and the fade runs from the next
  // frame on.
  auto answer = [&](KnownGlow& k, bool seen) {
    const bool first = !k.looked;
    const bool changed = first || k.seen != seen;
    k.looked = true;
    k.seen = seen;
    k.asked = glows.frame;
    if (as_it_is || (first && law.sudden)) {
      k.strength = seen ? 1.0f : 0.0f;
    } else if (!changed) {
      const double step =
          seen ? (law.up_s > 0 ? dt / law.up_s : 1.0) : (law.down_s > 0 ? -dt / law.down_s : -1.0);
      k.strength = static_cast<float>(std::clamp(k.strength + step, 0.0, 1.0));
    }
  };

  for (uint32_t i = 0; i < glows.known.size(); ++i) {
    KnownGlow& k = glows.known[i];
    k.held = k.listed == glows.frame;
    k.share = 0;
    if (!k.held && law.sudden) {
      // Off the list and gone; it comes back as it left, seen or hidden.
      if (k.looked) k.strength = k.seen ? 1.0f : 0.0f;
      continue;
    }
    if (!k.held && k.looked && !k.seen && k.strength <= 0) continue;
    double to[3];
    for (int a = 0; a < 3; ++a) to[a] = k.lamp.position[a] - view.eye[a];
    const double away = std::sqrt(dot(to, to)), depth = dot(to, lens.fwd);
    const double part = beam_part(k.lamp, to, away);
    k.share = glow_share(law, static_cast<float>(k.lamp.size * part), depth);
    if (!k.held || away > law.reach_m || depth < least_cos * away || part <= 0) {
      answer(k, false);
    } else {
      glows.queue.push_back({k.asked, away, i});
    }
  }

  // The longest waiting first, then the nearest.
  std::sort(glows.queue.begin(), glows.queue.end(), [](const Glows::Turn& a, const Glows::Turn& b) {
    if (a.asked != b.asked) return a.asked < b.asked;
    return a.away != b.away ? a.away < b.away : a.index < b.index;
  });
  for (const Glows::Turn& t : glows.queue) {
    KnownGlow& k = glows.known[t.index];
    if (glows.lines == law.lines) {
      ++glows.waiting;
      if (k.looked) {
        const uint64_t asked = k.asked;
        answer(k, k.seen);
        k.asked = asked;
      }
      continue;
    }
    ++glows.lines;
    bool seen = sight.clear == nullptr || sight.clear(sight.ctx, view.eye, k.lamp.position);
    if (seen && !k.lamp.past_bodies) {
      seen = std::none_of(sight.bodies.begin(), sight.bodies.end(), [&](const GlowBody& b) {
        return glow_body_hides(b, view.eye, k.lamp.position);
      });
    }
    answer(k, seen);
  }
}

void glow_sprites(const Glows& glows, const GlowEye& eye, const GlowPicture& picture,
                  std::vector<SpriteDraw>& out) {
  const FrameView& view = eye.view;
  const Lens lens = lens_of(view, eye.aspect);
  for (const KnownGlow& k : glows.known) {
    if (k.strength <= 0 || k.share <= 0) continue;
    double to[3];
    for (int a = 0; a < 3; ++a) to[a] = k.lamp.position[a] - view.eye[a];
    SpriteDraw d;
    d.frame = picture.frame;
    std::memcpy(d.position, k.lamp.position, sizeof d.position);
    std::memcpy(d.last, k.lamp.position, sizeof d.last);
    d.facing = SpriteFacing::parallel;
    d.blend = SpriteBlend::add;
    d.scale =
        static_cast<float>(k.share * 2 * lens.half_width * dot(to, lens.fwd) / picture.texels);
    for (int c = 0; c < 3; ++c) d.colour[c] = k.lamp.colour[c];
    d.colour[3] = k.strength;
    d.glow = picture.brightness;
    d.outdoor = 0;
    d.on_top = true;
    d.hazed = false;
    out.push_back(d);
  }
}

}  // namespace ge::render
