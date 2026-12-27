// Power runs, lead changes and the moments kept (match_story.hpp).
//
// ge:summary Follows who holds a power and who leads through a match, and tells them as moments
// ge:keywords match-story power-run lead-change moments kept sides scores
// ge:skill shooter replay
// ge:test tests/shooter_match_story_test.cpp
#include "shooter/match_story.hpp"

#include <algorithm>
#include <utility>

namespace ge::shooter {

namespace {
constexpr double kUnseenS = 1.5;  // a power out of sight this long is lost
constexpr double kRunLeadS = 2;   // a run is watched from this long before it
constexpr double kLeadLeadS = 5;  // and a lead change from this long
constexpr double kLeadWorth = 4;
}  // namespace

void PowerRuns::holds(int slot, const char* power, double now) {
  if (slot < 0) return;
  if (held_.size() <= static_cast<size_t>(slot)) held_.resize(static_cast<size_t>(slot) + 1);
  Run& r = held_[static_cast<size_t>(slot)];
  if (power != nullptr) {
    if (r.power == nullptr) r = {slot, power, now, now};
    r.to_s = now;
  } else if (r.power != nullptr && now - r.to_s > kUnseenS) {
    runs.push_back(std::exchange(r, {}));
  }
}

void PowerRuns::finish() {
  for (Run& r : held_)
    if (r.power != nullptr) runs.push_back(std::exchange(r, {}));
}

void LeadWatch::new_level() {
  sides_.clear();
  leader_.clear();
  waits_.reset();
}

void LeadWatch::look(std::span<const Side> sides, double now) {
  const Side* first = nullptr;
  const Side* second = nullptr;
  bool begun = false;
  for (const Side& s : sides) {
    auto at = std::ranges::find(sides_, s.name, &StorySide::name);
    if (at == sides_.end()) at = sides_.insert(at, StorySide{s.name, {}});
    if (at->scores.empty() || at->scores.back().score != s.score)
      at->scores.push_back({now, s.score});
    begun = begun || s.score != 0;
    if (first == nullptr || s.score > first->score)
      second = std::exchange(first, &s);
    else if (second == nullptr || s.score > second->score)
      second = &s;
  }
  if (begun && second != nullptr) take(first->name, first->score, second->score, now);
}

void LeadWatch::take(const std::string& first, int best, int second, double now) {
  if (best == second || first == leader_) {
    waits_.reset();
    return;
  }
  if (leader_.empty()) {  // the match's first lead passes nobody
    leader_ = first;
    return;
  }
  if (!waits_ || waits_->who != first)
    waits_ =
        StoryMoment{now,   std::max(0.0, now - kLeadLeadS),
                    -1,    kLeadWorth,
                    first, "takes the lead " + std::to_string(best) + "-" + std::to_string(second)};
  if (now - waits_->at_s < kLeadHeldS) return;
  leader_ = first;
  changes_.push_back(std::move(*waits_));
  waits_.reset();
}

void LeadWatch::finish(MatchStory& out) {
  std::ranges::stable_sort(sides_, std::ranges::greater{},
                           [](const StorySide& s) { return s.scores.back().score; });
  if (sides_.size() > kMostSides) sides_.resize(kMostSides);
  out.sides = std::move(sides_);
  for (StoryMoment& m : changes_) out.moments.push_back(std::move(m));
  changes_.clear();
  new_level();
}

void tell_powers(std::span<const PowerRuns::Run> runs, std::span<const StoryKill> kills,
                 const std::function<std::string(int slot)>& side_of,
                 const std::function<std::string(int slot)>& name_of, MatchStory& out) {
  for (const PowerRuns::Run& r : runs) {
    const auto side = std::ranges::find(out.sides, side_of(r.slot), &StorySide::name);
    out.powers.push_back({r.from_s, r.to_s, r.slot,
                          side == out.sides.end() ? -1 : static_cast<int>(side - out.sides.begin()),
                          r.power});
    const auto n = std::ranges::count_if(kills, [&](const StoryKill& k) {
      return k.killer == r.slot && k.victim != r.slot && k.at_s >= r.from_s && k.at_s <= r.to_s + 1;
    });
    if (n < kRunKills) continue;
    out.moments.push_back({r.from_s, std::max(0.0, r.from_s - kRunLeadS), r.slot,
                           2.0 * static_cast<double>(n), name_of(r.slot),
                           std::string(r.power) + ", " + std::to_string(n) + " kills"});
  }
  std::ranges::stable_sort(out.powers, {}, &StoryPower::from_s);
}

void settle_moments(MatchStory& story) {
  if (story.moments.size() > static_cast<size_t>(kMostMoments)) {
    std::ranges::stable_sort(story.moments, std::ranges::greater{}, &StoryMoment::worth);
    story.moments.resize(static_cast<size_t>(kMostMoments));
  }
  std::ranges::stable_sort(story.moments, {}, &StoryMoment::at_s);
}

}  // namespace ge::shooter
