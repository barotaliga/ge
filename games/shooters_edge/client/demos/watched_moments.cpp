// ge:summary The watched player's moments and commands gathered off a demo, a server or a stream
// ge:keywords watched-moments controls_record watched-player demo-player-controls start-speed
// ge:skill input replay shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#include "shooters_edge/client/demos/watched_moments.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/demos/demo_commands.hpp"

namespace shooters_edge::client {

namespace gi = ge::input;
namespace gr = ge::replay;

namespace {

constexpr double kTurnedLeast = 0.02;  // degrees: under it only how a view is rounded
constexpr int kForgetFrames = 120;     // window frames nobody asked: the moments aren't kept
constexpr double kPastS = 0.4;         // seconds of frames kept for the starting speed
constexpr double kStampedS = 0.0016;   // stamps are whole milliseconds, a recording's own cut short
constexpr double kFastest = 2000;      // units a second no legs or rocket brings him past
constexpr double kStep = 64;           // and this much a frame's rounding and a lift may add
constexpr double kStillS = 0.1;        // a player really standing is told at least this often
constexpr int64_t kHeldMost = 1000;    // ms of commands held back for his clock at most

bool same(const gi::ControlsPlace& a, const gi::ControlsPlace& b) {
  return a.at == b.at && a.angles == b.angles && a.velocity == b.velocity;
}

}  // namespace

WatchedWays watched_ways(double forward, double side, double full) {
  const double most = std::max({full, std::abs(forward), std::abs(side)});
  return most > 0 ? WatchedWays{forward / most, side / most} : WatchedWays{};
}

bool watched_button(const gr::PlayerCommand& c, const gr::CommandLayout& layout,
                    std::string_view name) {
  for (int bit = 0; bit < 32; bit++)
    if ((c.buttons >> bit & 1u) != 0 && gr::button_name(layout, bit) == name) return true;
  return false;
}

void WatchedMoments::clear() {
  seen_ = false;
  chosen_ = -1;
  kept_.clear();
  past_.clear();
  past_commands_.clear();
  waiting_.clear();
  due_.clear();
  ran_to_ = -1;
  sent_.clear();
  shown_ = -1;
  lost_ = 0;
  told_ = {};
  told_read_ = 0;
}

void WatchedMoments::source(std::string_view from, const WatchedRow* row, const LoadedMap* map) {
  if (row != row_ || from != from_) {
    clear();
    from_ = from;
    row_ = row;
    move_.reset();
    promised_ = false;
  }
  if (map != map_) {
    map_ = map;
    move_.reset();
  }
  if (asked_ && ++idle_ > kForgetFrames) {
    asked_ = false;
    kept_.clear();
  }
}

void WatchedMoments::commands(std::span<const gr::TimedCommand> now,
                              const gr::CommandLayout& layout, int lost) {
  layout_ = layout;
  lost_ += lost;
  waiting_.insert(waiting_.end(), now.begin(), now.end());
  // Nobody's frames took them (another player's, a long pause): the newest seconds are enough.
  constexpr int64_t kKeptMs = 20000;
  while (!waiting_.empty() && waiting_.back().time_ms - waiting_.front().time_ms > kKeptMs)
    waiting_.pop_front();
}

void WatchedMoments::put_command(const gr::PlayerCommand& c, const gr::CommandLayout& layout,
                                 gi::Watched& w) {
  gi::WatchedCommand asked = row_->command(c, layout, chosen_);
  asked.pitch = std::remainder(asked.pitch + turn_[0], 360.0);
  asked.yaw = std::remainder(asked.yaw + turn_[1], 360.0);
  // A longer one than the game moves in one go, in the steps it moves it: his own machine may have
  // stood still for a moment, and no picture played back is that long.
  const double most = row_->longest_ms > 0 ? row_->longest_ms / 1000.0 : asked.seconds;
  while (asked.seconds > most + 1e-6) {
    w.commands.push_back(asked);
    w.commands.back().seconds = most;
    asked.seconds -= most;
    asked.also.clear();
  }
  w.commands.push_back(std::move(asked));
}

// The packets our server sent beside the frames since the last one, their commands the newest
// frame's.
void WatchedMoments::read_told(const Demo& d, double time) {
  const DemoWatched& w = d.state.watched;
  if (w.count == told_read_ || row_->layout == nullptr) return;
  if (w.count < told_read_) told_ = {}, told_read_ = 0;  // another stream
  const size_t kept = w.packets.size();
  uint64_t n = std::max(told_read_, w.count > kept ? w.count - kept : 0);
  std::vector<gr::PlayerCommand> got;
  std::vector<gr::TimedCommand> stamped;
  int lost = 0;
  std::string error;
  for (; n < w.count; n++) {
    int missed = 0;
    if (told_.read(w.packets[static_cast<size_t>(n % kept)], got, missed, error)) lost += missed;
  }
  told_read_ = w.count;
  stamped.reserve(got.size());
  for (const gr::PlayerCommand& c : got)
    stamped.push_back({static_cast<int64_t>(std::floor((time + kStampedS) * 1000)), c});
  commands(stamped, row_->layout(), lost);
  promised_ = true;
}

// The commands due by a frame's stamp, as far as the frame shows them run. A stamp is the server
// frame's, and one that came in as the frame was made is stamped a frame early: the player's own
// clock, where the frame tells it, says which it has.
void WatchedMoments::let_go(const Demo& d, const gr::CommandLayout& layout, gi::Watched& w) {
  const int64_t ran_to = row_->ran_to != nullptr ? row_->ran_to(d) : -1;
  int64_t left = ran_to >= 0 && ran_to_ >= 0 ? ran_to - ran_to_ : -1;
  int64_t held = 0;
  for (const gr::PlayerCommand& c : due_) held += c.msec;
  if (!turn_told_ && !due_.empty() && !w.dead)  // the frame's view is his last command's, turned
    for (size_t i = 0; i < 2; i++) {
      const double turn = std::remainder(w.place.angles[i] - due_.back().view[i], 360.0);
      if (std::fabs(std::remainder(turn - turn_[i], 360.0)) > kTurnedLeast) turn_[i] = turn;
    }
  if (left >= 0 && held - left > kHeldMost) left = -1;  // the clocks went apart: all of them
  while (!due_.empty() && (left < 0 || due_.front().msec <= left)) {
    if (left >= 0) left -= due_.front().msec;
    put_command(due_.front(), layout, w);
    due_.pop_front();
  }
  ran_to_ = ran_to;
}

// The commands the frame at `to` shows, the ones up to `from` shown before.
void WatchedMoments::commands_of(const Demo& d, double from, double to, gi::Watched& w) {
  const auto ms = [](double s) { return static_cast<int64_t>(std::floor((s + kStampedS) * 1000)); };
  const auto player = static_cast<uint32_t>(std::max(w.player, 0));
  if (d.keys != nullptr) {
    w.has_commands = true;
    const auto& all = d.keys->commands;
    auto it = std::upper_bound(all.begin(), all.end(), ms(from),
                               [](int64_t t, const gr::TimedCommand& c) { return t < c.time_ms; });
    for (; it != all.end() && it->time_ms <= ms(to); ++it)
      if (it->command.player == player) due_.push_back(it->command);
    let_go(d, d.keys->layout, w);
    return;
  }
  if (promised_ || !waiting_.empty()) {
    w.has_commands = true;
    w.lost = std::exchange(lost_, 0);
    while (!waiting_.empty() && waiting_.front().time_ms <= ms(to)) {
      const gr::TimedCommand& c = waiting_.front();
      if (c.command.player == player && c.time_ms > ms(from)) due_.push_back(c.command);
      waiting_.pop_front();
    }
    let_go(d, layout_, w);
    return;
  }
  if (d.state.format != DemoFormat::client || d.recorder_watches) return;
  // His own recording: a command is shown once the server says it had the packet it rode.
  sent_.insert(sent_.end(), d.state.commands.begin(), d.state.commands.end());
  w.has_commands = !sent_.empty() || shown_ >= 0;
  gr::CommandLayout own;
  own.buttons = kClientCommandButtons;
  while (!sent_.empty() && (d.state.acked < 0 || sent_.front().sequence <= d.state.acked)) {
    const DemoCmd& c = sent_.front();
    gr::PlayerCommand p;
    p.player = player;
    p.msec = static_cast<uint32_t>(std::max(0, c.msec));
    p.buttons = static_cast<uint32_t>(c.buttons);
    p.view[0] = c.angles.x;
    p.view[1] = c.angles.y;
    p.view[2] = c.angles.z;
    p.move[0] = static_cast<float>(c.forward);
    p.move[1] = static_cast<float>(c.side);
    p.move[2] = static_cast<float>(c.up);
    p.select = c.impulse;
    put_command(p, own, w);
    shown_ = std::max<int64_t>(c.sequence, 0);
    sent_.pop_front();
  }
}

void WatchedMoments::nobody() {
  seen_ = false;
  past_.clear();
  past_commands_.clear();
}

void WatchedMoments::frame(const Demo& d, double time) {
  if (row_ == nullptr) return;
  last_demo_ = &d;
  gi::Watched w;
  w.player = -1;  // the row says when it isn't the recording's own
  if (!row_->moment(d, w)) {
    nobody();
    return;
  }
  if (w.player < 0) w.player = d.state.player;
  if (w.player >= 0 && static_cast<size_t>(w.player) < d.state.names.size())
    w.name = ge::classic::plain_text(d.state.names[static_cast<size_t>(w.player)]);
  if (w.name.empty()) w.name = "The player";
  w.from = from_;
  w.t = time;
  const bool on = seen_ && now_.player == w.player && time >= now_.t && time < now_.t + 1;
  if (!on) {
    past_.clear();
    past_commands_.clear();
    due_.clear();
    ran_to_ = -1;
    chosen_ = -1;
  }
  const std::optional<std::array<double, 2>> told =
      row_->turned != nullptr ? row_->turned(d) : std::array<double, 2>{};
  turn_told_ = told.has_value();
  if (told) turn_ = *told;
  read_told(d, time);
  commands_of(d, on ? now_.t : time - 0.05, time, w);
  if (on) {
    w.at_once |= d.state.teleport_bit != turned_ ||
                 apart(w.place, now_.place) > kFastest * (time - now_.t) + kStep;
    // A frame that tells nothing new of a player on his way left him out: the next one has it.
    if (!w.has_commands && !w.dead && !w.at_once && same(w.place, now_.place) &&
        time - now_.t < kStillS && w.held == now_.held && w.also.empty())
      return;
  }
  past_.push_back({w.t, w.place, w.on_ground});
  past_commands_.push_back(w.commands);
  if (w.at_once || w.dead) {
    past_.erase(past_.begin(), past_.end() - 1);
    past_commands_.erase(past_commands_.begin(), past_commands_.end() - 1);
  }
  while (past_.size() > 1 && past_.back().t - past_.front().t > kPastS) {
    past_.pop_front();
    past_commands_.pop_front();
  }
  turned_ = d.state.teleport_bit;
  now_ = w;
  seen_ = true;
  if (!asked_) return;
  if (move_ != nullptr) move_->at_frame(d);
  kept_.push_back(std::move(w));
}

WatchedMove* WatchedMoments::move() {
  if (move_ == nullptr && row_ != nullptr && row_->move != nullptr && map_ != nullptr &&
      last_demo_ != nullptr)
    move_ = row_->move(*map_, *last_demo_);
  return move_.get();
}

// His speed at the newest frame, by the commands that brought him there (the header).
void WatchedMoments::speed_between(gi::Watched& w) {
  if (past_.size() < 2) return;
  const Past& first = past_.front();
  const double passed = past_.back().t - first.t;
  if (passed <= 0) return;
  std::array<double, 3> guess{};
  const Past& second = past_[1];
  for (size_t i = 0; i < 3; i++)
    guess[i] = (second.place.at[i] - first.place.at[i]) / std::max(second.t - first.t, 1e-3);
  // Without the game's move, the last stretch's own.
  const Past& before = past_[past_.size() - 2];
  for (size_t i = 0; i < 3; i++)
    w.place.velocity[i] =
        (past_.back().place.at[i] - before.place.at[i]) / std::max(past_.back().t - before.t, 1e-3);
  WatchedMove* const by = move();
  if (by == nullptr) return;
  double best = 1e30;
  gi::FitBody ends;
  for (int round = 0; round < 8; round++) {
    gi::FitBody body{first.place, first.on_ground, {}};
    body.place.velocity = guess;
    std::array<double, 3> drift{};
    double off = 0;
    for (size_t k = 1; k < past_.size(); k++) {
      for (const gi::WatchedCommand& c : past_commands_[k]) body = by->run(body, c);
      off += apart(body.place, past_[k].place);
      // Each frame's miss is the speed's over the time since the first.
      for (size_t i = 0; i < 3; i++)
        drift[i] += (past_[k].place.at[i] - body.place.at[i]) / (past_[k].t - first.t);
    }
    if (off < best) {
      best = off;
      ends = body;
    }
    for (size_t i = 0; i < 3; i++) guess[i] += drift[i] / static_cast<double>(past_.size() - 1);
  }
  // Something else moved him in between (a blast): the plain one is nearer the truth.
  if (best / static_cast<double>(past_.size() - 1) > 4) return;
  w.place.velocity = ends.place.velocity;
  w.own = ends.own;
}

std::vector<gi::Watched> WatchedMoments::take() {
  const bool goes_on = asked_ && idle_ <= 1;  // asked last frame too: a recording under way
  idle_ = 0;
  asked_ = true;
  if (!goes_on) kept_.clear();
  std::vector<gi::Watched> out = std::exchange(kept_, {});
  if (!seen_ || !out.empty()) return out;
  gi::Watched w = now_;
  w.commands.clear();
  w.also.clear();
  w.lost = 0;
  w.at_once = false;
  if (w.has_commands && !w.knows_speed) speed_between(w);
  out.push_back(std::move(w));
  return out;
}

gi::FitStep WatchedMoments::moves() {
  WatchedMove* const by = move();
  if (by == nullptr) return {};
  return [by](const gi::FitBody& body, const gi::FitKeys& keys, double seconds) {
    gi::WatchedCommand c;
    c.seconds = seconds;
    c.pitch = body.place.angles[0];
    c.yaw = body.place.angles[1];
    c.forward = keys.forward;
    c.side = keys.side;
    c.held = keys.held;
    return by->run(body, c);
  };
}

}  // namespace shooters_edge::client
