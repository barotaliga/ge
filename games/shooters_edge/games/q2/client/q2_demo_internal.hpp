// Quake II's client recordings on the replay file version 2, the parts its files share: the
// message codes and bits, the state a face keeps. Not part of the public API (q2_demo.hpp).
//
// ge:summary Quake II's .dm2 face: the codes and state shared by q2_demo*.cpp
// ge:keywords q2 dm2 dm2-face-helpers
// ge:skill replay shooter
// ge:test tests/shooters_edge_q2_demo_test.cpp
#pragma once

#include "shooters_edge/games/q2/client/q2_demo.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>

#include "core/prng.hpp"
#include "replay/codec.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"

namespace shooters_edge::client {
namespace gr = ge::replay;

namespace detail::q2_demo {
constexpr int kMostBlock = 1400;  // the largest block a player of Quake II reads
constexpr int kEntities = 1024;

// Server message ids.
constexpr int kMuzzle = 1, kMuzzle2 = 2, kTemp = 3, kLayout = 4, kInventory = 5, kNop = 6;
constexpr int kDisconnect = 7, kReconnect = 8, kSound = 9, kPrint = 10, kStuff = 11;
constexpr int kServerData = 12, kConfig = 13, kBaseline = 14, kCenter = 15, kPlayer = 17;
constexpr int kEntitiesMsg = 18, kFrame = 20;

// An entity delta's flag bits.
constexpr uint32_t kOx = 1u << 0, kOy = 1u << 1, kA2 = 1u << 2, kA3 = 1u << 3, kFrame8 = 1u << 4;
constexpr uint32_t kEvent = 1u << 5, kRemove = 1u << 6, kMore1 = 1u << 7, kNum16 = 1u << 8;
constexpr uint32_t kOz = 1u << 9, kA1 = 1u << 10, kModel = 1u << 11, kRfx8 = 1u << 12;
constexpr uint32_t kFx8 = 1u << 14, kMore2 = 1u << 15, kSkin8 = 1u << 16, kFrame16 = 1u << 17;
constexpr uint32_t kRfx16 = 1u << 18, kFx16 = 1u << 19, kModel2 = 1u << 20, kModel3 = 1u << 21;
constexpr uint32_t kModel4 = 1u << 22, kMore3 = 1u << 23, kOld = 1u << 24, kSkin16 = 1u << 25;
constexpr uint32_t kSnd = 1u << 26, kSolid = 1u << 27;

// The player state's flag bits.
constexpr uint32_t kPmType = 1, kPOrigin = 2, kPVel = 4, kPmTime = 8, kPmFlags = 16, kGrav = 32;
constexpr uint32_t kDelta = 64, kVOfs = 128, kVAng = 256, kKick = 512, kBlend = 1024, kFov = 2048;
constexpr uint32_t kGun = 4096, kGunFrame = 8192, kRdFlags = 16384;

inline uint32_t mask_of(int n) { return n == 4 ? 0xFFFFFFFFu : (1u << (8 * n)) - 1u; }

// `x` as a signed number of `n` bytes.
inline int32_t wrap(uint32_t x, int n) {
  if (n == 4) return static_cast<int32_t>(x);
  const int bits = 8 * n;
  x &= (1u << bits) - 1u;
  return x >= (1u << (bits - 1)) ? static_cast<int32_t>(x) - (1 << bits) : static_cast<int32_t>(x);
}

inline uint32_t linear(uint32_t o, uint32_t po) { return 2u * o - po; }

template <size_t N>
using Ints = std::array<gr::IntModel, N>;

struct Models {
  gr::ByteModel id, text, raw, misc, flag[4], pflag, temp, dir, tbyte, sflags, sidx, sbyte, area;
  gr::ByteModel pbyte, ebyte, model, skin, end_flags;
  gr::IntModel count, rawlen, number, base_number, frame, sframe, dframe, stat, smask, cs, ent16;
  gr::IntModel tshort, tlong, inv, grav, solid, sound_ent, efx, egeneric, gframe;
  Ints<3> eo, po, pv, pa, pd, tpos, spos, old;
  std::array<gr::Prob, 32> end{};
  gr::Prob raw_block = gr::kProbHalf, list_end = gr::kProbHalf;
  Models() { end.fill(gr::kProbHalf); }
};

struct Ent {
  std::array<uint32_t, 3> o{}, po{};
  std::array<uint8_t, 4> fb{};
  uint32_t frame = 0, skin = 0, fx = 0, rfx = 0, solid = 0;
  std::array<uint8_t, 4> model{};
  std::array<uint8_t, 3> a{};
  uint8_t sound = 0, event = 0;
};

struct Pl {
  std::array<uint32_t, 3> o{}, po{}, v{}, a{}, pa{}, d{};
  std::array<uint8_t, 3> vo{}, ka{}, go{}, ga{};
  std::array<uint8_t, 4> blend{}, fb{};
  std::array<uint32_t, 32> stats{};
  std::array<uint8_t, 4> mask{};
  uint32_t grav = 0;
  uint8_t pm = 0, time = 0, pmf = 0, gun = 0, gframe = 0, fov = 0, rd = 0;
};

struct Mem {
  std::vector<Ent> ents = std::vector<Ent>(kEntities);
  Pl pl;
  std::array<uint32_t, 3> tpos{}, spos{};
  std::array<uint8_t, 32> area{};
  std::array<int16_t, 256> inv{};
  uint32_t sframe = 0, mz = 0, mz2 = 0, sent = 0, cs = 0, base = 0, tshort = 0;
  uint8_t prev_id = 0, temp = 0, sflags = 0, sidx = 0, suppress = 0, arealen = 0;
};

int size_of(uint32_t flags, uint32_t lo, uint32_t hi);

}  // namespace detail::q2_demo

}  // namespace shooters_edge::client
