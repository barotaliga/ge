// The played game and the ones it borrows from, enhanced one after another (queue.hpp).
//
// ge:summary Picks the next game and stages to enhance, stops a long run for a newly borrowed menu
// ge:keywords enhance queue next leg borrow poll wrote give-way
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_queue_test.cpp
#include "shooters_edge/enhance/queue.hpp"

#include <algorithm>
#include <utility>

namespace ge::enhance {

void EnhanceQueue::start(Wants wants, std::filesystem::path root) {
  wants_ = std::move(wants);
  root_ = std::move(root);
  made_.clear();
  failed_.clear();
  if (live_)
    give_way_to_the_next();
  else
    go_on();
}

void EnhanceQueue::borrow(std::vector<Borrowed> borrowed) {
  if (wants_.borrowed == borrowed) return;
  wants_.borrowed = std::move(borrowed);
  if (wants_.install.empty()) return;
  if (live_)
    give_way_to_the_next();
  else
    go_on();
}

std::optional<EnhanceQueue::Leg> EnhanceQueue::next() const {
  if (wants_.install.empty()) return std::nullopt;
  const std::vector<Stage> pictures = {Stage::pack, Stage::pictures};
  std::vector<Stage> all = {Stage::pack, Stage::pictures, Stage::textures, Stage::models,
                            Stage::sounds};
  if (wants_.light) all.push_back(Stage::lightmaps);
  std::vector<Leg> legs;
  if (!wants_.borrowed.empty()) legs.push_back({wants_.install, wants_.name, pictures});
  for (const Borrowed& b : wants_.borrowed) legs.push_back({b.install, b.name, pictures});
  for (const Borrowed& b : wants_.borrowed)  // the walls the player stands among now
    if (b.map) legs.push_back({b.install, b.name, {Stage::pack, Stage::textures}});
  legs.push_back({wants_.install, wants_.name, all});
  for (const Borrowed& b : wants_.borrowed)
    if (b.things) legs.push_back({b.install, b.name, {Stage::pack, Stage::models, Stage::sounds}});
  for (Leg& leg : legs) {
    if (failed_.count(leg.install) != 0) continue;
    const auto made = made_.find(leg.install);
    if (made == made_.end() || std::any_of(leg.stages.begin(), leg.stages.end(),
                                           [&](Stage s) { return made->second.count(s) == 0; }))
      return std::move(leg);
  }
  return std::nullopt;
}

bool EnhanceQueue::go_on() {
  std::optional<Leg> leg = next();
  if (!leg) return false;
  leg_ = std::move(*leg);
  told_.clear();
  stopped_ = false;
  live_ = true;
  RunOptions how = how_;
  how.only = leg_.stages;
  job_ = std::make_unique<EnhanceJob>();
  job_->start_at(leg_.install, root_, std::move(how));
  return true;
}

void EnhanceQueue::give_way_to_the_next() {
  const std::optional<Leg> leg = next();
  if (leg && leg->install == leg_.install &&
      std::all_of(leg->stages.begin(), leg->stages.end(), [this](Stage s) {
        return std::find(leg_.stages.begin(), leg_.stages.end(), s) != leg_.stages.end();
      }))
    return;
  stopped_ = true;
  job_->cancel();
}

std::optional<EnhanceQueue::News> EnhanceQueue::poll() {
  if (!job_ || !live_) return std::nullopt;
  const bool ended = !job_->running();  // read before the stages: none is missed at the end
  News news;
  news.install = leg_.install;
  news.name = leg_.name;
  bool fresh = false;
  for (const Stage s : leg_.stages) {
    if (!job_->past(s) || !told_.insert(s).second) continue;
    fresh = true;
    made_[leg_.install].insert(s);
    if (!job_->wrote(s) || s == Stage::pack) continue;
    if (s == Stage::pictures)
      news.pictures = true;
    else
      news.world = fresh_world_ = true;
  }
  if (!ended) {
    if (fresh) give_way_to_the_next();  // borrowed while this run was at its pictures
    return news.pictures || news.world ? std::optional(news) : std::nullopt;
  }
  live_ = false;
  const BoardView board = job_->view();
  if (board.finished) {
    made_[leg_.install].insert(leg_.stages.begin(), leg_.stages.end());
  } else if (!stopped_) {
    news.error = board.error.empty() ? "it was stopped" : board.error;
    failed_.insert(leg_.install);
  }
  news.done = !go_on();
  if (news.done && std::exchange(fresh_world_, false)) rounds_++;
  return news;
}

}  // namespace ge::enhance
