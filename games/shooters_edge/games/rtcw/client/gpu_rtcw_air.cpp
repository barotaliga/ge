// Smoke, flames, ribbons and lightning as flat meshes (gpu_rtcw_air.hpp).
//
// ge:summary Puffs and ribbons sorted by material and written as quads; fire and bolts traced
// ge:keywords rtcw return-to-castle-wolfenstein smoke flames ribbons lightning quads materials
// ge:skill render
// ge:test tests/rtcw_flames_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_air.hpp"

#include <algorithm>
#include <bit>
#include <iterator>
#include <string>

#include "gen3/figure.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_surfaces.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::bsp::app;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

constexpr uint32_t kPuffs = kRtcwMostPuffs;
constexpr uint32_t kRibbonPieces = 2048;  // lengths of every ribbon

constexpr uint32_t kFlatFaces[6] = {0, 1, 2, 0, 2, 3};
constexpr float kFlatSt[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};

// A number of a puff's own, the same for as long as it lasts.
uint32_t mixed(const RtcwPuff& p) {
  uint32_t n = static_cast<uint32_t>(p.from_ms);
  for (const float c : p.at) n = (n ^ std::bit_cast<uint32_t>(c)) * 2654435761U;
  return n >> 8;
}

}  // namespace

void put_rtcw_flat(const g3::MeshList::Open& open, size_t at, const float (&corners)[4][3],
                   const RtcwGlowEye& eye) {
  for (size_t v = 0; v < 4; ++v) {
    ba::SceneVertex& to = open.vertices[at + v];
    to = {};
    std::copy_n(corners[v], 3, to.pos);
    std::copy_n(kFlatSt[v], 2, to.st);
    for (size_t i = 0; i < 3; ++i) to.nrm[i] = -eye.axes[0][i];
  }
  for (size_t i = 0; i < 6; ++i)
    open.indices[at / 4 * 6 + i] = static_cast<uint32_t>(at) + kFlatFaces[i];
}

void RtcwAirDrawn::read(const ThingsRead& r, gc::RtcwRelease release) {
  release_ = release;
  flames_.fire.laws = gc::rtcw_fire_laws(release);
  const auto material = [&r](std::string_view name) {
    return ba::add_entity_material(*r.scene, *r.book, *r.pictures, name);
  };
  ribbon_materials_ = {material("smokeTrail"), material("sparkParticle"), material("bloodTrail"),
                       material("flamethrowerFireStream")};
  ribbon_materials_[static_cast<size_t>(RtcwRibbonLook::kBolt)] = material("lightningBolt");
  ribbon_materials_[static_cast<size_t>(RtcwRibbonLook::kRail)] = material("railCore");
  ribbon_materials_[static_cast<size_t>(RtcwRibbonLook::kSpirit)] = material("zombieSpiritTrail");
  for (const std::string& name : rtcw_puff_pictures()) puff_materials_.push_back(material(name));
  flame_materials_ = puff_materials_.size();
  for (const std::string& name : rtcw_flame_pictures()) puff_materials_.push_back(material(name));
  snow_materials_ = puff_materials_.size();
  for (const std::string_view name : {"snow_tri", "waterBubble"})
    puff_materials_.push_back(material(name));
}

ba::MeshRoom RtcwAirDrawn::room() {
  const auto meshes = static_cast<uint32_t>(rtcw_puff_pictures().size() +
                                            rtcw_flame_pictures().size() + 2 + kRtcwRibbonLooks);
  return {meshes, (kPuffs + kRibbonPieces) * 4, (kPuffs + kRibbonPieces) * 6, 0};
}

void RtcwAirDrawn::begin() {
  nozzles.clear();
  sources.clear();
  burning.clear();
  burning_pieces.clear();
  lines = {};
}

void RtcwAirDrawn::step_flames(const RtcwScene& scene, const RtcwTracer& tracer,
                               const RtcwGlowEye& eye, bool classic) {
  std::ranges::copy(scene.flames, std::back_inserter(nozzles));
  std::erase_if(nozzles, [&tracer](const RtcwNozzle& n) {
    return (tracer.contents(n.at.data()) & gc::kRtcwMaskWater) != 0;
  });
  const auto sweep = [&](const std::array<float, 3>& from, const std::array<float, 3>& to,
                         int32_t) {
    constexpr float kH = gc::kRtcwFlameHalf;
    constexpr float kLow[3] = {-kH, -kH, -kH}, kHigh[3] = {kH, kH, kH};
    const ge::bsp::Trace met =
        tracer.trace(from.data(), to.data(), kLow, kHigh,
                     gc::rtcw_mask_shot(release_ == gc::RtcwRelease::kSingle) |
                         (flames_.fire.laws.meets_water ? gc::kRtcwMaskWater : 0));
    RtcwFlameMet out{.part = met.fraction, .stuck = met.start_solid};
    out.sky = met.fraction < 1 && (met.flags & gc::kRtcwSurfNoImpact) != 0;
    if (met.fraction < 1) std::copy_n(met.plane.n, 3, out.normal.begin());
    return out;
  };
  step_rtcw_flames(flames_, nozzles, eye, scene.time_ms, classic, sweep);
  std::ranges::copy(flames_.lights, std::back_inserter(lights_));
}

void RtcwAirDrawn::step(const RtcwScene& scene, const RtcwTracer& tracer,
                        std::span<const RtcwBoltTarget> targets, const RtcwGlowEye& eye,
                        bool classic, ge::core::Rng& dice) {
  lights_.clear();
  step_flames(scene, tracer, eye, classic);
  step_rtcw_snow(snow_, scene.columns, scene.time_ms, dice);
  for (const RtcwBoltSource& coil : scene.coils) sources.push_back(coil);
  const auto sweep = [&](const std::array<float, 3>& from, const std::array<float, 3>& to) {
    constexpr float kPoint[3] = {0, 0, 0};
    const ge::bsp::Trace met =
        tracer.trace(from.data(), to.data(), kPoint, kPoint,
                     gc::rtcw_mask_shot(release_ == gc::RtcwRelease::kSingle));
    RtcwBoltMet out{.part = met.fraction};
    out.sky = met.fraction < 1 && (met.flags & (gc::kRtcwSurfNoImpact | gc::kRtcwSurfSky)) != 0;
    if (met.fraction < 1) std::copy_n(met.plane.n, 3, out.normal.begin());
    return out;
  };
  // Rounds stop at what is only there for them; walls alone turn a spirit aside.
  const auto haunted = [&](const std::array<float, 3>& from, const std::array<float, 3>& to,
                           bool shot) {
    constexpr float kPoint[3] = {0, 0, 0};
    const ge::bsp::Trace met = tracer.trace(
        from.data(), to.data(), kPoint, kPoint,
        shot ? gc::rtcw_mask_shot(release_ == gc::RtcwRelease::kSingle) : gc::kRtcwMaskSolid);
    RtcwSpiritMet out{.part = met.fraction, .stuck = met.start_solid};
    if (met.fraction < 1) std::copy_n(met.plane.n, 3, out.normal.begin());
    return out;
  };
  RtcwSpiritsTold told{.haunts = scene.haunts, .gates = scene.gates};
  std::copy_n(eye.at, 3, told.eye.begin());
  step_rtcw_spirits(spirits_, told, scene.time_ms, dice, haunted, trails);
  RtcwEffectsTold& done = rtcw_effects_told();
  for (const RtcwEffectSound& sound : spirits_.heard) rtcw_say(sound);
  for (const RtcwSpirits::Touch& t : spirits_.touches)
    done.hurt({.whom = t.whom, .by = t.caller, .what = RtcwEffectBlow::kSpirit});
  hums_ = spirits_.hums;
  for (const RtcwBurning& body : burning) rtcw_burning_heard(body, release_, &hums_);
  for (const RtcwBurningPiece& piece : burning_pieces) rtcw_piece_heard(piece, release_, &hums_);
  for (const RtcwEffectHum& hum : hums_) rtcw_say(hum);
  if (std::ranges::any_of(spirits_.touches, [](const RtcwSpirits::Touch& t) { return t.darkens; }))
    done.dark_ms = scene.time_ms;
  step_rtcw_bolts(bolts_, sources, targets, eye, scene.time_ms, classic, dice, sweep);
  for (const RtcwEffectSound& sound : bolts_.heard) rtcw_say(sound);
  std::ranges::copy(bolts_.lights, std::back_inserter(lights_));
}

// Every puff of one picture is one mesh.
void RtcwAirDrawn::add_puffs(g3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms,
                             const RtcwEffects& on) {
  // One in so many is kept, and it is the same ones from frame to frame.
  const auto kept = [&on](uint32_t n) {
    return on.particles_thin <= 1 || n % static_cast<uint32_t>(on.particles_thin) == 0;
  };
  puffs_.clear();
  for (const RtcwFlames::Shown& s : flames_.shown) {
    RtcwPuffLook& p = puffs_.emplace_back(RtcwPuffLook{.picture = flame_materials_ + s.picture});
    for (size_t n = 0; n < 4; ++n) std::ranges::copy(s.corners[n], std::begin(p.corners[n]));
    std::fill_n(p.colour, 4, uint8_t{255});
  }
  RtcwPuffLook look;
  for (const RtcwPuff& p : trails.puffs)
    if ((!rtcw_is_particle(p.kind) || (on.particles && kept(mixed(p)))) &&
        rtcw_puff_look(p, eye, now_ms, &look, on.particles_reach))
      puffs_.push_back(look);
  uint32_t flake = 0;
  for (const RtcwSnow::Flake& f : snow_.flakes)
    if (on.particles && kept(flake++) && rtcw_flake_look(f, eye, &look, on.particles_reach)) {
      look.picture = snow_materials_ + (f.bubble ? 1 : 0);
      puffs_.push_back(look);
    }
  if (puffs_.size() > kPuffs) puffs_.resize(kPuffs);
  std::stable_sort(puffs_.begin(), puffs_.end(), [](const RtcwPuffLook& a, const RtcwPuffLook& b) {
    return a.picture < b.picture;
  });
  for (size_t first = 0, next = 0; first < puffs_.size(); first = next) {
    const size_t picture = puffs_[first].picture;
    while (next < puffs_.size() && puffs_[next].picture == picture) ++next;
    ba::PlacedMesh mesh;
    mesh.material = puff_materials_[picture];
    if (mesh.material == g3::kNoMaterial) continue;
    const auto count = static_cast<uint32_t>(next - first);
    const g3::MeshList::Open open = list.add(mesh, count * 4, count * 6);
    for (size_t n = 0; n < count; ++n) {
      const RtcwPuffLook& p = puffs_[first + n];
      put_rtcw_flat(open, n * 4, p.corners, eye);
      for (size_t v = 0; v < 4; ++v) std::copy_n(p.colour, 4, open.vertices[n * 4 + v].rgba);
    }
  }
}

void RtcwAirDrawn::add_ribbons(g3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms) {
  pieces_.clear();
  for (const auto* ribbons : {&trails.ribbons, &flames_.ribbons, &bolts_.ribbons})
    for (const RtcwRibbon& r : *ribbons) rtcw_ribbon_strip(r, eye, now_ms, &pieces_);
  for (const RtcwRibbon& r : lines) rtcw_ribbon_strip(r, eye, now_ms, &pieces_);
  ribbon_materials_[static_cast<size_t>(RtcwRibbonLook::kCone)] =
      puff_materials_[flame_materials_ + rtcw_cone_picture(now_ms)];
  if (pieces_.size() > kRibbonPieces) pieces_.resize(kRibbonPieces);
  std::ranges::stable_sort(pieces_, {}, &RtcwRibbonPiece::look);
  for (size_t first = 0, next = 0; first < pieces_.size(); first = next) {
    const RtcwRibbonLook look = pieces_[first].look;
    while (next < pieces_.size() && pieces_[next].look == look) ++next;
    ba::PlacedMesh mesh;
    mesh.material = ribbon_materials_[static_cast<size_t>(look)];
    if (mesh.material == g3::kNoMaterial) continue;
    const auto count = static_cast<uint32_t>(next - first);
    const g3::MeshList::Open open = list.add(mesh, count * 4, count * 6);
    for (size_t n = 0; n < count; ++n) {
      const RtcwRibbonPiece& p = pieces_[first + n];
      put_rtcw_flat(open, n * 4, p.corners, eye);
      for (size_t v = 0; v < 4; ++v) {
        ba::SceneVertex& to = open.vertices[n * 4 + v];
        const size_t end = v < 2 ? 0 : 1;
        to.st[0] = p.along[end];
        to.st[1] = v == 0 || v == 3 ? 1.0f : 0.0f;
        to.rgba[3] = p.strength[end];
        if (look == RtcwRibbonLook::kBlood || look == RtcwRibbonLook::kCone ||
            look == RtcwRibbonLook::kSpirit)
          std::fill_n(to.rgba, 3, uint8_t{255});
        if (look == RtcwRibbonLook::kJet) std::fill_n(to.rgba, 3, p.strength[end]);
        if (look == RtcwRibbonLook::kBolt) {
          // Blue white, and bluer as it dies.
          const float lit = static_cast<float>(p.strength[end]);
          to.rgba[0] = static_cast<uint8_t>(0.8f * lit);
          to.rgba[1] = static_cast<uint8_t>(0.9f * lit);
          to.rgba[2] = static_cast<uint8_t>(lit * (2 - lit / 255));
          to.rgba[3] = 255;
        }
        if (look == RtcwRibbonLook::kRail) {
          const float lit = static_cast<float>(p.strength[end]);
          to.rgba[0] = static_cast<uint8_t>(0.4f * lit);
          to.rgba[1] = static_cast<uint8_t>(0.5f * lit);
          to.rgba[2] = p.strength[end];
          to.rgba[3] = 255;
        }
        if (look != RtcwRibbonLook::kSpark) continue;
        // White hot, and yellower as it dies.
        const auto hot = static_cast<float>(p.strength[end]) / 255;
        to.rgba[0] = 255;
        to.rgba[1] = static_cast<uint8_t>((0.8f + 0.2f * hot) * 255);
        to.rgba[2] = static_cast<uint8_t>((0.4f + 0.4f * hot) * 255);
      }
    }
  }
}

void RtcwAirDrawn::add(g3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms,
                       const RtcwEffects& on) {
  add_ribbons(list, eye, now_ms);
  add_puffs(list, eye, now_ms, on);
}

}  // namespace shooters_edge::client
