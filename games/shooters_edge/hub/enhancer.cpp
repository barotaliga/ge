// The hub's upscaling (enhancer.hpp).
//
// ge:summary The hub's enhancing thread: the next run picked, watched, and stopped for another
// ge:keywords hub enhancer thread next-run enhance-job cancel resume sooner fs_enhance_auto
// ge:skill net classicenhance
// ge:test tests/shooters_edge_hub_enhancer_test.cpp
#include "shooters_edge/hub/enhancer.hpp"

#if SE_CLASSIC_ENHANCE
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include "core/output.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classicenhance/progress.hpp"
#endif
#include "shooters_edge/hub/installs.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::hub {

#if SE_CLASSIC_ENHANCE

namespace ce = ge::classicenhance;
namespace out = ge::core::output;
using namespace std::chrono_literals;

struct Enhancer::State {
  struct Game {
    std::string id, name, install = {};
    bool pictures = true, rest = true;  // still to make
    std::set<std::string> first = {};   // the folders asked for before the rest
    bool waited_for = false;            // some of those may still be to make
  };
  struct Run {
    std::string id, name, install;
    bool pictures = false;
    bool only_first = false;  // the folders asked for and nothing else
    std::set<std::string> first;
  };

  std::filesystem::path root;
  ce::RunOptions asked;
  mutable std::mutex lock;
  std::condition_variable news;
  std::vector<Game> games;
  std::string front;  // the game a visitor asked about last
  bool turn = false;  // what runs may no longer be what comes first
  bool stop = false;
  std::thread worker;

  Game* find(std::string_view id) {
    const auto it = std::ranges::find(games, id, &Game::id);
    return it == games.end() ? nullptr : &*it;
  }

  // What comes first now; false when nothing is left.
  bool next(Run& run) {
    Game* g = nullptr;
    Game* const seen = find(front);
    const auto it = std::ranges::find_if(games, &Game::pictures);
    const auto waits = [](const Game& x) { return x.rest && x.waited_for; };
    if (it != games.end()) {
      g = &*it;
    } else if (seen != nullptr && waits(*seen)) {
      g = seen;
    } else if (const auto other = std::ranges::find_if(games, waits); other != games.end()) {
      g = &*other;
    } else if (seen != nullptr && seen->rest) {
      g = seen;
    } else if (const auto any = std::ranges::find_if(games, &Game::rest); any != games.end()) {
      g = &*any;
    }
    if (g == nullptr) return false;
    run = {g->id, g->name, g->install, g->pictures, !g->pictures && g->waited_for, g->first};
    return true;
  }

  ce::RunOptions options(const Run& run) const {
    ce::RunOptions how = asked;
    how.whose = run.name;
    // The browser's picture is silent and lit by the living light: no sounds, no lightmaps.
    how.only = {ce::Stage::pack};
    if (run.pictures) {
      how.only.push_back(ce::Stage::pictures);
    } else {
      how.only.push_back(ce::Stage::textures);
      how.only.push_back(ce::Stage::models);
      how.sooner = [first = run.first](const std::string& folder) {
        return first.contains(folder);
      };
      how.only_sooner = run.only_first;
    }
    return how;
  }

  // `run` watched to its end; false when it was stopped for another or for good.
  bool watch(const Run& run, std::unique_lock<std::mutex>& held) {
    held.unlock();
    ce::EnhanceJob job;
    job.start_at(run.install, root, options(run));
    bool given_up = false;
    while (job.running()) {
      held.lock();
      news.wait_for(held, 200ms, [this] { return stop || turn; });
      Run now;
      const bool other = turn && !run.pictures && next(now) &&
                         (now.id != run.id || now.pictures || now.only_first != run.only_first ||
                          now.first != run.first);
      turn = false;
      if (stop || other) {
        given_up = true;
        job.cancel();
      }
      held.unlock();
      if (given_up) break;
    }
    while (job.running()) std::this_thread::sleep_for(5ms);
    const ce::BoardView board = job.view();
    held.lock();
    if (given_up && !board.finished) return false;
    if (!board.finished && !run.only_first)  // said once, by the run of the rest
      out::warn("sehub: " + run.name + "'s graphics stay as the game has them: " +
                (board.error.empty() ? "the run was stopped" : board.error) + "; next: load " +
                run.name + " in Shooter's Edge and type `enhance`");
    return true;
  }

  void work() {
    std::unique_lock held(lock);
    while (!stop) {
      Run run;
      if (!next(run)) {
        news.wait(held, [this] { return stop || turn; });
        turn = false;
        continue;
      }
      turn = false;
      const bool over = watch(run, held);
      Game* g = find(run.id);
      if (!over || g == nullptr) continue;
      if (run.only_first) {
        if (g->first == run.first) g->waited_for = false;
      } else {
        (run.pictures ? g->pictures : g->rest) = false;
      }
    }
  }
};

Enhancer::Enhancer(std::filesystem::path root, const ce::RunOptions* how)
    : s_(std::make_unique<State>()) {
  s_->root = root.empty() ? ge::classic::default_cache_root() : std::move(root);
  if (how != nullptr) s_->asked = *how;
}

Enhancer::~Enhancer() {
  {
    const std::lock_guard hold(s_->lock);
    s_->stop = true;
  }
  s_->news.notify_all();
  if (s_->worker.joinable()) s_->worker.join();
}

void Enhancer::want(const std::string& game, const std::string& name, const std::string& install) {
  if (install.empty() || s_->root.empty()) return;
  {
    const std::lock_guard hold(s_->lock);
    if (s_->find(game) != nullptr) return;
    s_->games.push_back({.id = game, .name = name, .install = install});
    s_->turn = true;
    if (!s_->worker.joinable()) s_->worker = std::thread([s = s_.get()] { s->work(); });
  }
  s_->news.notify_all();
}

void Enhancer::sooner(const std::string& game, const std::set<std::string>& folders) {
  {
    const std::lock_guard hold(s_->lock);
    State::Game* g = s_->find(game);
    if (g == nullptr || !g->rest) return;
    const size_t before = g->first.size();
    g->first.insert(folders.begin(), folders.end());
    if (g->first.size() == before) return;
    g->waited_for = true;
    s_->front = game;
    s_->turn = true;
  }
  s_->news.notify_all();
}

bool Enhancer::making_pictures(std::string_view game) const {
  const std::lock_guard hold(s_->lock);
  const State::Game* g = s_->find(game);
  return g != nullptr && g->pictures;
}

bool Enhancer::making(std::string_view game) const {
  const std::lock_guard hold(s_->lock);
  const State::Game* g = s_->find(game);
  return g != nullptr && (g->pictures || g->rest);
}

#else  // a build without classic enhance: nothing is made

struct Enhancer::State {};
Enhancer::Enhancer(std::filesystem::path, const ge::classicenhance::RunOptions*) {}
Enhancer::~Enhancer() = default;
void Enhancer::want(const std::string&, const std::string&, const std::string&) {}
void Enhancer::sooner(const std::string&, const std::set<std::string>&) {}
bool Enhancer::making_pictures(std::string_view) const { return false; }
bool Enhancer::making(std::string_view) const { return false; }

#endif

Enhancer& hub_enhancer() {
  static Enhancer e;
  return e;
}

void enhance_shown(std::string_view content, std::string_view game) {
  const profiles::GameProfile* g = profiles::find_game(game);
  if (g == nullptr || hub_setting("fs_enhance_auto") == "0") return;
  const net::NetModule* m = net::net_module(g->id);
  hub_enhancer().want(std::string(g->id), m != nullptr ? m->name : std::string(g->id),
                      hub_install(content, g->id));
}

}  // namespace shooters_edge::hub
