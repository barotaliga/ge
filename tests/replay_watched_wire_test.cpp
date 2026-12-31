// The followed player's commands to a spectator (engine/replay/watched_wire.hpp): over a link that
// loses packets, after a change of player, from damaged bytes.
//
// ge:summary Tests: a spectator gets the followed player's commands whole, or knows what was lost
// ge:keywords test watched-commands spectator packet lost follow damaged
// ge:skill replay testing
#include "check.hpp"
#include "replay/watched_wire.hpp"

namespace rp = ge::replay;

namespace {
rp::PlayerCommand command(uint32_t player, uint32_t n) {
  rp::PlayerCommand c;
  c.player = player;
  c.msec = 13;
  c.buttons = n & 3;
  c.view[1] = static_cast<float>(n) * 0.5f;
  return c;
}
}  // namespace

TEST(two_lost_packets_in_a_row_lose_nothing_and_a_third_is_counted) {
  rp::WatchedSender from;
  rp::WatchedReceiver to;
  from.follow(4);
  std::vector<rp::PlayerCommand> had;
  std::string error;
  uint32_t n = 0;
  int lost = 0, all_lost = 0;
  for (int frame = 0; frame < 60; frame++) {
    const std::vector<rp::PlayerCommand> ran = {command(2, 7), command(4, n), command(4, n + 1)};
    n += 2;
    from.add(ran);
    std::vector<uint8_t> packet;
    CHECK(from.packet(packet));
    const bool drop = frame % 10 == 3 || frame % 10 == 4 || frame == 5;  // three in a row, once
    if (drop) continue;
    CHECK(to.read(packet, had, lost, error));
    all_lost += lost;
    CHECK(to.read(packet, had, lost, error) && lost == 0);  // the same one twice
  }
  CHECK(all_lost == 2 && had.size() == n - 2);
  for (const auto& c : had) CHECK(c.player == 4);
  CHECK(had.back() == command(4, n - 1));
  std::vector<uint8_t> packet;
  CHECK(from.packet(packet));  // still says the last two packets' again
  packet.clear();
  from.packet(packet);
  packet.clear();
  CHECK(!from.packet(packet) && packet.empty());
}

TEST(another_player_followed_starts_over_and_damage_is_refused) {
  rp::WatchedSender from;
  rp::WatchedReceiver to;
  std::vector<rp::PlayerCommand> had;
  std::string error;
  int lost = 0;
  from.follow(1);
  const std::vector<rp::PlayerCommand> ran = {command(1, 5), command(2, 9)};
  from.add(ran);
  std::vector<uint8_t> first, second;
  from.packet(first);
  from.follow(2);
  from.add(ran);
  from.packet(second);
  CHECK(to.read(second, had, lost, error) && had.size() == 1 && had[0] == command(2, 9));
  CHECK(to.read(first, had, lost, error) && had.size() == 1);  // the one before, come late
  for (size_t cut = 0; cut < second.size(); cut++)
    CHECK(!to.read(std::span(second).first(cut), had, lost, error) && !error.empty());
  CHECK(rp::may_watch_commands(true, true, true));
  CHECK(!rp::may_watch_commands(false, true, true) && !rp::may_watch_commands(true, false, true) &&
        !rp::may_watch_commands(true, true, false));
}
