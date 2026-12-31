// The followed player's commands packed for a spectator, and read (watched_wire.hpp).
//
// ge:summary Packs the followed player's latest commands with the packets' before, and reads them
// ge:keywords watched-commands packet sequence redundancy follow
// ge:skill replay net
// ge:test tests/replay_watched_wire_test.cpp
#include "replay/watched_wire.hpp"

#include <algorithm>

namespace ge::replay {

void WatchedSender::follow(uint32_t player) {
  if (following_ && player == player_) return;
  const auto turn = static_cast<uint8_t>(turn_ + 1);
  *this = {};
  following_ = true;
  player_ = player;
  turn_ = turn;
}

void WatchedSender::add(std::span<const PlayerCommand> ran) {
  if (!following_) return;
  for (const PlayerCommand& c : ran) {
    if (c.player != player_) continue;
    kept_.push_back(c);
    next_++;
  }
  if (kept_.size() > kWatchedMost)
    kept_.erase(kept_.begin(), kept_.end() - static_cast<ptrdiff_t>(kWatchedMost));
}

bool WatchedSender::packet(std::vector<uint8_t>& out) {
  // Everything since the packet three before this one, so each command goes three times.
  const uint64_t oldest = next_ - kept_.size(), first = std::max(sent_[0], oldest);
  sent_ = {sent_[1], sent_[2], next_};
  if (first == next_) return false;
  out.push_back(turn_);
  for (uint64_t v = first;; v >>= 7) {
    out.push_back(static_cast<uint8_t>((v & 0x7f) | (v >= 0x80 ? 0x80 : 0)));
    if (v < 0x80) break;
  }
  CommandState fresh;
  commands_chunk(fresh, std::span(kept_).subspan(static_cast<size_t>(first - oldest)), out);
  return true;
}

bool WatchedReceiver::read(std::span<const uint8_t> packet, std::vector<PlayerCommand>& out,
                           int& lost, std::string& error) {
  lost = 0;
  size_t at = 1;
  uint64_t first = 0;
  bool whole = false;
  for (int shift = 0; shift < 63 && at < packet.size() && !whole; shift += 7) {
    first |= static_cast<uint64_t>(packet[at] & 0x7f) << shift;
    whole = packet[at++] < 0x80;
  }
  std::vector<PlayerCommand> all;
  CommandState fresh;
  if (!whole) {
    error = "a watched player's packet is cut short in its head (" + std::to_string(packet.size()) +
            " bytes)";
    return false;
  }
  if (!read_commands(fresh, packet.subspan(at), all, error)) return false;
  const uint8_t turn = packet[0];
  if (!begun_ || turn != turn_) {
    // One from before the change, come late: the turns only go up.
    if (begun_ && static_cast<uint8_t>(turn - turn_) > 127) return true;
    begun_ = true;
    turn_ = turn;
    next_ = first;
  }
  if (first > next_) {
    lost = static_cast<int>(std::min<uint64_t>(first - next_, 1'000'000));
    next_ = first;
  }
  for (size_t i = 0; i < all.size(); i++) {
    if (first + i < next_) continue;
    out.push_back(all[i]);
    next_ = first + i + 1;
  }
  return true;
}

}  // namespace ge::replay
