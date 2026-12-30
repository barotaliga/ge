// The job behind own_maps_job.hpp.
//
// ge:summary The thread that makes the missing bumps of a player's own textures
// ge:keywords own-textures own-maps background job lay_own_maps own_maps_made own_maps_stop
// ge:skill classicenhance shooter
// ge:test tests/shooters_edge_client_gpu_own_maps_job_test.cpp
#include "shooters_edge/client/own_maps_job.hpp"

#if SE_CLASSIC_ENHANCE

#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "core/output.hpp"
#include "core/side_work.hpp"
#include "shooters_edge/classicenhance/own_maps.hpp"

namespace shooters_edge::client {

namespace {

namespace ce = ge::classicenhance;

class Maker {
 public:
  ~Maker() { stop(); }

  void stop() {
    job_.give_up();
    if (thread_.joinable()) thread_.join();
  }

  void want(std::vector<ce::OwnMapsWanted> list) {
    if (job_.given_up()) return;
    const std::lock_guard held(lock_);
    for (ce::OwnMapsWanted& w : list)
      if (begun_.insert(w.key).second) waiting_.push_back(std::move(w));
    if (waiting_.empty() || running_) return;
    if (thread_.joinable()) thread_.join();  // one that has ended
    running_ = true;
    thread_ = std::thread([this] { run(); });
  }

  bool take_made() { return made_.exchange(false); }

 private:
  void run() {
    size_t written = 0;
    for (;;) {
      std::vector<ce::OwnMapsWanted> now;
      {
        const std::lock_guard held(lock_);
        now.swap(waiting_);
        if (now.empty() || job_.given_up()) {
          running_ = false;
          if (written > 0) made_ = true;
          return;
        }
      }
      ge::core::output::status("shooters_edge: making the bumps and shine of " +
                               std::to_string(now.size()) + " of your own textures");
      std::atomic<size_t> kept{0};
      const ce::EnhanceOptions how;
      ge::core::run_pieces(now.size(), ce::beside_a_game(how), job_.leg(), [&](size_t i) {
        if (ce::make_own_maps_file(now[i], {}, how)) ++kept;
      });
      written += kept;
      if (kept < now.size() && !job_.given_up())
        ge::core::output::status("shooters_edge: the bumps of " +
                                 std::to_string(now.size() - kept) +
                                 " of your own textures could not be kept; they are drawn flat. "
                                 "Free some room on the disk and start the game again");
    }
  }

  std::mutex lock_;
  std::vector<ce::OwnMapsWanted> waiting_;
  std::set<std::string> begun_;
  bool running_ = false;
  std::atomic<bool> made_{false};
  ge::core::SideJob job_;
  std::thread thread_;
};

Maker& maker() {
  static Maker one;
  return one;
}

std::atomic<bool> at_once{false};

}  // namespace

void lay_own_maps(std::span<ge::brush::MapPicture> pictures) {
  std::vector<ce::OwnMapsWanted> left = ce::fill_own_maps(pictures, {});
  if (left.empty()) return;
  if (!at_once) return maker().want(std::move(left));
  const ce::EnhanceOptions how;
  ge::core::run_pieces(left.size(), {}, {},
                       [&](size_t i) { ce::make_own_maps_file(left[i], {}, how); });
  ce::fill_own_maps(pictures, {});
}

bool own_maps_made() { return maker().take_made(); }

void own_maps_at_once(bool on) { at_once = on; }

void own_maps_stop() { maker().stop(); }

}  // namespace shooters_edge::client

#else

namespace shooters_edge::client {

void lay_own_maps(std::span<ge::brush::MapPicture>) {}
bool own_maps_made() { return false; }
void own_maps_at_once(bool) {}
void own_maps_stop() {}

}  // namespace shooters_edge::client

#endif
