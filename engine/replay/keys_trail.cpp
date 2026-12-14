// The keys overlay's input (keys_trail.hpp): tracks settled, sources tried, moments and paths.
//
// ge:summary The keys overlay's input: tracks, sources, moments, paths
// ge:keywords keys-overlay input-track moment trail mouse-path
// ge:skill replay
// ge:test tests/replay_keys_trail_test.cpp
#include "replay/keys_trail.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <numeric>
#include <string_view>

#include "core/num.hpp"
#include "replay/stream.hpp"

namespace ge::replay {

TrackSummary settle_track(std::vector<TimedCommand>& commands) {
  std::ranges::stable_sort(commands, std::less<>{}, &TimedCommand::time_ms);
  TrackSummary summary;
  for (const TimedCommand& t : commands) {
    summary.bits_ever_down |= t.command.buttons;
    summary.ever_lower = summary.ever_lower || t.command.move[2] < 0;
  }
  return summary;
}

namespace {
bool settled_if_any(InputTrack& track) {
  if (track.commands.empty()) return false;
  track.summary = settle_track(track.commands);
  return true;
}
}  // namespace

std::optional<InputTrack> find_input(std::span<const uint8_t> file, const InputSources& sources,
                                     std::string& why) {
  why.clear();
  InputTrack track;
  std::string unused;
  if (stream_commands(file, track.layout, track.commands, unused) && settled_if_any(track))
    return track;
  track = InputTrack{};
  const std::vector<uint8_t> wrapped =
      is_stream(file) && sources.unpack ? sources.unpack(file) : std::vector<uint8_t>{};
  const auto bytes = wrapped.empty() ? file : std::span<const uint8_t>(wrapped);
  if (sources.own_reader && sources.own_reader(bytes, track.layout, track.commands) &&
      settled_if_any(track))
    return track;
  why = sources.no_keys;
  return std::nullopt;
}

std::vector<PlayerCommand> held_at(const InputTrack& track, uint32_t player, double time_ms,
                                   int64_t trail_ms) {
  const auto cutoff = static_cast<int64_t>(core::num::round(time_ms));
  std::vector<const TimedCommand*> theirs;
  for (const TimedCommand& t : track.commands) {
    if (t.time_ms > cutoff) break;
    if (t.command.player == player) theirs.push_back(&t);
  }
  if (theirs.empty()) return {};
  const int64_t oldest = theirs.back()->time_ms - trail_ms;
  // Commands older than the trail come first in time order, so one search finds where it starts.
  const auto from = std::ranges::partition_point(
      theirs, [oldest](const TimedCommand* t) { return t->time_ms < oldest; });
  std::vector<PlayerCommand> trail;
  trail.reserve(static_cast<size_t>(theirs.end() - from));
  for (auto it = from; it != theirs.end(); ++it) trail.push_back((*it)->command);
  return trail;
}

namespace {
float nearer_way(float degrees) {
  const double turns = core::num::round(static_cast<double>(degrees) / 360.0);
  return degrees - 360.0f * static_cast<float>(turns);
}

// Each command's own step: its pointer counts, or its view's turn from the command before.
std::vector<ui::Vec2> steps_of(std::span<const PlayerCommand> trail, bool counts) {
  std::vector<ui::Vec2> steps;
  if (counts) {
    for (const PlayerCommand& c : trail)
      steps.push_back({static_cast<float>(c.mouse[0]), static_cast<float>(c.mouse[1])});
    return steps;
  }
  for (size_t n = 1; n < trail.size(); ++n) {
    const float yaw = nearer_way(trail[n].view[1] - trail[n - 1].view[1]);
    const float pitch = nearer_way(trail[n].view[0] - trail[n - 1].view[0]);
    steps.push_back({-yaw, pitch});
  }
  return steps;
}
}  // namespace

std::vector<ui::Vec2> aim_trace(std::span<const PlayerCommand> trail, bool& counts) {
  counts = std::ranges::any_of(
      trail, [](const PlayerCommand& c) { return c.mouse[0] != 0 || c.mouse[1] != 0; });
  const std::vector<ui::Vec2> steps = steps_of(trail, counts);
  std::vector<ui::Vec2> points(steps.size());
  std::inclusive_scan(steps.begin(), steps.end(), points.begin(),
                      [](ui::Vec2 a, ui::Vec2 b) { return ui::Vec2{a.x + b.x, a.y + b.y}; });
  return points;
}

namespace {
// The bit the layout calls `name`, as a mask (0: it names none).
uint32_t mask_named(const CommandLayout& layout, std::string_view name) {
  for (int bit = 0; bit < 32; ++bit)
    if (button_name(layout, bit) == name) return 1u << bit;
  return 0;
}

// A button's name as its key shows it.
std::string key_label(std::string_view name) {
  std::string label(name.size(), ' ');
  std::ranges::transform(name, label.begin(),
                         [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return label;
}

// The keys past the cross and the pair: each named button someone used but attack and jump,
// lowest bit first, then a crouch key if anyone crouched.
std::vector<hud::ExtraKey> extras_of(const InputTrack& track, const PlayerCommand* now) {
  const uint32_t pair = mask_named(track.layout, "attack") | mask_named(track.layout, "jump");
  std::vector<hud::ExtraKey> keys;
  for (int bit = 0; bit < 32; ++bit) {
    const uint32_t m = 1u << bit;
    const std::string name = button_name(track.layout, bit);
    if ((track.summary.bits_ever_down & m) == 0 || (pair & m) != 0 || name.empty()) continue;
    keys.push_back({now != nullptr && (now->buttons & m) != 0, key_label(name)});
  }
  if (track.summary.ever_lower) keys.push_back({now != nullptr && now->move[2] < 0, "DUCK"});
  return keys;
}
}  // namespace

hud::KeysPicture keys_picture(const InputTrack& track, uint32_t player, double time_ms,
                              int64_t trail_ms) {
  const std::vector<PlayerCommand> trail = held_at(track, player, time_ms, trail_ms);
  const PlayerCommand* now = trail.empty() ? nullptr : &trail.back();
  hud::KeysPicture pic;
  pic.extras = extras_of(track, now);
  if (now == nullptr) return pic;
  const float ahead = now->move[0], side = now->move[1];
  pic.cross = {ahead > 0, side > 0, ahead < 0, side < 0};
  pic.jump = (now->buttons & mask_named(track.layout, "jump")) != 0 || now->move[2] > 0;
  pic.fire = (now->buttons & mask_named(track.layout, "attack")) != 0;
  pic.trace = aim_trace(trail, pic.trace_in_counts);
  return pic;
}

}  // namespace ge::replay
