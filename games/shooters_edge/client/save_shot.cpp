// The picture of a save's moment (save_shot.hpp).
//
// ge:summary The picture of a save's moment: the frame asked for, the copy put into its save
// ge:keywords save-shot save-picture saves_due wants due retry write
// ge:skill shooter save
// ge:test tests/shooters_edge_save_shot_test.cpp
#include "shooters_edge/client/save_shot.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "shooters_edge/classic/content/save_picture.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kMostFrameS = 0.1;  // a frame counts this at most: the first holds the load

bool now(const Listen::SaveDue& s) { return s.wait_s <= 0; }

}  // namespace

bool SaveShot::wants(bool on, bool ready, double dt_s) {
  take_ = false;
  if (!on) listen_->saves_due.clear();
  if (listen_->saves_due.empty() || !ready || !listen_->map) return false;
  std::erase_if(listen_->saves_due,
                [this](const Listen::SaveDue& s) { return s.map != listen_->map->name; });
  for (Listen::SaveDue& s : listen_->saves_due) s.wait_s -= std::min(dt_s, kMostFrameS);
  return take_ = std::ranges::any_of(listen_->saves_due, now);
}

bool SaveShot::due() {
  if (!std::exchange(take_, false)) return false;
  Taken& t = flying_.emplace_back(own_folder(*files_), std::vector<Listen::SaveDue>{});
  std::ranges::copy_if(listen_->saves_due, std::back_inserter(t.saves), now);
  std::erase_if(listen_->saves_due, now);
  return true;
}

void SaveShot::retry() {
  if (flying_.empty()) return;
  std::vector<Listen::SaveDue> back = std::move(flying_.back().saves);
  flying_.pop_back();
  for (Listen::SaveDue& s : back) listen_->saves_due.push_back(std::move(s));
}

void SaveShot::write(int width, int height, std::span<const uint8_t> rgba) {
  if (flying_.empty()) return;
  const Taken t = std::move(flying_.front());
  flying_.pop_front();
  SearchPath at;
  at.own = t.folder;
  for (const Listen::SaveDue& s : t.saves)
    if (std::string why;
        !ge::classic::content::add_save_picture(at, s.save, width, height, rgba, why))
      said_.push_back("The save \"" + s.save + "\" has no picture: " + why);
}

std::vector<std::string> SaveShot::poll() { return std::exchange(said_, {}); }

}  // namespace shooters_edge::client
