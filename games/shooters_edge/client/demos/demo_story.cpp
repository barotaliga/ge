// A recording's moments and players, and the thread that reads them (demo_story.hpp).
//
// ge:summary Reads highlights, power runs and lead changes off a recording; the stories' thread
// ge:keywords demo-story read_demo_story power-run lead-change thread stories
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_story_test.cpp
#include "shooters_edge/client/demos/demo_story.hpp"

#include <algorithm>
#include <string_view>
#include <utility>
#include <vector>

#include "core/read_file.hpp"
#include "replay/highlights.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/demos/demo_board.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/power_shells.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

namespace {

using ge::classic::plain_text;
using ge::shooter::MatchStory;
using ge::shooter::StoryMoment;
constexpr size_t kSlots = 32;

// The power whose run is worth watching that `slot` holds now ("quad"); null: none.
const char* power_of(const DemoState& s, int slot) {
  if (s.module != nullptr)
    return s.module->demo_power != nullptr ? s.module->demo_power(s, slot) : nullptr;
  const auto k = static_cast<size_t>(slot);
  if (k >= s.players.size() || !s.players[k].present) return nullptr;
  return (static_cast<uint32_t>(s.players[k].effects) & kFirstQuad) != 0 ? "quad" : nullptr;
}

// Each side's score now, by plain names: the teams', else the players'.
std::vector<ge::shooter::LeadWatch::Side> sides_now(const DemoState& s, bool& teams) {
  const DemoBoard b = board_now(s);
  std::vector<ge::shooter::LeadWatch::Side> out;
  teams = !b.teams.empty();
  out.reserve(teams ? b.teams.size() : b.board.rows.size());
  for (const DemoTeamScore& t : b.teams) out.push_back({plain_text(t.name), t.score});
  if (teams) return out;
  for (const menu::ScoreRow& r : b.board.rows)
    if (!r.spectator) out.push_back({plain_text(r.name), r.score});
  return out;
}

void add_highlights(const DemoScan& scan, MatchStory& out) {
  for (const ge::replay::Highlight& h : demo_highlights(scan, -1).list) {
    const ge::replay::HighlightKind* kind = ge::replay::kind_of(demo_kinds(), h.kind);
    StoryMoment m;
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

}  // namespace

bool read_demo_story(const Demo& opened, MatchStory& out, std::string& error,
                     const ge::core::SideJob* job) {
  out = {};
  Timedemo t;
  t.demo = opened;
  DemoScanner scanner;
  scanner.begin(t.demo);
  ge::shooter::PowerRuns powers;
  ge::shooter::LeadWatch lead;
  double look_at = 0;  // the scores, once a second
  bool teams = false;
  for (int64_t n = 0;; n++) {
    if (job != nullptr && n % 256 == 0 && job->given_up()) return false;
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    const bool new_level = st == TimedemoStep::new_level;
    scanner.frame(t.demo, t.timeline.t, new_level);
    const DemoState& s = t.demo.state;
    const double now = t.timeline.t;
    for (int i = 0; i < static_cast<int>(kSlots); i++)
      powers.holds(i, s.names[static_cast<size_t>(i)].empty() ? nullptr : power_of(s, i), now);
    if (new_level) {
      lead.new_level();
      look_at = 0;
    }
    if (now >= look_at && !s.intermission) {
      look_at = now + 1;
      lead.look(sides_now(s, teams), now);
    }
  }
  scanner.finish();
  powers.finish();
  DemoScan& scan = scanner.out;
  scan.length_s = out.length_s = t.timeline.t;

  const DemoState& s = t.demo.state;
  const auto name_of = [&](int slot) { return player_name(scan.names, slot); };
  const auto side_of = [&](int slot) {
    return teams ? plain_text(s.teams[static_cast<size_t>(slot)]) : name_of(slot);
  };
  lead.finish(out);
  if (!teams)  // whose lead: the player of that name
    for (StoryMoment& m : out.moments)
      for (int i = 0; i < static_cast<int>(kSlots); i++)
        if (!scan.names[static_cast<size_t>(i)].empty() && name_of(i) == m.who) m.slot = i;
  add_highlights(scan, out);
  std::vector<ge::shooter::StoryKill> kills;
  kills.reserve(scan.kills.size());
  for (const DemoKill& k : scan.kills) kills.push_back({k.t, k.killer, k.victim});
  ge::shooter::tell_powers(powers.runs, kills, side_of, name_of, out);
  ge::shooter::settle_moments(out);

  const bool every = s.format == DemoFormat::multiview || s.format == DemoFormat::q2_multiview ||
                     t.demo.eyes_source != nullptr;
  if (every)
    for (int i = 0; i < static_cast<int>(kSlots); i++) {
      const auto k = static_cast<size_t>(i);
      if ((scan.players >> k & 1) == 0 || scan.names[k].empty() || s.spectator[k]) continue;
      out.players.push_back({i, player_name(scan.names, i), plain_text(s.teams[k]), scan.frags[k]});
    }
  std::ranges::stable_sort(out.players, std::ranges::greater{}, &ge::shooter::StoryPlayer::score);
  out.state = MatchStory::State::ready;
  return true;
}

// --- the thread ----------------------------------------------------------------------------------

MatchStory DemoStories::read(Ask ask) {
  MatchStory out;
  out.state = MatchStory::State::failed;
  std::string why;
  if (ask.bytes.empty() && !ge::core::read_file(ask.path, ask.bytes)) return out;
  Demo d;
  MatchStory s;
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

const MatchStory& DemoStories::of(const std::string& path, bool packed) {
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
      known_.front().story.state = MatchStory::State::failed;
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

const MatchStory& DemoStories::now(const std::string& path, bool packed) {
  while (of(path, packed).state == MatchStory::State::reading && game_ != nullptr) {
    std::unique_lock lock(mu_);
    done_.wait(lock, [&] { return made_ != nullptr; });
  }
  return of(path, packed);
}

}  // namespace shooters_edge::client
