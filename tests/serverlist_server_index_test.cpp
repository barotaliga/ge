// engine/serverlist/server_index.hpp: what is kept comes back whole, when a server and a master may
// be asked again, what is forgotten, and a damaged file.
//
// ge:summary Test: the kept servers: the file there and back, asking gently, forgetting, damage
// ge:keywords test server-index kept-servers gentle forget damaged favourite
// ge:skill testing net
#include "serverlist/server_index.hpp"

#include <filesystem>
#include <string>

#include "check.hpp"
#include "temp_dir.hpp"

namespace {

using namespace ge;
using namespace ge::serverlist;

constexpr int64_t kNow = 1800000000;

net::Address at(uint32_t n) {
  net::Address a;
  a.family = net::Family::ipv4;
  for (int i = 0; i < 4; i++) a.bytes[i] = static_cast<uint8_t>(n >> (24 - 8 * i));
  a.port = 27500;
  return a;
}

net::ServerInfo server(std::string name) {
  net::ServerInfo s;
  s.name = std::move(name);
  s.map = "keep";
  s.players = 2;
  s.max_players = 8;
  s.time_left_s = 300;
  s.team_scores = {{"red", 12, 0xff0000}};
  s.mods = {"arena 2"};
  net::ServerPlayer p;
  p.name = "asa";
  p.frags = -3;
  p.minutes = 9;
  p.bot = true;
  p.top = 4;
  s.roster = {p, {}};
  s.keys = {{"timelimit", "20"}, {"*version", ""}};
  s.relays = {{"1", "a cup", at(9), 7}, {"2", "by name", {}, 0, "tv.example.org:28000"}};
  return s;
}

TEST(a_server_comes_back_whole) {
  const auto dir = std::filesystem::temp_directory_path() / "ge server index";
  test::clear_dir(dir);
  const auto file = dir / "servers" / "game.servers";
  {
    ServerIndex known;
    known.open(file);
    known.named(at(1), kNow - 5);
    known.heard(at(1), server("one"), 31, kNow);
    known.missed(at(1), kNow + 40);
    known.joined(at(1), kNow + 50);
    known.set_favourite(at(1), true);
    known.source_answered("master.example", kNow);
  }
  ServerIndex again;
  again.open(file);
  CHECK(again.servers().size() == 1 && again.find(at(1)) == 0 && again.find(at(2)) == -1);
  const KeptServer& s = again.servers()[0];
  CHECK(s.address == at(1) && s.ping_ms == 31 && s.heard_s == kNow && s.named_s == kNow - 5);
  CHECK(s.asked_s == kNow + 40 && s.misses == 1 && s.joins == 1 && s.joined_s == kNow + 50);
  CHECK(s.favourite && s.info.name == "one" && s.info.time_left_s == 300 && s.info.skill == -1);
  CHECK(s.info.roster.size() == 2 && s.info.roster[0].frags == -3 && s.info.roster[0].bot);
  CHECK(s.info.roster[0].top == 4 && s.info.roster[1].top == net::kNoColourRow);
  CHECK(s.info.keys == server("").keys && s.info.mods == server("").mods);
  CHECK(s.info.relays.size() == 2 && s.info.relays[0].at == at(9));
  CHECK(relay_place(s.info.relays[1]) == "tv.example.org:28000");
  CHECK(s.info.team_scores.size() == 1 && s.info.team_scores[0].colour == 0xff0000);
  CHECK(!again.source_due("master.example", kNow + 100, false));
  test::clear_dir(dir);
}

TEST(a_damaged_file_starts_empty) {
  std::vector<KeptServer> servers(3);
  const std::vector<KeptSource> sources = {{"m", 5}};
  std::vector<uint8_t> bytes = write_server_index(servers, sources);
  std::vector<KeptServer> read;
  std::vector<KeptSource> from;
  CHECK(read_server_index(bytes, read, from) && read.size() == 3 && from[0].answered_s == 5);
  bytes[bytes.size() / 2] ^= 0x10;
  CHECK(!read_server_index(bytes, read, from) && read.empty() && from.empty());
  CHECK(!read_server_index({}, read, from));
}

TEST(nobody_is_asked_too_often) {
  ServerIndex known;
  known.heard(at(1), server("one"), 31, kNow);
  const auto due = [&](int64_t s) { return ask_due(known.servers()[0], s); };
  CHECK(!due(kNow + 29) && due(kNow + 30));
  for (int i = 1; i <= kSilentAfter; i++) known.missed(at(1), kNow + int64_t{100} * i);
  CHECK(known.servers()[0].quiet());
  CHECK(!due(kNow + 600) && due(kNow + int64_t{100} * kSilentAfter + 3600));
  known.heard(at(1), server("one"), 31, kNow + 9000);
  CHECK(!known.servers()[0].quiet() && due(kNow + 9030));
  known.missed(at(2), kNow);  // a stranger's silence is nothing to keep
  CHECK(known.servers().size() == 1);

  CHECK(known.source_due("m", kNow, false));
  known.source_answered("m", kNow);
  CHECK(!known.source_due("m", kNow + 299, false) && known.source_due("m", kNow + 300, false));
  CHECK(!known.source_due("m", kNow + 29, true) && known.source_due("m", kNow + 30, true));
}

TEST(what_is_long_gone_is_forgotten) {
  ServerIndex known;
  const int64_t old = kNow - kForgetAfterS - 1;
  known.heard(at(1), server("gone"), 10, old);
  known.heard(at(2), server("still named"), 10, old);
  known.named(at(2), kNow - 60);
  known.heard(at(3), server("favourite"), 10, old);
  known.set_favourite(at(3), true);
  known.joined(at(4), old);
  known.save_now(kNow);
  CHECK(known.servers().size() == 3 && known.find(at(1)) == -1);
  CHECK(known.servers()[static_cast<size_t>(known.find(at(4)))].joins == 1);
}

TEST(no_more_than_the_most_are_kept) {
  ServerIndex known;
  for (uint32_t i = 0; i < kMostKept + 10; i++) known.named(at(100 + i), kNow - 5000 + i);
  known.set_favourite(at(100), true);
  known.save_now(kNow);
  CHECK(known.servers().size() == kMostKept);
  CHECK(known.find(at(100)) >= 0 && known.find(at(101)) == -1 && known.find(at(110)) == -1);
  CHECK(known.find(at(111)) >= 0);
}

}  // namespace
