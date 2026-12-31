// The marks, rings and streaks of hits as meshes (gpu_rtcw_hits.hpp).
//
// ge:summary Marks cut, kept and faded; the level asked for a hit's traces; rings and streaks
// ge:keywords rtcw return-to-castle-wolfenstein marks decals ripple tracer cut_mark
// ge:skill render
// ge:test tests/rtcw_hits_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_hits.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_mark.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::bsp::app;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

constexpr size_t kMostPoints = 4096;
constexpr uint32_t kFlats = 192;  // rings and streaks on a frame
// The corners go round clockwise seen from above; a front face is the other way about.
constexpr uint32_t kFlatFaces[6] = {0, 2, 1, 0, 3, 2};
constexpr float kFlatSt[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};

constexpr std::array<std::string_view, kRtcwMarkKinds> kMarkPictures = {"gfx/damage/bullet_mrk",
                                                                        "gfx/damage/metal_mrk",
                                                                        "gfx/damage/wood_mrk",
                                                                        "gfx/damage/ceramic_mrk",
                                                                        "gfx/damage/glass_mrk",
                                                                        "gfx/damage/burn_med_mrk",
                                                                        "lightningHitWall",
                                                                        "blood_dot1",
                                                                        "blood_dot2",
                                                                        "blood_dot3",
                                                                        "blood_dot4",
                                                                        "blood_dot5"};

int32_t life_of(const RtcwHits& hits, RtcwMarkKind kind) {
  if (kind == RtcwMarkKind::kShock) return 300;
  if (kind >= RtcwMarkKind::kBlood) return hits.effects.stains_s * 1000;
  return rtcw_mark_ms(hits.effects, hits.release);
}

void put_flat(const g3::MeshList::Open& open, const float (&corners)[4][3],
              const float (&faces)[3]) {
  for (size_t v = 0; v < 4; ++v) {
    ba::SceneVertex& to = open.vertices[v];
    to = {};
    std::copy_n(corners[v], 3, to.pos);
    std::copy_n(faces, 3, to.nrm);
    std::copy_n(kFlatSt[v], 2, to.st);
    std::fill_n(to.rgba, 4, uint8_t{255});
  }
  std::copy_n(kFlatFaces, 6, open.indices.begin());
}

}  // namespace

void put_rtcw_flat(const g3::MeshList::Open& open, const std::array<float, 3>& at, float half) {
  constexpr float kCorner[4][2] = {{-1, -1}, {-1, 1}, {1, 1}, {1, -1}};
  float corners[4][3];
  for (size_t v = 0; v < 4; ++v) {
    for (size_t i = 0; i < 2; ++i) corners[v][i] = at[i] + kCorner[v][i] * half;
    corners[v][2] = at[2];
  }
  put_flat(open, corners, {0, 0, 1});
}

size_t rtcw_cut_corners(const ge::bsp::MarkCut& cut) {
  size_t corners = 0;
  for (const ge::bsp::MarkPiece& p : cut.pieces) corners += size_t{3} * (p.count - 2);
  return corners;
}

void put_rtcw_cut(const g3::MeshList::Open& open, const ge::bsp::MarkCut& cut,
                  const float (&way)[3], const uint8_t (&rgba)[4], uint32_t* vertex,
                  size_t* corner) {
  for (const ge::bsp::MarkPiece& p : cut.pieces)
    for (uint32_t n = 2; n < p.count; ++n)
      for (const uint32_t at : {p.first, p.first + n - 1, p.first + n})
        open.indices[(*corner)++] = *vertex + at;
  for (const ge::bsp::MarkPoint& p : cut.points) {
    ba::SceneVertex& to = open.vertices[(*vertex)++];
    to = {};
    std::copy_n(p.pos, 3, to.pos);
    std::copy_n(way, 3, to.nrm);
    to.st[0] = p.s, to.st[1] = p.t;
    std::copy_n(rgba, 4, to.rgba);
  }
}

void RtcwHitsDrawn::read(const ThingsRead& r) {
  if (!r.figures.empty() && r.figures[0] == "multi") hits_.release = gc::RtcwRelease::kMulti;
  const auto material = [&r](std::string_view name) {
    return ba::add_entity_material(*r.scene, *r.book, *r.pictures, std::string(name));
  };
  for (size_t i = 0; i < kRtcwMarkKinds; ++i) mark_materials_[i] = material(kMarkPictures[i]);
  ring_material_ = material("wakeAnim");
  slick_material_ = material("oilSlick");
  streak_material_ = material("gfx/misc/tracer");
}

ba::MeshRoom RtcwHitsDrawn::room() {
  constexpr auto kPoints = static_cast<uint32_t>(kMostPoints);
  return {static_cast<uint32_t>(kRtcwMarkKinds) + kFlats, kPoints + kFlats * 4,
          kPoints * 3 + kFlats * 6, 0};
}

void RtcwHitsDrawn::press(const RtcwMarkAsked& asked, const ge::bsp::Map& map, int32_t now_ms) {
  if (life_of(hits_, asked.kind) <= 0) return;
  Mark mark;
  mark.kind = asked.kind;
  mark.since_ms = now_ms;
  std::copy_n(asked.way, 3, mark.way);
  if (cut_rtcw_mark(map, asked.at, asked.way, asked.turn, asked.half, &mark.cut) == 0) return;
  points_ += mark.cut.points.size();
  marks_.push_back(std::move(mark));
}

void RtcwHitsDrawn::spend(std::span<const RtcwShooter> shooters, const RtcwTracer& tracer,
                          RtcwTrails& trails, int32_t now_ms, ge::core::Rng& dice) {
  const auto wet = [&](const float(&at)[3]) {
    return (tracer.contents(at) & gc::kRtcwMaskWater) != 0;
  };
  spend_rtcw_cases(hits_, trails, shooters, wet, now_ms, dice);
}

void RtcwHitsDrawn::step(const RtcwScene& scene, std::span<const RtcwSceneHit> told,
                         const ge::bsp::Map& map, const RtcwTracer& tracer,
                         std::span<const RtcwMuzzle> muzzles,
                         const std::function<bool(int32_t, RtcwHitBody*)>& body, RtcwTrails& trails,
                         ge::core::Rng& dice, const RtcwGlowEye& eye) {
  const bool single = hits_.release == gc::RtcwRelease::kSingle;
  RtcwHitWorld world;
  world.trace = [&](const float(&from)[3], const float(&to)[3], bool water) {
    constexpr float kPoint[3] = {};
    const ge::bsp::Trace met = tracer.trace(
        from, to, kPoint, kPoint, water ? gc::kRtcwMaskWater : gc::rtcw_mask_shot(single));
    RtcwHitTrace out{.fraction = met.fraction, .surface = met.flags, .inside = met.start_solid};
    std::copy_n(met.end, 3, out.end);
    if (met.fraction < 1) std::copy_n(met.plane.n, 3, out.normal);
    return out;
  };
  world.wet = [&](const float(&at)[3]) { return (tracer.contents(at) & gc::kRtcwMaskWater) != 0; };
  world.muzzle = [&](int32_t entity, float(*at)[3]) {
    for (const RtcwMuzzle& m : muzzles)
      if (m.entity == entity) return std::copy_n(m.at, 3, *at), true;
    return false;
  };
  world.body = body;
  std::copy_n(eye.at, 3, world.eye);
  world.head = scene.head;

  const int32_t now = scene.time_ms;
  if (now < hits_.now_ms) marks_.clear();
  step_rtcw_hits(hits_, trails, told, world, now, dice);
  step_rtcw_wrecks(hits_, trails, scene.wrecks, now, dice);
  for (const RtcwMarkAsked& asked : hits_.marks) press(asked, map, now);
  for (const RtcwEffectSound& heard : hits_.sounds) rtcw_say(heard);
  if (hits_.struck > 0) {
    const RtcwHead& head = scene.head;
    rtcw_say(RtcwEffectSound{.name = "sound/world/debris_hit.wav",
                             .at = {head.least[0], head.least[1], head.least[2]},
                             .entity = head.entity});
    for (int32_t n = 0; n < hits_.struck; ++n)
      rtcw_effects_told().hurt(
          {.whom = head.entity, .by = gc::kRtcwEntityWorld, .what = RtcwEffectBlow::kStone});
  }
  std::erase_if(marks_, [&](const Mark& m) { return now - m.since_ms >= life_of(hits_, m.kind); });
  points_ = 0;
  for (const Mark& m : marks_) points_ += m.cut.points.size();
  size_t gone = 0;
  while (gone < marks_.size() && points_ > kMostPoints) points_ -= marks_[gone++].cut.points.size();
  marks_.erase(marks_.begin(), marks_.begin() + static_cast<std::ptrdiff_t>(gone));
}

void RtcwHitsDrawn::add_marks(g3::MeshList& list, int32_t now_ms) const {
  for (size_t kind = 0; kind < kRtcwMarkKinds; ++kind) {
    const int32_t life = life_of(hits_, static_cast<RtcwMarkKind>(kind));
    size_t points = 0, corners = 0;
    for (const Mark& m : marks_) {
      if (static_cast<size_t>(m.kind) != kind) continue;
      points += m.cut.points.size();
      corners += rtcw_cut_corners(m.cut);
    }
    if (points == 0 || mark_materials_[kind] == g3::kNoMaterial) continue;
    ba::PlacedMesh mesh;
    mesh.material = mark_materials_[kind];
    const g3::MeshList::Open open =
        list.add(mesh, static_cast<uint32_t>(points), static_cast<uint32_t>(corners));
    uint32_t vertex = 0;
    size_t corner = 0;
    for (const Mark& m : marks_) {
      if (static_cast<size_t>(m.kind) != kind) continue;
      const float left = std::min(
          1.0f, 2 * static_cast<float>(life - (now_ms - m.since_ms)) / static_cast<float>(life));
      const auto faded = static_cast<uint8_t>(std::max(0.0f, left) * 255);
      const bool burn = m.kind == RtcwMarkKind::kBurn;  // it darkens by its colour
      constexpr uint8_t kDim = 51;
      const uint8_t full = m.kind == RtcwMarkKind::kShock ? kDim : uint8_t{255};
      const uint8_t grey = burn ? faded : full, solid = burn ? uint8_t{255} : faded;
      put_rtcw_cut(open, m.cut, m.way, {grey, grey, grey, solid}, &vertex, &corner);
    }
  }
}

void RtcwHitsDrawn::add_flying(g3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms) const {
  uint32_t room = kFlats;
  if (ring_material_ != g3::kNoMaterial)
    for (const RtcwRing& ring : hits_.rings) {
      if (room == 0) return;
      --room;
      ba::PlacedMesh mesh;
      mesh.material = ring_material_;
      mesh.clock_from = eye.seconds - static_cast<float>(now_ms - ring.since_ms) * 0.001f;
      const g3::MeshList::Open open = list.add(mesh, 4, 6);
      put_rtcw_flat(open, {ring.at[0], ring.at[1], ring.at[2]}, ring.half);
      const float left =
          1 - static_cast<float>(now_ms - ring.since_ms) / static_cast<float>(ring.for_ms);
      for (ba::SceneVertex& v : open.vertices)
        v.rgba[3] = static_cast<uint8_t>(std::clamp(left, 0.0f, 1.0f) * 255);
    }
  if (slick_material_ != g3::kNoMaterial && hits_.effects.particles)
    for (const RtcwSlick& slick : hits_.slicks) {
      if (room == 0) return;
      --room;
      float corners[4][3];
      rtcw_slick_corners(slick, now_ms, corners);
      ba::PlacedMesh mesh;
      mesh.material = slick_material_;
      const g3::MeshList::Open open = list.add(mesh, 4, 6);
      put_flat(open, corners, {0, 0, 1});
      for (ba::SceneVertex& v : open.vertices)
        std::fill_n(v.rgba, 3, uint8_t{127}), v.rgba[3] = 255;
    }
  if (streak_material_ == g3::kNoMaterial) return;
  const float faces[3] = {-eye.axes[0][0], -eye.axes[0][1], -eye.axes[0][2]};
  for (const RtcwStreak& streak : hits_.streaks) {
    if (room == 0) return;
    --room;
    ba::PlacedMesh mesh;
    mesh.material = streak_material_;
    float corners[4][3];
    rtcw_streak_corners(streak, eye, now_ms, corners);
    put_flat(list.add(mesh, 4, 6), corners, faces);
  }
}

}  // namespace shooters_edge::client
