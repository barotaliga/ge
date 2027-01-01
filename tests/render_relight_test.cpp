// engine/render/relight: the live bounce against the solver's. With the room's lamp put out, the
// GPU's change in every tile corner's bounce comes to the bounce the CPU gave it, less; with a
// guest standing where the lamp stood, as bright, it comes back to nothing: the guests' rays, the
// light they put on the tiles and the links all agree with the field. A figure and a lamp make a
// pair whose tile holds the figure: its middle in the tile's middle, its near side and its far side
// inside the depth range; a figure whose light names no lamp makes none. A guest is traced again
// only when it has gone somewhere. A figure behind another is dark, unless it takes no shadow.
//
// ge:summary Tests for the living light on the GPU: the live bounce, a guest as a lamp, the pairs
// ge:keywords test render relight bounce guest-lamp live-light figure pair shade-tile
// ge:keywords spot-beam flashlight
// ge:skill render testing
#include "render/relight.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "relight_two_rooms.hpp"
#include "render/post.hpp"
#include "render/relight_guests.hpp"
#include "render/trace.hpp"
#include "tests/render_relight_figure.wgsl.hpp"

namespace {

namespace b = ge::bake;
namespace r = ge::render;
namespace rl = ge::relight;

bool near(double got, double want, double off) { return std::fabs(got - want) <= off; }

// A box 6 x 4 x 6 m, its faces turned in, red on one side, and a lamp off its middle.
b::Scene box() {
  b::Scene s;
  s.materials.push_back({{0.25f, 0.25f, 0.25f}, {0, 0, 0}, false});
  s.materials.push_back({{0.28f, 0.05f, 0.05f}, {0, 0, 0}, false});
  auto quad = [&](std::vector<float> p, std::vector<float> a, std::vector<float> c, uint32_t m) {
    const auto at = static_cast<uint32_t>(s.positions.size() / 3);
    const float shares[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (const auto& w : shares)
      for (size_t k = 0; k < 3; k++) s.positions.push_back(p[k] + a[k] * w[0] + c[k] * w[1]);
    for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + i);
    s.tri_material.insert(s.tri_material.end(), 2, m);
    s.tri_chart.insert(s.tri_chart.end(), 2, b::kNoChart);
  };
  quad({-3, 0, -3}, {0, 0, 6}, {6, 0, 0}, 0);
  quad({-3, 4, -3}, {6, 0, 0}, {0, 0, 6}, 0);
  quad({-3, 0, -3}, {0, 4, 0}, {0, 0, 6}, 1);
  quad({3, 0, -3}, {0, 0, 6}, {0, 4, 0}, 0);
  quad({-3, 0, -3}, {6, 0, 0}, {0, 4, 0}, 0);
  quad({-3, 0, 3}, {0, 4, 0}, {6, 0, 0}, 0);
  b::Light l;
  l.pos[0] = -0.8;
  l.pos[1] = 2.6;
  l.pos[2] = 0.7;
  l.colour[0] = 6;
  l.colour[1] = 6;
  l.colour[2] = 5;
  l.radius = 0.1;
  l.core = 0.4;
  l.reach = 15;
  s.lights.push_back(l);
  return s;
}

struct World {
  std::vector<r::RelightDoor> doors;
  b::Scene scene = box();
  rl::Field field;
  ge::gpu::PipelineSet pipelines;
  r::TraceScene trace;
  r::Relight relight;
  r::FrameRecorder rec;
};

bool make(ge::gpu::Device& d, World& w) {
  rl::Spec spec;
  spec.mood = 0;
  spec.occlusion = 0;
  w.field = rl::build_field(w.scene, spec);
  r::create_trace_scene(d, w.trace, r::build_trace(w.scene.positions, w.scene.indices));
  r::create_relight(d, w.pipelines, w.relight, w.trace.layout);
  if (!w.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  r::set_relight_field(d, w.relight, w.field, w.scene.lights);
  w.rec.init(d, "relight-test", 4);
  return true;
}

// `frames` frames with the lamp at `level`, then each node's live bounce, three floats a node.
std::vector<float> run(ge::gpu::Device& d, World& w, float level, std::vector<b::Light> guests,
                       int frames, const r::FrameUniforms* seen = nullptr) {
  for (int f = 0; f < frames; f++) {
    w.rec.begin_frame(d);
    r::set_relight_levels(w.relight, std::vector<float>{level});
    r::prepare_relight(d, w.relight, guests, {}, seen, w.doors);
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    r::encode_relight(w.relight, w.pipelines, w.trace, w.rec, e);
    w.rec.end_frame(e);
    const wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    w.rec.after_submit(d);
  }
  const uint64_t first = uint64_t{w.relight.tiles} * 8, bytes = uint64_t{w.relight.nodes} * 8;
  wgpu::BufferDescriptor bd{};
  bd.size = bytes;
  bd.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
  wgpu::Buffer back = d.device.CreateBuffer(&bd);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  e.CopyBufferToBuffer(w.relight.live, first, back, 0, bytes);
  const wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  bool mapped = false;
  ge::gpu::wait(d, back.MapAsync(wgpu::MapMode::Read, 0, bytes, wgpu::CallbackMode::WaitAnyOnly,
                                 [&](wgpu::MapAsyncStatus s, wgpu::StringView) {
                                   mapped = s == wgpu::MapAsyncStatus::Success;
                                 }));
  std::vector<float> out;
  if (!mapped) return out;
  const auto* words = static_cast<const uint32_t*>(back.GetConstMappedRange(0, bytes));
  for (size_t n = 0; n < w.relight.nodes; n++) {
    out.push_back(r::half_to_float(static_cast<uint16_t>(words[n * 2] & 0xffffu)));
    out.push_back(r::half_to_float(static_cast<uint16_t>(words[n * 2] >> 16)));
    out.push_back(r::half_to_float(static_cast<uint16_t>(words[n * 2 + 1] & 0xffffu)));
  }
  return out;
}

// A narrow beam from the middle of the box, level, along (x, z).
b::Light beam(double x, double z) {
  b::Light l;
  l.kind = b::LightKind::spot;
  l.pos[1] = 2;
  l.dir[0] = x;
  l.dir[1] = 0;
  l.dir[2] = z;
  for (double& c : l.colour) c = 20;
  l.radius = 0.05;
  l.core = 0.3;
  l.reach = 15;
  l.cone_cos[0] = 0.98;
  l.cone_cos[1] = 0.93;
  return l;
}

double sum_of(const std::vector<float>& light) {
  double sum = 0;
  for (const float x : light) sum += std::fabs(double{x});
  return sum;
}

}  // namespace

TEST(the_live_bounce_takes_a_lamp_away_and_a_guest_gives_it_back) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  const std::vector<float> off = run(*d, w, 0, {}, 48);
  CHECK(off.size() == w.field.nodes.size() * 3);
  double had = 0, left = 0, red = 0, green = 0;
  for (size_t n = 0; n < off.size() / 3; n++) {
    for (size_t k = 0; k < 3; k++) {
      had += double{w.field.nodes[n].light[k]};
      left += std::fabs(double{w.field.nodes[n].light[k]} + double{off[n * 3 + k]});
    }
    red += double{off[n * 3]};
    green += double{off[n * 3 + 1]};
  }
  CHECK(had > 0);
  CHECK_MSG(left < had * 0.06, "the bounce left " + std::to_string(left / had) + " of itself");
  CHECK(red < green);  // more red was taken away than green: the red wall's
  // The same lamp back as a guest.
  const std::vector<float> back = run(*d, w, 0, {w.scene.lights[0]}, 48);
  double off_by = 0;
  for (const float x : back) off_by += std::fabs(double{x});
  CHECK_MSG(off_by < had * 0.08, "the guest's bounce is off by " + std::to_string(off_by / had));
  // And with no wall in sight, each asked with a fifth of the rays: the same light, near enough.
  r::FrameUniforms away{};
  for (auto& plane : away.planes) plane[3] = -1e6f;
  const std::vector<float> unseen = run(*d, w, 0, {w.scene.lights[0]}, 48, &away);
  double apart = 0;
  for (size_t i = 0; i < unseen.size(); i++)
    apart += std::fabs(double{unseen[i]} - double{back[i]});
  CHECK_MSG(apart < had * 0.05, "unseen walls bounce " + std::to_string(apart / had) + " apart");
  CHECK(d->errors.load() == 0u);
}

// A narrow beam sends round the light of the wall it falls on and no more: put out as a still lamp
// and carried back as a guest, it comes back to nothing. A bare bulb in its place sends many times
// as much.
TEST(a_beam_bounces_off_what_it_lights_alone) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  w.scene.lights[0] = beam(-1, 0);
  CHECK(make(*d, w));
  double had = 0;
  for (const auto& n : w.field.nodes)
    for (const float x : n.light) had += double{x};
  CHECK(had > 0);
  const double off_by = sum_of(run(*d, w, 0, {beam(-1, 0)}, 48));
  CHECK_MSG(off_by < had * 0.12, "the beam's bounce is off by " + std::to_string(off_by / had));
  b::Light bulb = beam(-1, 0);
  bulb.kind = b::LightKind::point;
  const double round = sum_of(run(*d, w, 0, {bulb}, 48));
  CHECK_MSG(round > had * 5, "a bulb sends only " + std::to_string(round / had) + " times it");
  CHECK(d->errors.load() == 0u);
}

// A tile out of the beam is not asked; one the beam turns on to is, the same frame. A beam that
// turns a little sends no ray but for those, and its light comes round as if it had always pointed
// where it does.
TEST(a_beam_that_turns_asks_only_the_walls_it_comes_to) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  b::Light bulb = beam(-1, 0);
  bulb.kind = b::LightKind::point;
  run(*d, w, 1, {bulb}, 1);
  const uint32_t all = w.relight.stats.guest_tiles;
  run(*d, w, 1, {}, 1);
  run(*d, w, 1, {beam(-1, 0)}, 1);
  const uint32_t lit = w.relight.stats.guest_tiles;
  CHECK_MSG(lit > 0 && lit < all / 4, std::to_string(lit) + " tiles of " + std::to_string(all));
  for (const uint32_t page : w.relight.held_views)
    CHECK(w.relight.rounds[w.relight.views[page].tile].c[0] < 0.5f);
  run(*d, w, 1, {beam(-1, 0)}, 1);
  CHECK(w.relight.stats.jobs == 0u);
  // A little turn: those it had take their means anew without a ray, those it comes to are traced.
  run(*d, w, 1, {beam(-std::cos(0.06), std::sin(0.06))}, 1);
  uint32_t kept = 0, traced = 0;
  const auto& jobs = w.relight.staged_jobs;
  for (size_t j = 0; j < jobs.size(); j += 4) {
    if ((jobs[j + 1] & r::kRelightDrop) != 0) continue;
    ((jobs[j + 1] >> 16 & 15u) == 0 ? kept : traced)++;
  }
  CHECK_MSG(kept > lit / 2 && traced < lit / 2,
            std::to_string(kept) + " kept, " + std::to_string(traced) + " traced");
  // Turned about in one frame: every tile is new, and none of those behind it is left.
  run(*d, w, 1, {beam(1, 0)}, 1);
  CHECK(w.relight.stats.guest_tiles > 0u);
  for (const uint32_t page : w.relight.held_views)
    CHECK(w.relight.rounds[w.relight.views[page].tile].c[0] > -0.5f);
  // Turned there step by step, it bounces as one that never pointed elsewhere.
  World fresh;
  CHECK(make(*d, fresh));
  for (int i = 0; i <= 60; i++) {
    const double a = i * 3.14159265358979 / 60;
    run(*d, w, 1, {beam(-std::cos(a), std::sin(a))}, 1);
  }
  const std::vector<float> turned = run(*d, w, 1, {beam(1, 0)}, 60);
  const std::vector<float> still = run(*d, fresh, 1, {beam(1, 0)}, 60);
  double apart = 0;
  for (size_t i = 0; i < still.size(); i++)
    apart += std::fabs(double{turned[i]} - double{still[i]});
  CHECK_MSG(apart < sum_of(still) * 0.05, "off by " + std::to_string(apart / sum_of(still)));
  CHECK(d->errors.load() == 0u);
}

// A lamp put out goes round over the same number of half rounds however fast the frames come: at
// 400 frames a second one frame in three runs one, at 100 each does, and the light ends the same
// but for the last half round's rounding.
TEST(fast_frames_share_the_live_bounce) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  const auto rounds = [&](float level, double rate, int frames, std::vector<float>& ends) {
    int ran = 0;
    for (int f = 0; f < frames; f++) {
      r::FrameUniforms seen{};
      seen.time[0] = static_cast<float>(1 + f / rate);
      ends = run(*d, w, level, {}, 1, &seen);
      ran += w.relight.stats.bounce ? 1 : 0;
    }
    return ran;
  };
  std::vector<float> slow, fast;
  CHECK(rounds(0.5f, 100, 60, slow) == 24);
  rounds(1, 100, 60, fast);
  CHECK(rounds(0.5f, 400, 30, fast) == 10);
  rounds(1, 100, 60, fast);
  CHECK(rounds(0.5f, 400, 90, fast) == 24);
  double all = 0, apart = 0;
  for (size_t i = 0; i < slow.size(); i++) {
    all += std::fabs(double{slow[i]});
    apart += std::fabs(double{slow[i]} - double{fast[i]});
  }
  CHECK(all > 0);
  CHECK_MSG(apart < all * 0.01, "fast frames end " + std::to_string(apart / all) + " apart");
  CHECK(d->errors.load() == 0u);
}

// The ceiling glows, and goes out: what is left in the corners is what a room gets whose ceiling
// never did.
TEST(what_glows_can_flicker) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  w.scene.tri_material[2] = w.scene.tri_material[3] = 2;
  w.scene.materials.push_back({{0, 0, 0}, {0, 0, 0}, false});
  rl::Spec spec;
  spec.occlusion = 0;
  const rl::Field dark = rl::build_field(w.scene, spec);
  CHECK(dark.glows.empty());
  const float shine[3] = {1.2f, 0.7f, 0.2f};
  std::copy_n(shine, 3, w.scene.materials[2].emit);
  CHECK(make(*d, w));
  CHECK(w.field.glows.size() == 4u);  // 6 x 6 m of it, cut at the origin
  for (const rl::Glow& g : w.field.glows) CHECK(g.material == 2u && g.centre[1] > 3.99f);
  r::set_relight_glows(w.relight, std::vector<float>(w.field.glows.size(), 0.0f));
  const std::vector<float> off = run(*d, w, 1, {}, 48);
  CHECK(off.size() == dark.nodes.size() * 3);
  double had = 0, wrong = 0;
  for (size_t i = 0; i < off.size(); i++) {
    const double lit = double{w.field.nodes[i / 3].light[i % 3]},
                 want = double{dark.nodes[i / 3].light[i % 3]};
    had += lit - want;
    wrong += std::fabs(lit + double{off[i]} - want);
  }
  CHECK(had > 0);
  CHECK_MSG(wrong < had * 0.06, "the glow put out left " + std::to_string(wrong / had) + " wrong");
  r::set_relight_glows(w.relight, {});
  double rest = 0;
  for (const float x : run(*d, w, 1, {}, 48)) rest += std::fabs(double{x});
  CHECK_MSG(rest < had * 0.02, "the glow lit again is off by " + std::to_string(rest / had));
  CHECK(d->errors.load() == 0u);
}

// Another sky over an open box: what the field is off by at the corners is what it would have held
// had it been built under that sky, and nothing once the old one is back.
TEST(the_sky_can_change) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  w.scene.tri_material[2] = w.scene.tri_material[3] = 2;  // the lid is open
  w.scene.materials.push_back({{0, 0, 0}, {0, 0, 0}, true});
  b::SkyDome noon, dusk;
  for (size_t p = 0; p < noon.light.size(); p++) {
    const auto n = static_cast<float>(p);
    noon.light[p] = {0.6f, 0.8f, 1.2f};
    dusk.light[p] = {0.1f + n * 0.03f, 0.1f, 0.05f};
  }
  rl::Spec spec;
  spec.occlusion = 0;
  w.scene.dome = dusk;
  const rl::Field late = rl::build_field(w.scene, spec);
  w.scene.dome = noon;
  CHECK(make(*d, w));
  r::set_relight_sky(w.relight, dusk);
  const std::vector<float> now = run(*d, w, 1, {}, 48);
  CHECK(now.size() == late.nodes.size() * 3);
  double moved = 0, wrong = 0;
  for (size_t i = 0; i < now.size(); i++) {
    const double was = double{w.field.nodes[i / 3].light[i % 3]},
                 want = double{late.nodes[i / 3].light[i % 3]};
    moved += std::fabs(want - was);
    wrong += std::fabs(was + double{now[i]} - want);
  }
  CHECK(moved > 0);
  CHECK_MSG(wrong < moved * 0.06, "dusk is " + std::to_string(wrong / moved) + " wrong");
  r::set_relight_sky(w.relight, noon);
  double rest = 0;
  for (const float x : run(*d, w, 1, {}, 48)) rest += std::fabs(double{x});
  CHECK_MSG(rest < moved * 0.02, "noon again is off by " + std::to_string(rest / moved));
  CHECK(d->errors.load() == 0u);
}

// A door between two rooms shuts: the corners come to what they would hold had the doorway been
// walled up, with the lamp behind it on or half down; ajar they hold something between; open again
// the light is back.
TEST(a_shut_door_holds_the_bounce_back) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  w.scene = ge::test::two_rooms(false);
  w.scene.doors.push_back(ge::test::kDoorway);
  CHECK(make(*d, w));
  rl::Spec spec;
  spec.occlusion = 0;
  const b::Scene walled_up = ge::test::two_rooms(true);
  const rl::Field walled = rl::build_field(walled_up, spec);
  // What a corner of the dark room, off the doorway, holds with the doorway walled up; by place.
  const auto dark = [&](const rl::Node& n) { return n.p[0] > 0.3f && std::fabs(n.p[2]) < 1.9f; };
  double had = 0, want = 0;
  for (const rl::Node& n : w.field.nodes) had += dark(n) ? double{n.light[1]} : 0;
  for (const rl::Node& n : walled.nodes) want += dark(n) ? double{n.light[1]} : 0;
  // The corners under the wall between stand in both rooms: a little is left even so.
  CHECK_MSG(want < had * 0.1, "walled up it holds " + std::to_string(want / had));
  const auto held = [&](float level, int frames) {
    const std::vector<float> now = run(*d, w, level, {}, frames);
    double sum = 0, lamp_side = 0;
    for (size_t n = 0; n < w.field.nodes.size(); n++) {
      const double light = double{w.field.nodes[n].light[1]} + double{now[n * 3 + 1]};
      if (dark(w.field.nodes[n])) sum += std::fabs(light);
      if (w.field.nodes[n].p[0] < -0.3f) lamp_side += light;
    }
    return std::pair{sum / had, lamp_side};
  };
  const b::DoorBox& at = ge::test::kDoorway;
  r::RelightDoor door;
  std::copy_n(at.low, 3, door.low);
  std::copy_n(at.high, 3, door.high);
  double lamp_open = 0, lamp_walled = 0;
  for (const rl::Node& n : w.field.nodes) lamp_open += n.p[0] < -0.3f ? double{n.light[1]} : 0;
  for (const rl::Node& n : walled.nodes) lamp_walled += n.p[0] < -0.3f ? double{n.light[1]} : 0;
  w.doors = {door};
  const auto shut = held(1, 48);
  CHECK_MSG(near(shut.first, want / had, 0.03), "behind the shut door " +
                                                    std::to_string(shut.first) + ", walled up " +
                                                    std::to_string(want / had));
  // Before it the doorway's own jambs still shine: between the two.
  CHECK_MSG(shut.second < lamp_open && shut.second > lamp_walled * 0.98,
            "before it " + std::to_string(shut.second) + ", open " + std::to_string(lamp_open) +
                ", walled up " + std::to_string(lamp_walled));
  const double half = held(0.5f, 48).first;
  CHECK_MSG(near(half, 0.5 * want / had, 0.03),
            "a lamp half down shines through the shut door: " + std::to_string(half));
  w.doors[0].low[1] += 1.1f;  // half way up
  w.doors[0].high[1] += 1.1f;
  const double ajar = held(1, 48).first;
  CHECK_MSG(ajar > 0.3 && ajar < 0.7, "half open it holds " + std::to_string(ajar));
  w.doors.clear();
  // What the last rounds would still bring is let lie, and a scene at rest shows the field itself.
  const double back = held(1, 48).first;
  CHECK_MSG(near(back, 1, 0.03), "open again it holds " + std::to_string(back));
  CHECK(d->errors.load() == 0u);
}

// A guest that stands still is traced once, one that goes a little no more, one that goes far
// again; when it has gone its tiles are let go in one frame.
TEST(a_guest_that_stands_still_is_not_traced_again) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  b::Light rocket = w.scene.lights[0];
  run(*d, w, 1, {rocket}, 1);
  const uint32_t lit = w.relight.stats.guest_tiles;
  CHECK(lit > 100);
  CHECK(w.relight.stats.jobs == lit);
  rocket.colour[0] *= 0.5;  // dimmer, but as near
  run(*d, w, 1, {rocket}, 1);
  CHECK(w.relight.stats.guest_tiles == lit);
  CHECK(w.relight.stats.jobs == 0u);
  rocket.pos[0] += 0.03;
  run(*d, w, 1, {rocket}, 1);
  CHECK(w.relight.stats.jobs < lit / 2);
  rocket.pos[0] += 0.6;
  run(*d, w, 1, {rocket}, 1);
  CHECK(w.relight.stats.jobs == w.relight.stats.guest_tiles);
  // Another beside it, handed over first: the first keeps its place and its views.
  b::Light blast = rocket;
  blast.pos[0] = 2;
  blast.pos[2] = -2;
  run(*d, w, 1, {blast, rocket}, 1);
  CHECK(w.relight.guest[0].here && w.relight.guest[1].here);
  CHECK(w.relight.guest[0].of == 1u && w.relight.guest[1].of == 1u);
  run(*d, w, 1, {}, 1);
  CHECK(w.relight.stats.guest_tiles == 0u);
  CHECK(w.relight.stats.jobs >= lit / 2);
  CHECK(w.relight.held_views.empty());
  run(*d, w, 1, {}, 1);
  CHECK(w.relight.stats.jobs == 0u);
  CHECK(d->errors.load() == 0u);
}

// A frame drawn before the first world has its field: nothing to light, and nothing to fall over.
TEST(before_a_field_there_is_nothing_to_prepare) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  r::create_trace_scene(*d, w.trace, r::build_trace(w.scene.positions, w.scene.indices));
  r::create_relight(*d, w.pipelines, w.relight, w.trace.layout);
  CHECK(w.pipelines.finish(*d));
  ge::gpu::end_load(*d);
  r::RelightFigure f;
  f.radius = 0.9f;
  r::prepare_relight(*d, w.relight, {}, std::vector<r::RelightFigure>{f});
  CHECK(w.relight.pairs.empty());
}

TEST(a_pair_holds_its_figure_in_its_tile) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  r::RelightFigure f;
  f.centre[0] = 1;
  f.centre[1] = 1;
  f.centre[2] = -1;
  f.radius = 0.9f;
  rl::BodyLight dark;
  r::RelightFigure unseen = f;
  unseen.light = &dark;
  const std::vector<r::RelightFigure> both = {f, unseen};
  r::prepare_relight(*d, w.relight, {}, both);
  CHECK(w.relight.pairs.size() == 1);
  if (w.relight.pairs.size() != 1) return;
  const r::RelightPair& p = w.relight.pairs[0];
  CHECK(p.figure == 0u);
  auto through = [&](const float at[3], float out[3]) {
    float c[4];
    for (int row = 0; row < 4; row++)
      c[row] = p.view[row] * at[0] + p.view[4 + row] * at[1] + p.view[8 + row] * at[2] +
               p.view[12 + row];
    for (int k = 0; k < 3; k++) out[k] = c[k] / c[3];
  };
  float mid[3];
  through(f.centre, mid);
  CHECK(near(mid[0], 0.0, 1e-4));
  CHECK(near(mid[1], 0.0, 1e-4));
  // Every point of its round is in the tile and between its near and far side.
  for (int i = 0; i < 6; i++) {
    float at[3] = {f.centre[0], f.centre[1], f.centre[2]}, on[3];
    at[i / 2] += (i & 1) != 0 ? -f.radius : f.radius;
    through(at, on);
    CHECK(std::fabs(on[0]) <= 1 && std::fabs(on[1]) <= 1);
    CHECK(on[2] >= -1e-4f && on[2] <= 1.0001f);
  }
}

// A figure stands between the lamp and another: the second is dark, and lit as if it stood alone
// where it takes no shadow from the figures.
// A gun's flash 0.65 m from the middle of a player whose round is 1 m: it throws his shadow, his
// head and feet in the tile. From within his body a lamp throws none.
TEST(a_lamp_inside_a_figures_round_casts_until_it_is_in_the_body) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  const auto pairs = [&](double off) {
    b::Light flash;
    flash.pos[0] = 1 + off;
    flash.pos[1] = 1;
    flash.pos[2] = -1;
    for (double& c : flash.colour) c = 20;
    flash.reach = 5;
    r::RelightFigure f;
    f.centre[0] = 1, f.centre[1] = 1, f.centre[2] = -1;
    f.radius = 1;
    w.rec.begin_frame(*d);
    r::prepare_relight(*d, w.relight, std::vector<b::Light>{flash},
                       std::vector<r::RelightFigure>{f});
    std::vector<r::RelightPair> of;
    for (const r::RelightPair& p : w.relight.pairs)
      if (std::fabs(double{p.eye[0]} - flash.pos[0]) < 1e-4) of.push_back(p);
    return of;
  };
  CHECK(pairs(0.1).empty());
  const std::vector<r::RelightPair> flash = pairs(0.65);
  CHECK(flash.size() == 1);
  if (flash.size() != 1) return;
  for (const float up : {-0.95f, 0.0f, 0.95f}) {
    const float at[3] = {1, 1 + up, -1};
    float c[4];
    for (size_t row = 0; row < 4; row++)
      c[row] = flash[0].view[row] * at[0] + flash[0].view[4 + row] * at[1] +
               flash[0].view[8 + row] * at[2] + flash[0].view[12 + row];
    CHECK(c[3] > 0 && std::fabs(c[0]) < c[3] && std::fabs(c[1]) < c[3]);
    CHECK(c[2] > 0 && c[2] < c[3]);
  }
}

TEST(a_figure_behind_another_is_dark_unless_it_takes_no_shadow) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  const double* lamp = w.scene.lights[0].pos;
  rl::BodyLight light;
  light.lamp[0] = 0;
  for (float& s : light.seen[0]) s = 1;
  std::vector<r::RelightFigure> two(2);
  for (size_t k = 0; k < 3; k++) {
    const double way = std::vector<double>{1.2, -1.2, -0.6}[k];
    two[0].centre[k] = static_cast<float>(lamp[k] + way * 0.7);
    two[1].centre[k] = static_cast<float>(lamp[k] + way * 1.4);
  }
  two[0].radius = 0.35f;
  two[1].radius = 0.1f;
  for (r::RelightFigure& f : two) f.light = &light;

  const wgpu::ShaderModule module =
      ge::gpu::create_shader(*d, ge::wgsl::render_relight_figure, "relight-figure-test");
  wgpu::DepthStencilState depth{};
  depth.format = wgpu::TextureFormat::Depth32Float;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Less;
  wgpu::RenderPipelineDescriptor fill{};
  fill.label = "relight-figure-test.fill";
  fill.layout = r::make_pipeline_layout(*d, "relight-figure-test.fill", {});
  fill.vertex.module = module;
  fill.vertex.entryPoint = "vs_fill";
  fill.depthStencil = &depth;
  const wgpu::RenderPipeline p_fill = d->device.CreateRenderPipeline(&fill);

  const wgpu::BindGroupLayout none =
      r::make_layout(*d, "relight-figure-test.none", {}, wgpu::ShaderStage::Fragment);
  const wgpu::BindGroup none_group = r::make_group(*d, "relight-figure-test.none", none, {});
  const wgpu::ConstantEntry at[3] = {{.key = "at_x", .value = double{two[1].centre[0]}},
                                     {.key = "at_y", .value = double{two[1].centre[1]}},
                                     {.key = "at_z", .value = double{two[1].centre[2]}}};
  wgpu::ColorTargetState colour{};
  colour.format = wgpu::TextureFormat::RGBA32Float;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_face";
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor face{};
  face.label = "relight-figure-test.face";
  face.layout =
      r::make_pipeline_layout(*d, "relight-figure-test.face", {none, none, none, w.relight.layout});
  face.vertex.module = module;
  face.vertex.entryPoint = "vs_face";
  face.vertex.constantCount = 3;
  face.vertex.constants = at;
  face.fragment = &fragment;
  const wgpu::RenderPipeline p_face = d->device.CreateRenderPipeline(&face);

  wgpu::TextureDescriptor td{};
  td.size = {8, 8, 1};
  td.format = colour.format;
  td.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
  const wgpu::Texture out = d->device.CreateTexture(&td);
  wgpu::BufferDescriptor bd{};
  bd.size = uint64_t{256} * 8;
  bd.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;

  // The light on the second figure's face, the first drawn into its tile or left out.
  const auto lit = [&](bool before, bool shaded) {
    two[1].shaded = shaded;
    w.rec.begin_frame(*d);
    r::set_relight_levels(w.relight, std::vector<float>{1});
    r::prepare_relight(*d, w.relight, {}, two);
    wgpu::CommandEncoder e = d->device.CreateCommandEncoder();
    wgpu::RenderPassEncoder pass = r::open_relight_shades(w.relight, w.rec, e);
    pass.SetPipeline(p_fill);
    bool cast = false;
    for (const r::RelightPair& p : w.relight.pairs) {
      if (p.figure != 0 || !before) continue;
      const auto side = static_cast<float>(p.side);
      pass.SetViewport(static_cast<float>(p.x), static_cast<float>(p.y), side, side, 0, 1);
      pass.Draw(3);
      cast = true;
    }
    pass.End();
    CHECK(cast == before);
    wgpu::RenderPassColorAttachment to{};
    to.view = out.CreateView();
    to.loadOp = wgpu::LoadOp::Clear;
    to.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &to;
    pass = e.BeginRenderPass(&desc);
    pass.SetPipeline(p_face);
    for (uint32_t g = 0; g < 3; g++) pass.SetBindGroup(g, none_group);
    pass.SetBindGroup(3, w.relight.group);
    pass.Draw(3, 1, 0, 1);
    pass.End();
    const wgpu::Buffer back = d->device.CreateBuffer(&bd);
    wgpu::TexelCopyTextureInfo from{};
    from.texture = out;
    wgpu::TexelCopyBufferInfo into{};
    into.buffer = back;
    into.layout.bytesPerRow = 256;
    into.layout.rowsPerImage = 8;
    e.CopyTextureToBuffer(&from, &into, &td.size);
    w.rec.end_frame(e);
    const wgpu::CommandBuffer c = e.Finish();
    d->queue.Submit(1, &c);
    w.rec.after_submit(*d);
    bool mapped = false;
    ge::gpu::wait(*d,
                  back.MapAsync(wgpu::MapMode::Read, 0, bd.size, wgpu::CallbackMode::WaitAnyOnly,
                                [&](wgpu::MapAsyncStatus s, wgpu::StringView) {
                                  mapped = s == wgpu::MapAsyncStatus::Success;
                                }));
    if (!mapped) return -1.0;
    const auto* px = static_cast<const float*>(back.GetConstMappedRange(0, bd.size));
    return double{px[4 * 64 + 4 * 4]};  // the middle's red
  };
  for (const float round : {0.35f, 1.5f}) {  // the lamp outside the first's round, and inside it
    two[0].radius = round;
    const double alone = lit(false, true), dark = lit(true, true), free = lit(true, false);
    CHECK_MSG(alone > 0.5, "alone it holds " + std::to_string(alone));
    CHECK_MSG(dark < alone * 0.01, "behind the other it holds " + std::to_string(dark));
    CHECK_MSG(near(free, alone, alone * 1e-4), "unshaded it holds " + std::to_string(free));
  }
  CHECK(d->errors.load() == 0u);
}

TEST(a_lamp_asks_the_doors_in_its_reach) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  // The last word of the lamp's record, from bit 16: its square of ways, 0 when no door is near.
  auto asked = [&](const std::vector<r::RelightDoor>& doors) {
    r::prepare_relight(*d, w.relight, {}, {}, nullptr, doors);
    uint32_t word = 0;
    std::memcpy(&word, w.relight.staged_lamps.data() + 60, 4);
    return word >> 16 != 0 ? 1u : 0u;
  };
  const r::RelightDoor beside{{1, 0, -1}, {1.2f, 2, 1}}, far_off{{500, 0, -1}, {501, 2, 1}},
      round_it{{-2, 2, 0}, {1, 3, 1}};
  CHECK(asked({}) == 0u);
  CHECK(asked({beside}) == 1u);
  CHECK(asked({beside, round_it}) == 1u);  // the lamp hangs in the second
  CHECK(asked({round_it, far_off}) == 0u);
  CHECK(asked(std::vector<r::RelightDoor>(400, beside)) == 1u);
}

TEST(a_flame_that_stirs_moves_its_shadows_eye_and_nothing_else) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  r::RelightFigure f;
  f.centre[0] = 1;
  f.centre[1] = 1;
  f.centre[2] = -1;
  f.radius = 0.9f;
  const std::vector<r::RelightFigure> one = {f};
  r::prepare_relight(*d, w.relight, {}, one);
  CHECK(w.relight.pairs.size() == 1);
  if (w.relight.pairs.size() != 1) return;
  const r::RelightPair still = w.relight.pairs[0];
  const std::vector<uint8_t> info = w.relight.staged_info, lamps = w.relight.staged_lamps;
  const std::vector<uint32_t> ways = w.relight.staged_ways;

  // Every flame at rest is as if none was told of.
  const std::vector<std::array<float, 3>> rest = {{0, 0, 0}};
  r::set_relight_sway(w.relight, rest);
  r::prepare_relight(*d, w.relight, {}, one);
  CHECK(w.relight.staged_info == info);
  CHECK(w.relight.staged_ways == ways);

  const std::vector<std::array<float, 3>> off = {{0.03f, -0.01f, 0.02f}};
  r::set_relight_sway(w.relight, off);
  r::prepare_relight(*d, w.relight, {}, one);
  CHECK(w.relight.pairs.size() == 1);
  for (size_t k = 0; k < 3; k++)
    CHECK(near(w.relight.pairs[0].eye[k], double{still.eye[k]} + double{off[0][k]}, 1e-6));
  CHECK(w.relight.staged_lamps == lamps);  // the light falls from where it did
  CHECK(!w.relight.changed);               // and nothing goes round again
  for (size_t i = 0; i < ways.size(); i++) CHECK((w.relight.staged_ways[i] & ways[i]) == ways[i]);

  r::set_relight_sway(w.relight, {});
  r::prepare_relight(*d, w.relight, {}, one);
  CHECK(w.relight.staged_info == info);
}

TEST(a_spot_that_looks_past_a_figure_casts_no_shadow_of_him) {
  auto d = ge::test::test_device();
  if (!d) return;
  World w;
  CHECK(make(*d, w));
  r::RelightFigure f;
  f.centre[0] = 1;
  f.centre[1] = 1;
  f.centre[2] = -1;
  f.radius = 0.5f;
  const std::vector<r::RelightFigure> one = {f};
  b::Light spot = w.scene.lights[0];
  spot.kind = b::LightKind::spot;
  spot.pos[0] = 1;
  spot.pos[1] = 3;
  spot.pos[2] = -1;
  spot.dir[0] = spot.dir[2] = 0;
  spot.dir[1] = -1;
  const std::vector<b::Light> at_him = {spot};
  r::prepare_relight(*d, w.relight, at_him, one);
  const size_t both = w.relight.pairs.size();
  spot.dir[1] = 1;
  const std::vector<b::Light> past_him = {spot};
  w.relight.holds.clear();  // no shadow of the last frame's to fade
  r::prepare_relight(*d, w.relight, past_him, one);
  CHECK(w.relight.pairs.size() + 1 == both);
}
