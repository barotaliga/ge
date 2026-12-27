// A recording's moments and players, and the thread that reads them (demo_story.hpp).
//
// ge:summary Reads highlights, power runs and lead changes off a recording; the stories' thread
// ge:keywords demo-story read_demo_story power-run lead-change thread stories
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_story_test.cpp
#include "shooters_edge/client/demo_story.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
#include <utility>

#include "core/read_file.hpp"
#include "replay/highlights.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo_board.hpp"
#include "shooters_edge/client/demo_highlights.hpp"
#include "shooters_edge/client/demo_scan.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/power_shells.hpp"
#include "shooters_edge/client/timedemo.hpp"

namespace shooters_edge::client {

namespace {

using ge::classic::plain_text;
using menu::DemosMoment;
using menu::DemosStory;
constexpr size_t kSlots = 32;

// The power whose run is worth watching that `slot` holds now ("quad"); null: none.
const char* power_of(const DemoState& s, int slot) {
  if (s.module != nullptr)
    return s.module->demo_power != nullptr ? s.module->demo_power(s, slot) : nullptr;
  const auto k = static_cast<size_t>(slot);
  if (k >= s.players.size() || !s.players[k].present) return nullptr;
  return (static_cast<uint32_t>(s.players[k].effects) & kFirstQuad) != 0 ? "quad" : nullptr;
}

// Each player's power, from taking it to losing it.
class PowerRuns {
 public:
  struct Run {
    int slot = -1;
    const char* power = nullptr;
    double from = 0, to = 0;
  };
  void frame(const DemoState& s, double now) {
    for (size_t i = 0; i < kSlots; i++) {
      const char* power = s.names[i].empty() ? nullptr : power_of(s, static_cast<int>(i));
      Run& r = held_[i];
      // Out of the recording's sight for a moment is no loss of it.
      if (power != nullptr) {
        if (r.power == nullptr) r = {static_cast<int>(i), power, now, now};
        r.to = now;
      } else if (r.power != nullptr && now - r.to > kUnseenS) {
        runs.push_back(std::exchange(r, {}));
      }
    }
  }
  void finish() {
    for (Run& r : held_)
      if (r.power != nullptr) runs.push_back(std::exchange(r, {}));
  }
  std::vector<Run> runs;

 private:
  static constexpr double kUnseenS = 1.5;
  std::array<Run, kSlots> held_{};
};

// Who leads, looked at once a second.
class Lead {
 public:
  void frame(const DemoState& s, double now, bool new_level) {
    if (new_level) *this = Lead{std::move(changes)};
    if (now < next_ || s.intermission) return;
    next_ = now + 1;
    const DemoBoard b = board_now(s);
    std::string first;
    std::optional<int> best, second;
    bool begun = false;
    const auto side = [&](const std::string& name, int score) {
      begun = begun || score != 0;
      if (!best || score > *best) {
        second = std::exchange(best, score);
        first = name;
      } else if (!second || score > *second) {
        second = score;
      }
    };
    if (!b.teams.empty())
      for (const DemoTeamScore& t : b.teams) side(t.name, t.score);
    else
      for (const menu::ScoreRow& r : b.board.rows)
        if (!r.spectator) side(r.name, r.score);
    if (begun && second) take(first, *best, *second, b.teams.empty(), now);
  }
  std::vector<DemosMoment> changes;

  Lead() = default;
  explicit Lead(std::vector<DemosMoment> kept) : changes(std::move(kept)) {}

 private:
  void take(const std::string& first, int best, int second, bool player, double now) {
    if (best == second || first == leader_) {
      waits_.reset();
      return;
    }
    if (leader_.empty()) {  // the match's first lead passes nobody
      leader_ = first;
      return;
    }
    if (!waits_ || waits_->who != plain_text(first)) {
      DemosMoment m;
      m.at_s = now;
      m.who = plain_text(first);
      m.what = "takes the lead " + std::to_string(best) + "-" + std::to_string(second);
      m.slot = player ? -2 : -1;  // a player's slot is looked up by his name at the end
      m.worth = 4;
      waits_ = m;
    }
    if (now - waits_->at_s < kLeadHeldS) return;
    leader_ = first;
    changes.push_back(*waits_);
    waits_.reset();
  }

  double next_ = 0;
  std::string leader_;
  std::optional<DemosMoment> waits_;
};

std::string count_words(int n, const char* what) {
  return std::to_string(n) + " " + what + (n == 1 ? "" : "s");
}

void add_highlights(const DemoScan& scan, DemosStory& out) {
  for (const ge::replay::Highlight& h : demo_highlights(scan, -1).list) {
    const ge::replay::HighlightKind* kind = ge::replay::kind_of(demo_kinds(), h.kind);
    DemosMoment m;
    m.at_s = h.at_s;
    m.from_s = h.from_s;
    m.slot = h.subject;
    m.worth = h.score;
    if (h.subject >= 0) m.who = player_name(scan.names, h.subject);
    m.what = kind != nullptr ? kind->label : h.kind;
    if (h.kind == "streak" && h.beats.size() > 1)
      m.what = std::to_string(h.beats.size()) + " in a row";
    out.moments.push_back(std::move(m));
  }
}

void add_runs(const std::vector<PowerRuns::Run>& runs, const DemoScan& scan, DemosStory& out) {
  for (const PowerRuns::Run& r : runs) {
    const auto kills = static_cast<int>(std::ranges::count_if(scan.kills, [&](const DemoKill& k) {
      return k.killer == r.slot && k.victim != r.slot && k.t >= r.from && k.t <= r.to + 1;
    }));
    if (kills < kRunKills) continue;
    DemosMoment m;
    m.at_s = r.from;
    m.from_s = std::max(0.0, r.from - 2);
    m.slot = r.slot;
    m.worth = 2.0 * kills;
    m.who = player_name(scan.names, r.slot);
    m.what = std::string(r.power) + ", " + count_words(kills, "kill");
    out.moments.push_back(std::move(m));
  }
}

}  // namespace

bool read_demo_story(const Demo& opened, DemosStory& out, std::string& error,
                     const ge::core::SideJob* job) {
  out = {};
  Timedemo t;
  t.demo = opened;
  DemoScanner scanner;
  scanner.begin(t.demo);
  PowerRuns powers;
  Lead lead;
  for (int64_t n = 0;; n++) {
    if (job != nullptr && n % 256 == 0 && job->given_up()) return false;
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    const bool new_level = st == TimedemoStep::new_level;
    scanner.frame(t.demo, t.timeline.t, new_level);
    powers.frame(t.demo.state, t.timeline.t);
    lead.frame(t.demo.state, t.timeline.t, new_level);
  }
  scanner.finish();
  powers.finish();
  DemoScan& scan = scanner.out;
  scan.length_s = out.length_s = t.timeline.t;

  add_highlights(scan, out);
  add_runs(powers.runs, scan, out);
  for (DemosMoment& m : lead.changes) {
    m.from_s = std::max(0.0, m.at_s - 5);
    if (m.slot == -2) {
      m.slot = -1;
      for (int i = 0; i < static_cast<int>(kSlots); i++)
        if (!scan.names[static_cast<size_t>(i)].empty() && player_name(scan.names, i) == m.who)
          m.slot = i;
    }
    out.moments.push_back(std::move(m));
  }
  if (out.moments.size() > kMostMoments) {
    std::ranges::stable_sort(out.moments, std::ranges::greater{}, &DemosMoment::worth);
    out.moments.resize(kMostMoments);
  }
  std::ranges::stable_sort(out.moments, {}, &DemosMoment::at_s);

  const DemoState& s = t.demo.state;
  const bool every = s.format == DemoFormat::multiview || s.format == DemoFormat::q2_multiview ||
                     t.demo.eyes_source != nullptr;
  if (every)
    for (int i = 0; i < static_cast<int>(kSlots); i++) {
      const auto k = static_cast<size_t>(i);
      if ((scan.players >> k & 1) == 0 || scan.names[k].empty() || s.spectator[k]) continue;
      out.players.push_back({i, player_name(scan.names, i), plain_text(s.teams[k]), scan.frags[k]});
    }
  std::ranges::stable_sort(out.players, std::ranges::greater{}, &menu::DemosEyes::score);
  out.state = DemosStory::State::ready;
  return true;
}

// --- the thread ----------------------------------------------------------------------------------

DemosStory DemoStories::read(Ask ask) {
  DemosStory out;
  out.state = DemosStory::State::failed;
  std::string why;
  if (ask.bytes.empty() && !ge::core::read_file(ask.path, ask.bytes)) return out;
  Demo d;
  DemosStory s;
  if (ask.game->open_demo(*ask.game, std::move(ask.bytes), d, why) &&
      read_demo_story(d, s, why, ask.job.get()))
    return s;
  return out;
}

void DemoStories::work() {
  ge::core::give_way();
  std::unique_lock lock(mu_);
  for (;;) {
    wake_.wait(lock, [&] { return end_ || next_ != nullptr; });
    if (end_) return;
    Ask ask = std::move(*std::exchange(next_, nullptr));
    at_work_ = ask.job;
    lock.unlock();
    auto made = std::make_unique<Known>();
    made->path = ask.path;
    const auto job = ask.job;
    made->story = read(std::move(ask));
    lock.lock();
    at_work_ = nullptr;
    if (!job->given_up()) made_ = std::move(made);
    done_.notify_all();
  }
}

void DemoStories::stop() {
  if (!thread_.joinable()) return;
  {
    const std::scoped_lock lock(mu_);
    end_ = true;
    if (at_work_ != nullptr) at_work_->give_up();
  }
  wake_.notify_all();
  thread_.join();
  end_ = false;
  next_ = nullptr;
  made_ = nullptr;
  asked_.clear();
}

void DemoStories::show_game(const GameAdapter& game, const ge::vfs::SearchPath& files) {
  stop();
  known_.clear();
  game_ = std::make_shared<const GameAdapter>(game);
  files_ = &files;
}

// What the thread made, kept; whether `path` is known, first of the kept from here on.
bool DemoStories::take(const std::string& path) {
  {
    const std::scoped_lock lock(mu_);
    if (made_ != nullptr) {
      if (made_->path == asked_) asked_.clear();
      known_.push_front(std::move(*std::exchange(made_, nullptr)));
    }
  }
  const auto at = std::ranges::find(known_, path, &Known::path);
  if (at == known_.end()) return false;
  known_.splice(known_.begin(), known_, at);
  while (known_.size() > kKept) known_.pop_back();
  return true;
}

const DemosStory& DemoStories::of(const std::string& path, bool packed) {
  if (take(path)) return known_.front().story;
  if (asked_ == path || game_ == nullptr) return reading_;
  auto ask = std::make_unique<Ask>();
  ask->path = path;
  ask->game = game_;
  ask->job = std::make_shared<ge::core::SideJob>();
  if (packed) {
    std::string error;
    const ge::vfs::FileRef* f = ge::vfs::find(*files_, path);
    if (f == nullptr || !ge::vfs::read(*files_, *f, &ask->bytes, &error)) {
      known_.push_front({path, {}});
      known_.front().story.state = DemosStory::State::failed;
      return known_.front().story;
    }
  }
  asked_ = path;
  {
    const std::scoped_lock lock(mu_);
    if (at_work_ != nullptr) at_work_->give_up();
    next_ = std::move(ask);
  }
  if (!thread_.joinable()) thread_ = std::thread([this] { work(); });
  wake_.notify_all();
  return reading_;
}

const DemosStory& DemoStories::now(const std::string& path, bool packed) {
  while (of(path, packed).state == DemosStory::State::reading && game_ != nullptr) {
    std::unique_lock lock(mu_);
    done_.wait(lock, [&] { return made_ != nullptr; });
  }
  return of(path, packed);
}

}  // namespace shooters_edge::client
