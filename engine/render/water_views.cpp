// The choice of the levels a game draws its mirror and view up for (water_views.hpp).
//
// ge:summary The choice of a frame's water views: levels in view, occlusion answers, sets, fades
// ge:keywords render water water-views choose pick occlusion-query answers fade net_body clip
// ge:skill render water
// ge:test tests/render_water_views_test.cpp
#include "render/water_views.hpp"

#include <algorithm>
#include <cmath>

#include "render/frame.hpp"
#include "render/water.hpp"

namespace ge::render {
namespace {

constexpr double kFirstArea = 0.002;   // of the screen: a surface under it goes without
constexpr double kSecondArea = 0.012;  // the same for the second set, which is a pass more
constexpr double kHeld = 1.5;          // a level with its picture counts for this much more
constexpr double kBare = 0.1;          // s seen without its picture before one is faded in
constexpr double kLastSeen = 0.35;     // s a surface is taken to show after it last did
constexpr double kNetNearer = 0.5;     // m another surface must be nearer to take the net over

bool same_level(double a, double b) { return std::fabs(a - b) < kWaterSameLevel; }

double plan_distance(const float box[4], const double eye[3]) {
  const double dx = std::max({box[0] - eye[0], 0.0, eye[0] - box[2]});
  const double dz = std::max({box[1] - eye[2], 0.0, eye[2] - box[3]});
  return std::sqrt(dx * dx + dz * dz);
}

bool lie_together(const float a[4], const float b[4]) {
  return a[0] - kWaterJoin < b[2] && b[0] - kWaterJoin < a[2] && a[1] - kWaterJoin < b[3] &&
         b[1] - kWaterJoin < a[3];
}

// How the eye meets a body's surface this frame.
enum class Side : uint8_t { none, over, under, beneath };  // beneath: from the air under its floor

Side side_of(const Water::Slot& slot, const double eye[3], bool in_water, bool own) {
  if (slot.hidden) return Side::none;
  if (own) return Side::under;
  if (eye[1] > slot.staged.info[0]) return Side::over;
  if (in_water) return eye[1] > slot.floor ? Side::under : Side::none;
  return slot.draw.open_below && eye[1] < slot.floor ? Side::beneath : Side::none;
}

// The answers that have come back, onto the bodies they are of.
void take_answers(gpu::Device& device, WaterViewPicker& picker, double now) {
  using Slot = WaterViewPicker::Answers::Slot;
  if (!picker.answers) return;
  bool waiting = false;
  for (Slot& slot : picker.answers->slots) {
    if (slot.state == Slot::copied) {  // its frame has been submitted by now
      slot.state = Slot::mapping;
      slot.buffer.MapAsync(
          wgpu::MapMode::Read, 0, size_t{kWaterAsked} * 8, wgpu::CallbackMode::AllowProcessEvents,
          [keep = picker.answers, &slot](wgpu::MapAsyncStatus s, wgpu::StringView) {
            slot.state = s == wgpu::MapAsyncStatus::Success ? Slot::ready : Slot::failed;
          });
    }
    waiting = waiting || slot.state == Slot::mapping;
  }
  if (waiting) device.instance.ProcessEvents();
  for (Slot& slot : picker.answers->slots) {
    if (slot.state == Slot::ready) {
      const auto* counts =
          static_cast<const uint64_t*>(slot.buffer.GetConstMappedRange(0, size_t{kWaterAsked} * 8));
      for (size_t i = 0; counts && i < std::min(slot.asked.size(), picker.bodies.size()); ++i) {
        if (!slot.asked[i]) continue;
        WaterViewPicker::Body& b = picker.bodies[i];
        const bool yes = counts[i] > 0;
        b.shows = yes ? WaterViewPicker::Shows::yes : WaterViewPicker::Shows::no;
        b.open = b.shows;
        if (yes) b.seen_s = now;
      }
      slot.buffer.Unmap();
      slot.state = Slot::empty;
    } else if (slot.state == Slot::failed) {
      slot.state = Slot::empty;
    }
  }
}

void create_answers(gpu::Device& device, WaterViewPicker& picker) {
  wgpu::QuerySetDescriptor qd{};
  qd.label = "water.shows";
  qd.type = wgpu::QueryType::Occlusion;
  qd.count = kWaterAsked;
  picker.queries = device.device.CreateQuerySet(&qd);
  picker.passed = make_buffer(device, "water.shows", size_t{kWaterAsked} * 8,
                              wgpu::BufferUsage::QueryResolve | wgpu::BufferUsage::CopySrc);
  picker.answers = std::make_shared<WaterViewPicker::Answers>();
  for (auto& slot : picker.answers->slots)
    slot.buffer = make_buffer(device, "water.shows", size_t{kWaterAsked} * 8,
                              wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst);
}

// Whose net of light falls on what stands in the water round an eye under it (water_views.hpp).
void choose_net(const Water& water, WaterViewPicker& picker, const double eye[3], int eye_body,
                double dt, bool cut) {
  int best = -1;
  double nearest = 1e300;
  const auto level = [&](int i) { return water.bodies[static_cast<size_t>(i)].staged.info[0]; };
  const bool held = picker.net_body >= 0 && picker.net_body < static_cast<int>(water.bodies.size());
  for (size_t i = 0; eye_body >= 0 && i < water.bodies.size(); ++i) {
    const Water::Slot& slot = water.bodies[i];
    const int index = static_cast<int>(i);
    if (side_of(slot, eye, true, index == eye_body) != Side::under) continue;
    if (picker.bodies[i].open == WaterViewPicker::Shows::no) continue;
    const double across = plan_distance(slot.staged.box, eye);
    const double up = std::max(0.0, slot.staged.info[0] - eye[1]);
    double far = std::sqrt(across * across + up * up);
    if (held && same_level(level(index), level(picker.net_body))) far -= kNetNearer;
    if (far < nearest) {
      nearest = far;
      best = index;
    }
  }
  if (best < 0) best = eye_body;
  if (cut || best < 0 || !held || same_level(level(best), level(picker.net_body))) {
    const bool took_over = held && best >= 0 && !cut && picker.net_share < 1;
    picker.net_body = best;
    picker.net_share = took_over ? std::min(1.0, picker.net_share + dt / kWaterViewFade) : 1;
    return;
  }
  picker.net_share -= dt / kWaterViewFade;
  if (picker.net_share <= 0) {
    picker.net_share = 0;
    picker.net_body = best;
  }
}

}  // namespace

double water_on_screen(const CameraMatrices& cam, const double eye[3], const double box[4],
                       double level) {
  using Corner = std::array<double, 3>;  // clip x, y, w
  std::vector<Corner> shape;
  for (const int k : {0, 1, 3, 2}) {
    const float p[4] = {static_cast<float>(box[(k & 1) ? 2 : 0] - eye[0]),
                        static_cast<float>(level - eye[1]),
                        static_cast<float>(box[(k & 2) ? 3 : 1] - eye[2]), 1.0f};
    float c[4];
    transform(cam.view_proj, p, c);
    shape.push_back({c[0], c[1], c[3]});
  }
  // Clipped by the near side and the screen's four edges.
  constexpr double kNear = 1e-3;
  constexpr double kEdges[5][4] = {
      {0, 0, 1, -kNear}, {1, 0, 1, 0}, {-1, 0, 1, 0}, {0, 1, 1, 0}, {0, -1, 1, 0}};
  for (const auto& e : kEdges) {
    const auto inside = [&](const Corner& p) {
      return e[0] * p[0] + e[1] * p[1] + e[2] * p[2] + e[3];
    };
    std::vector<Corner> kept;
    for (size_t i = 0; i < shape.size(); ++i) {
      const Corner &a = shape[i], &b = shape[(i + 1) % shape.size()];
      const double da = inside(a), db = inside(b);
      if (da >= 0) kept.push_back(a);
      if ((da >= 0) != (db >= 0)) {
        const double t = da / (da - db);
        kept.push_back(
            {a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]), a[2] + t * (b[2] - a[2])});
      }
    }
    shape = std::move(kept);
    if (shape.size() < 3) return 0;
  }
  double twice = 0;
  for (size_t i = 0; i < shape.size(); ++i) {
    const Corner &a = shape[i], &b = shape[(i + 1) % shape.size()];
    twice += (a[0] / a[2]) * (b[1] / b[2]) - (b[0] / b[2]) * (a[1] / a[2]);
  }
  return std::min(1.0, std::fabs(twice) / 8);  // the screen is 2 by 2
}

void choose_water_views(WaterChoice& choice, std::span<const WaterFace> faces, double dt,
                        bool cut) {
  const auto set_of = [&](double level) -> WaterChoice::Set* {
    for (WaterChoice::Set& s : choice.sets)
      if (s.pick.body >= 0 && same_level(s.level, level)) return &s;
    return nullptr;
  };
  if (cut) {
    choice.sets = {};
    choice.bare.clear();
  }
  // The levels worth a picture, the largest on the screen first, those with one ahead of their
  // size.
  std::vector<const WaterFace*> want;
  for (const WaterFace& f : faces)
    if (f.shows && f.area >= kFirstArea) want.push_back(&f);
  const auto weight = [&](const WaterFace& f) {
    const WaterChoice::Set* s = set_of(f.level);
    return f.area * (s && !s->leaving ? kHeld : 1.0);
  };
  std::stable_sort(want.begin(), want.end(),
                   [&](const WaterFace* a, const WaterFace* b) { return weight(*a) > weight(*b); });
  const std::vector<const WaterFace*> showing = want;
  if (want.size() > 1) {
    want.resize(std::min(want.size(), size_t{kWaterViewSets}));
    std::erase_if(want,
                  [&](const WaterFace* f) { return f != want[0] && weight(*f) < kSecondArea; });
  }
  for (WaterChoice::Set& s : choice.sets) {
    if (s.pick.body < 0) continue;
    const auto at = std::find_if(showing.begin(), showing.end(),
                                 [&](const WaterFace* f) { return same_level(f->level, s.level); });
    if (at == showing.end()) {  // off the screen: nobody sees it go
      s = {};
      continue;
    }
    s.pick.body = (*at)->body;
    s.pick.below = (*at)->below;
    s.leaving = std::find(want.begin(), want.end(), *at) == want.end();
    s.pick.share = std::clamp(s.pick.share + (s.leaving ? -dt : dt) / kWaterViewFade, 0.0, 1.0);
    if (s.leaving && s.pick.share <= 0) s = {};
  }
  for (const WaterFace* f : want) {
    if (set_of(f->level)) continue;
    const auto free = std::find_if(choice.sets.begin(), choice.sets.end(),
                                   [](const WaterChoice::Set& s) { return s.pick.body < 0; });
    if (free == choice.sets.end()) break;
    const bool bare =
        std::any_of(choice.bare.begin(), choice.bare.end(), [&](const WaterChoice::Bare& b) {
          return same_level(b.level, f->level) && b.seconds > kBare;
        });
    free->level = f->level;
    free->pick = {f->body, f->below, bare ? std::clamp(dt / kWaterViewFade, 0.0, 1.0) : 1.0};
  }
  std::vector<WaterChoice::Bare> still;
  for (const WaterFace* f : showing) {
    if (set_of(f->level)) continue;
    double seconds = dt;
    for (const WaterChoice::Bare& b : choice.bare)
      if (same_level(b.level, f->level)) seconds += b.seconds;
    still.push_back({f->level, seconds});
  }
  choice.bare = std::move(still);
}

WaterPicks pick_water_views(gpu::Device& device, Water& water, const FrameView& view, int eye_in) {
  WaterViewPicker& picker = water.picker;
  if (!picker.on) create_answers(device, picker);
  const double dt = view.time_s - picker.last_s;
  bool cut = !picker.on || dt < 0 || dt > 1;
  picker.on = true;
  picker.last_s = view.time_s;
  if (picker.bodies.size() != water.bodies.size()) {
    picker.bodies.assign(water.bodies.size(), {});
    cut = true;
  }
  take_answers(device, picker, view.time_s);
  const CameraMatrices cam = camera_matrices(
      view, static_cast<double>(std::max(water.width, 1u)) / std::max(water.height, 1u));
  const int eye_body = water_body_round(water, view.eye, eye_in);
  std::vector<WaterFace> faces;
  std::vector<double> near;  // each face's body's distance from the eye on the plan
  for (size_t i = 0; i < water.bodies.size(); ++i) {
    const Water::Slot& slot = water.bodies[i];
    WaterViewPicker::Body& b = picker.bodies[i];
    const Side side = side_of(slot, view.eye, eye_body >= 0, static_cast<int>(i) == eye_body);
    const float* on = slot.staged.box;
    const double box[4] = {on[0], on[1], on[2], on[3]};
    const double level = slot.staged.info[0];
    b.area = side == Side::none
                 ? 0
                 : water_on_screen(cam, view.eye, box, side == Side::beneath ? slot.floor : level);
    if (b.area < kFirstArea) {  // not asked about: when it is back in view nothing is known of it
      b.shows = WaterViewPicker::Shows::unknown;
      if (b.area <= 0) continue;
    }
    const bool shows = b.shows != WaterViewPicker::Shows::no || view.time_s - b.seen_s < kLastSeen;
    if (!shows) continue;
    const double far = plan_distance(on, view.eye);
    const auto at = std::find_if(faces.begin(), faces.end(),
                                 [&](const WaterFace& f) { return same_level(f.level, level); });
    if (at == faces.end()) {
      faces.push_back({level, b.area, true, static_cast<int>(i), side != Side::over});
      near.push_back(far);
      continue;
    }
    at->area += b.area;
    double& nearest = near[static_cast<size_t>(at - faces.begin())];
    if (far < nearest) {
      nearest = far;
      at->body = static_cast<int>(i);
    }
  }
  choose_water_views(picker.choice, faces, std::clamp(dt, 0.0, 1.0), cut);
  choose_net(water, picker, view.eye, eye_body, std::clamp(dt, 0.0, 1.0), cut);
  WaterPicks picks;
  for (size_t k = 0; k < picks.size(); ++k) picks[k] = picker.choice.sets[k].pick;
  return picks;
}

bool wants_view_up(const Water& water, const WaterPick& pick) {
  return pick.body >= 0 && pick.below && water.quality.window;
}

int water_view_set(const Water& water, int body, bool up) {
  const float* level = water.bodies[static_cast<size_t>(body)].staged.info;
  for (int k = 0; k < kWaterViewSets; ++k) {
    const WaterViews& v = water.views[static_cast<size_t>(k)];
    if (v.body < 0 || !(up ? v.has_up : v.has_mirror)) continue;
    if (v.body == body) return k;
    if (std::fabs(level[0] - v.level) >= kWaterSameLevel) continue;
    if (!up) return k;
    // The bodies that lie together with the view up's, one after another.
    std::vector<int> joined{v.body};
    for (size_t at = 0; at < joined.size(); ++at) {
      const Water::Slot& from = water.bodies[static_cast<size_t>(joined[at])];
      for (int i = 0; i < static_cast<int>(water.bodies.size()); ++i) {
        const Water::Slot& to = water.bodies[static_cast<size_t>(i)];
        if (std::fabs(to.staged.info[0] - v.level) >= kWaterSameLevel ||
            std::find(joined.begin(), joined.end(), i) != joined.end() ||
            !lie_together(from.staged.box, to.staged.box))
          continue;
        if (i == body) return k;
        joined.push_back(i);
      }
    }
  }
  return -1;
}

bool ask_shows(const WaterViewPicker& picker, wgpu::RenderPassEncoder& pass, size_t index) {
  if (!picker.on || index >= picker.bodies.size() || index >= kWaterAsked ||
      picker.bodies[index].area < kFirstArea)
    return false;
  pass.BeginOcclusionQuery(static_cast<uint32_t>(index));
  return true;
}

void send_shows(const WaterViewPicker& picker, wgpu::CommandEncoder& encoder,
                const std::vector<bool>& asked) {
  if (!picker.on || std::none_of(asked.begin(), asked.end(), [](bool b) { return b; })) return;
  for (auto& slot : picker.answers->slots) {
    if (slot.state != WaterViewPicker::Answers::Slot::empty) continue;
    encoder.ResolveQuerySet(picker.queries, 0, kWaterAsked, picker.passed, 0);
    encoder.CopyBufferToBuffer(picker.passed, 0, slot.buffer, 0, size_t{kWaterAsked} * 8);
    slot.asked = asked;
    slot.state = WaterViewPicker::Answers::Slot::copied;
    return;
  }
}

}  // namespace ge::render
