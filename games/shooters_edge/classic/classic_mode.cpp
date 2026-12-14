// Classic mode's switch, its marked settings and the hold (classic_mode.hpp).
//
// ge:summary Classic mode (vid_classic): the switch's spec, the marked settings, the hold
// ge:keywords vid_classic classic_mode classic_holds hold_classic_mode lock
// ge:skill classic console
// ge:test tests/shooters_edge_quality_test.cpp
#include "shooters_edge/classic/classic_mode.hpp"

#include <utility>
#include <vector>

namespace ge::classic {

namespace {

std::vector<ClassicHold>& holds() {
  static std::vector<ClassicHold> all;
  return all;
}

}  // namespace

console::CvarSpec classic_switch_spec() {
  return {.name = "vid_classic",
          .fallback = "0",
          .flags = console::kArchive,
          .help =
              "Classic mode: the picture exactly as the game was first made, every later "
              "picture setting disabled.",
          .kind = console::CvarKind::boolean,
          .values =
              "1: the original picture, the later settings held off (set by r_quality 0); "
              "0: the modern picture, each setting free to change (the default)",
          .related = "r_quality"};
}

std::string classic_mode_refusal(std::string_view name) {
  return "Classic mode (vid_classic 1) has disabled " + std::string(name) +
         ". Type vid_classic 0 to turn classic mode off.";
}

console::Cvar& classic_mode(console::Cvar& cvar, std::string_view held) {
  classic_mode(cvar.name, held);
  return cvar;
}

void classic_mode(std::string_view name, std::string_view held) {
  for (const ClassicHold& h : holds())
    if (h.name == name) return;
  holds().push_back({std::string(name), std::string(held)});
}

std::span<const ClassicHold> classic_holds() { return holds(); }

void hold_classic_one(console::Cvars& cvars, std::string_view name, std::string value) {
  const console::Cvar* c = cvars.find(name);
  if (c == nullptr || (c->lock != nullptr && c->lock->owner != kClassicModeOwner)) return;
  console::CvarLock held;
  held.owner = std::string(kClassicModeOwner);
  held.why = classic_mode_refusal(name);
  held.value = std::move(value);
  cvars.lock(name, std::move(held));
}

void hold_classic_mode(console::Cvars& cvars, bool on) {
  if (!on) {
    cvars.unlock(kClassicModeOwner);
    return;
  }
  for (const ClassicHold& h : holds())
    if (const console::Cvar* c = cvars.find(h.name); c != nullptr)
      hold_classic_one(cvars, h.name, h.held.empty() ? c->fallback : h.held);
}

}  // namespace ge::classic
