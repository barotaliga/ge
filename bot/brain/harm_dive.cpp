// The way out along a burning pool's bed: rules and declarations in harm_dive.hpp.
//
// ge:summary The search of a pool for a way up out of it, and a swimmer's keys along it
// ge:keywords dive_out dive_keys slime lava breadth-first swim-path
// ge:skill shooterbots bots
// ge:test tests/shooterbots_harm_out_test.cpp
#include "bot/brain/harm_dive.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr float kStride = 24;    // the search's step, units
constexpr int kReach = 16;       // steps out from him, each way
constexpr size_t kMost = 6000;   // places looked at before it is given up
constexpr float kBankNear = 96;  // a bank is climbed onto from this near, across
constexpr float kBankUp = 56;    // and this far under it
constexpr float kArrived = 20;   // a place is reached this near it, across
constexpr float kLevel = 10;     // and this near its height: a wall's foot has little room under it
constexpr float kTurn = 8;       // the view's turn a command, degrees
constexpr float kAhead = 45;     // he swims on with the view this near his way
constexpr double kDeg = 180.0 / ge::core::kPi;

struct Seen {
  int8_t x, y, z;
  int32_t from;
};

}  // namespace

std::vector<sh::Vec3f> dive_out(const NavGraph& g,
                                const std::function<bool(sh::Vec3f, sh::Vec3f)>& clear,
                                const std::function<bool(sh::Vec3f)>& wet, sh::Vec3f at) {
  constexpr int kWide = 2 * kReach + 1;
  constexpr float kFar = kStride * kReach + kBankNear;
  std::vector<sh::Vec3f> banks;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sh::Vec3f d = g.nodes[n].origin - at;
    if (!g.nodes[n].wet && (n >= g.harm.size() || g.harm[n] == 0) && std::fabs(d.x) < kFar &&
        std::fabs(d.y) < kFar && std::fabs(d.z) < kFar)
      banks.push_back(g.nodes[n].origin);
  }
  std::vector<sh::Vec3f> way;
  if (banks.empty()) return way;
  const auto place = [&](const Seen& c) {
    return sh::Vec3f{at.x + kStride * static_cast<float>(c.x),
                     at.y + kStride * static_cast<float>(c.y),
                     at.z + kStride * static_cast<float>(c.z)};
  };
  std::vector<uint8_t> met(static_cast<size_t>(kWide) * kWide * kWide, 0);
  const auto mark = [&](int x, int y, int z) -> uint8_t& {
    const auto cell = [](int v) { return static_cast<size_t>(v) + static_cast<size_t>(kReach); };
    return met[(cell(z) * kWide + cell(y)) * kWide + cell(x)];
  };
  constexpr std::array<std::array<int8_t, 3>, 6> kSides{
      {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, -1}, {0, 0, 1}}};
  std::vector<Seen> open{{0, 0, 0, -1}};
  mark(0, 0, 0) = 1;
  for (size_t i = 0; i < open.size() && i < kMost; i++) {
    const Seen c = open[i];
    const sh::Vec3f here = place(c);
    if (!wet({here.x, here.y, here.z + kStride + 8})) {  // at a surface: a bank from here?
      const sh::Vec3f* best = nullptr;
      float near = kBankNear;
      for (const sh::Vec3f& b : banks) {
        const sh::Vec3f d = b - here;
        const float across = std::sqrt(d.x * d.x + d.y * d.y);
        if (across >= near || d.z > kBankUp || d.z < -kStride) continue;
        const sh::Vec3f over{here.x, here.y, std::fmax(here.z, b.z) + 1};
        if (!clear(here, over) || !clear(over, {b.x, b.y, over.z})) continue;
        near = across;
        best = &b;
      }
      if (best != nullptr) {
        way.push_back(*best);
        for (auto k = static_cast<int32_t>(i); k >= 0; k = open[static_cast<size_t>(k)].from)
          way.push_back(place(open[static_cast<size_t>(k)]));
        std::reverse(way.begin(), way.end());
        return way;
      }
    }
    for (const auto& [dx, dy, dz] : kSides) {
      const int x = c.x + dx, y = c.y + dy, z = c.z + dz;
      if (std::abs(x) > kReach || std::abs(y) > kReach || std::abs(z) > kReach || mark(x, y, z))
        continue;
      const Seen next{static_cast<int8_t>(x), static_cast<int8_t>(y), static_cast<int8_t>(z),
                      static_cast<int32_t>(i)};
      const sh::Vec3f to = place(next);
      if (!wet(to) || !clear(here, to)) continue;  // may still be met from another side
      mark(x, y, z) = 1;
      open.push_back(next);
    }
  }
  return way;
}

bool dive_keys(std::vector<sh::Vec3f>& way, sh::Vec3f self, float& yaw, float& pitch,
               sh::MoveCmd& cmd) {
  // The furthest place reached: he cuts no corner of the way, but may run past one.
  size_t gone = 0;
  for (size_t k = 0; k < way.size() && k < 4; k++) {
    const sh::Vec3f d = way[k] - self;
    if (d.x * d.x + d.y * d.y < kArrived * kArrived && std::fabs(d.z) < kLevel) gone = k + 1;
  }
  way.erase(way.begin(), way.begin() + static_cast<std::ptrdiff_t>(gone));
  if (way.empty()) return false;
  const sh::Vec3f d = way.front() - self;
  const double flat = std::sqrt(static_cast<double>(d.x) * d.x + static_cast<double>(d.y) * d.y);
  const auto to_yaw = flat < 4 ? yaw : static_cast<float>(ge::core::libm::atan2(d.y, d.x) * kDeg);
  const auto to_pitch =
      std::clamp(static_cast<float>(-ge::core::libm::atan2(d.z, flat) * kDeg), -80.f, 80.f);
  const float off = std::remainder(to_yaw - yaw, 360.0f);
  yaw += std::clamp(off, -kTurn, kTurn);
  pitch += std::clamp(to_pitch - pitch, -kTurn, kTurn);
  cmd.angles = {pitch, yaw, 0};
  cmd.forward = static_cast<int16_t>(
      std::fabs(off) < kAhead && std::fabs(to_pitch - pitch) < kAhead ? 400 : 0);
  cmd.side = 0;
  // Up onto the bank, and up to a place over him, jump lifts him; down, the view and the keys do.
  if (way.size() == 1 || d.z > kLevel)
    cmd.buttons |= sh::kButtonJump;
  else
    cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  return true;
}

}  // namespace ge::shooterbots
