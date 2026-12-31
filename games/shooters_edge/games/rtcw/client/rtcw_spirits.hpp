// SPIRITS in a Return to Castle Wolfenstein level: the skulls a zombie calls, the ghosts of
// Helga's, and those that come through the gates of the last fight.
//
//   step_rtcw_spirits(spirits, {scene.haunts, scene.gates, eye}, now_ms, dice, world, trails);
//   for (const RtcwSpirits::Shown& s : spirits.shown) ...     // the frame's ghosts
//   ... spirits.glooms, spirits.touches; their ribbons are in `trails`
//
// - **Four circle their caller**, each at its own pace, breathing in and out and up and down, and
//   lay a pale ribbon. They fade in as they are called and sink back when the calling ends; one
//   that sinks into a wall is gone. The level grows dark round their caller for as long.
// - **One at a time is let loose**, once it flies towards the prey (or its caller is dead); another
//   takes its place. It hunts what the caller last saw: it bends its flight to it, keeps its pace,
//   shies from walls while they hide the prey, and is gone at the first thing it strikes.
// - **A gate's ghost** flies straight off at the prey, through walls, and leaves no ribbon.
// - **Whoever one reaches is hurt** ten times a second; the server does the harm, `touches` say
//   whose spirit reached whom. One of Helga's or a gate's makes them gasp and go blind a moment
//   too (`darkens`).
// - **They are heard**: their caller cries out two or three times a second as they circle, and one
//   let loose hums as it flies, till it has half faded.
//
// ge:summary Zombies' skulls, Helga's ghosts and the gates' spirits: circling, let loose, hunting
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_spirits spirit ghost skull zombie helga
// ge:keywords heinrich gate hunt ribbon caller prey step_rtcw_spirits client
// ge:skill render
// ge:test tests/rtcw_spirits_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <unordered_map>
#include <vector>

#include "core/prng.hpp"
#include "gen3/figure.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"

namespace shooters_edge::client {

enum class RtcwSpiritKind : uint8_t { kSkull, kGhost, kWarrior };
inline constexpr size_t kRtcwSpiritKinds = 3;

// One that can call spirits, told each frame whether it does or not.
struct RtcwHaunt {
  int32_t entity = 0;
  RtcwSpiritKind kind = RtcwSpiritKind::kSkull;
  float at[3] = {}, prey[3] = {};  // `prey`: the eyes it last saw
  int32_t prey_entity = 0;
  bool after_viewer = false;  // the prey is who looks on: his eyes are where the view is
  bool calls = false;
  bool busy = false;  // with another of its powers, which leaves the spirits as they are
  bool dead = false;
  int32_t called_ms = 0;
};

// A gate a ghost came through; `turn` is another for each.
struct RtcwGate {
  RtcwHaunt haunt;
  int32_t turn = 0;
};

struct RtcwSpirits {
  using Vec = std::array<float, 3>;
  struct Soul {
    bool gone = true;
    int32_t since_ms = 0, round_ms = 1, breath_ms = 1;
    Vec at{}, way{};
    float pace = 0;
    int32_t ribbon = -1;
  };
  struct Ring {
    RtcwHaunt told;
    bool calls = false, over = true;
    int32_t laid_ms = 0, last_ms = 0;  // `last_ms`: when it last called
    int32_t opened = -1;               // a gate's last turn
    int32_t cries_ms = 0;              // when its caller next cries out
    std::array<Soul, 4> souls;
  };
  struct Loose {
    int32_t caller = 0, number = 0;  // `number`: another for each
    RtcwSpiritKind kind = RtcwSpiritKind::kSkull;
    int32_t since_ms = 0, until_ms = 0, moved_ms = 0, hurt_ms = 0;
    bool grown = false;  // let loose whole; a gate's ghost comes in slowly
    Vec at{}, rate{}, way{};
    float roll = 0;
    int32_t ribbon = -1;
  };
  struct Shown {
    RtcwSpiritKind kind = RtcwSpiritKind::kSkull;
    float at[3] = {};
    ge::gen3::FigureAxes axes{};
    float strength = 1;
  };
  struct Touch {
    int32_t caller = 0, whom = 0;
    bool darkens = false;
  };
  // The dark round one who calls: the light within `reach` is less by `depth` of it, 0 .. 1.
  struct Gloom {
    float at[3] = {}, reach = 0, depth = 0;
  };
  std::unordered_map<int32_t, Ring> rings;  // by the caller's entity
  std::vector<Loose> loose;
  int32_t loosed_ms = 0, now_ms = -1, loosed = 0;
  // The frame's.
  std::vector<Shown> shown;
  std::vector<Touch> touches;
  std::vector<Gloom> glooms;
  std::vector<RtcwEffectSound> heard;
  std::vector<RtcwEffectHum> hums;
};

struct RtcwSpiritMet {
  float part = 1;  // of the way that is free
  bool stuck = false;
  std::array<float, 3> normal{};
};
// From one place to another; `shot`: what stops a round stops it, else only what is solid.
using RtcwSpiritSweep = std::function<RtcwSpiritMet(const std::array<float, 3>& from,
                                                    const std::array<float, 3>& to, bool shot)>;

struct RtcwSpiritsTold {
  std::span<const RtcwHaunt> haunts;
  std::span<const RtcwGate> gates;
  std::array<float, 3> eye{};  // the viewer's
};

void step_rtcw_spirits(RtcwSpirits& spirits, const RtcwSpiritsTold& told, int32_t now_ms,
                       ge::core::Rng& dice, const RtcwSpiritSweep& sweep, RtcwTrails& trails);

}  // namespace shooters_edge::client
