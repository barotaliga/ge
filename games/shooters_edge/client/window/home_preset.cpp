// The home game's settings pack (home_preset.hpp).
//
// ge:summary A game's settings pack under the player's own, the home game's kept by the window
// ge:keywords config-preset home-preset cfg_nquake nquake under-player client-module
// ge:skill console shooter
// ge:test tests/shooters_edge_nquake_test.cpp
#include "shooters_edge/client/window/home_preset.hpp"

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

HomePreset::HomePreset() {
  for (const ClientModule* m : client_modules())
    if (m->preset != nullptr) {
      face_ = m->preset;
      state_ = face_->make();
      return;
    }
}

HomePreset::~HomePreset() {
  if (face_ != nullptr) face_->free(state_);
}

bool* HomePreset::on() { return face_ != nullptr ? face_->on(state_) : &off_; }

std::function<void(std::span<const std::filesystem::path>)> HomePreset::under(
    ge::console::Console& con) {
  if (face_ == nullptr) return {};
  return face_->under(state_, con);
}

void HomePreset::check(ge::console::Console& con) {
  if (face_ != nullptr) face_->check(state_, con);
}

bool HomePreset::plays_match(const ge::console::Console& con) const {
  return face_ != nullptr && face_->plays_match(state_, con);
}

}  // namespace shooters_edge::client
