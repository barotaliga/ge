// engine/net/shared_servers.hpp: a file a master in the servers folder, read, written and picked by
// what a program wants; nothing is announced to unless its file says so; a file that does not read
// is passed by and said; `shared` in a setting stands for the folder's masters.
//
// ge:summary Test: the shared servers folder's files, who is asked and announced to, and `shared`
// ge:keywords test net shared-servers servers-folder masters announce community shared
// ge:skill net testing
#include "net/shared_servers.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "temp_dir.hpp"

using namespace ge::net;
namespace fs = std::filesystem;

namespace {

fs::path scratch(const char* name) {
  const fs::path dir = fs::temp_directory_path() / "ge_net_shared_servers_test" / name;
  ge::test::clear_dir(dir);
  return dir;
}

void write(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}

using Words = std::vector<std::string>;

}  // namespace

TEST(a_file_a_master_and_what_each_program_takes) {
  const fs::path dir = scratch("read");
  write(dir / "masters" / "b.cfg", "address 10.0.0.2:27000 // the second\ngame \"q2\"\n");
  write(dir / "masters" / "a.cfg", "// mine\r\naddress 10.0.0.1:27000\r\n");
  write(dir / "masters" / "ours.cfg", "address 10.0.0.3\ntype community\nannounce 1\n");
  write(dir / "masters" / "quiet.cfg", "address 10.0.0.4\ntype community\n");
  write(dir / "masters" / "notes.txt", "not one");
  write(dir / "hubs" / "h.cfg", "address https://hub.example.org // a hub\n");
  const SharedServers all = read_shared_servers(dir);
  CHECK(all.problems.empty());
  CHECK(all.all.size() == 5);
  SharedWant want;
  CHECK((shared_addresses(all, want) == Words{"10.0.0.1:27000", "10.0.0.2:27000"}));
  want.game = "q1";  // a file that names no game is everyone's
  CHECK((shared_addresses(all, want) == Words{"10.0.0.1:27000"}));
  want.community = true;
  CHECK((shared_addresses(all, want) == Words{"10.0.0.3", "10.0.0.4"}));
  want.announce = true;  // only the file that says so
  CHECK((shared_addresses(all, want) == Words{"10.0.0.3"}));
  want = {};
  want.kind = SharedKind::hub;
  CHECK((shared_addresses(all, want) == Words{"https://hub.example.org"}));
  CHECK(read_shared_servers("").all.empty() && read_shared_servers(dir / "none").all.empty());
}

TEST(a_file_that_does_not_read_is_passed_by_and_said) {
  const fs::path dir = scratch("bad");
  write(dir / "masters" / "good.cfg", "address 10.0.0.1:27000\n");
  write(dir / "masters" / "empty.cfg", "// nothing yet\n");
  write(dir / "masters" / "odd.cfg", "address 10.0.0.2:27000\nannounce maybe\n");
  write(dir / "masters" / "portless.cfg", "address master.example.org\n");
  write(dir / "masters" / "long.cfg", std::string(9000, '/'));
  const SharedServers all = read_shared_servers(dir);
  CHECK(all.all.size() == 1 && all.all[0].name == "good");
  CHECK(all.problems.size() == 4);
  std::string text;
  for (const std::string& p : all.problems) text += p + "\n";
  CHECK_MSG(text.find("empty.cfg is left out: it names no address") != std::string::npos, text);
  CHECK_MSG(text.find("line 2 does not read: 'announce maybe'") != std::string::npos, text);
  CHECK_MSG(text.find("has no port; next: write host:port") != std::string::npos, text);
}

TEST(a_master_is_written_once_under_its_host) {
  const fs::path dir = scratch("write");
  SharedServer s;
  std::string error;
  s.address = "Master.Example.org:27000";
  CHECK_MSG(write_shared_server(dir, s, error), error);
  CHECK(s.name == "master.example.org" && fs::is_regular_file(dir / "masters" / (s.name + ".cfg")));
  SharedServer again;
  again.address = s.address;
  CHECK(write_shared_server(dir, again, error) && again.name == s.name);
  SharedServer other;  // the same host, another port
  other.address = "master.example.org:28000";
  other.announce = other.community = true;
  other.game = "q2";
  CHECK(write_shared_server(dir, other, error) && other.name == "master.example.org-2");
  const SharedServers all = read_shared_servers(dir);
  CHECK(all.all.size() == 2 && all.problems.empty());
  CHECK(all.all[0].address == other.address || all.all[1].address == other.address);
  for (const SharedServer& o : all.all)
    if (o.address == other.address) CHECK(o.announce && o.community && o.game == "q2");
  SharedServer bad;
  bad.address = "a b";
  CHECK(!write_shared_server(dir, bad, error));
  bad.address = "10.0.0.1:1";
  bad.name = "../out";
  CHECK(!write_shared_server(dir, bad, error) && !fs::exists(dir / "out.cfg"));
  CHECK(!write_shared_server("", s, error));
}

TEST(shared_stands_for_the_folder_in_a_setting) {
  CHECK(names_shared("shared") && names_shared("a:1, shared") && !names_shared("sharedx"));
  CHECK(expand_shared("shared c:3", {"a:1", "b:2"}) == "a:1 b:2 c:3");
  CHECK(expand_shared("c:3", {"a:1"}) == "c:3" && expand_shared("shared", {}).empty());
  std::vector<Address> out;
  Words said;
  std::string error;
  CHECK(master_addresses("10.0.0.9:1 shared", {"10.0.0.1", "10.0.0.9:1", "10.0.0.2:99999"}, out,
                         said, error));
  CHECK(out.size() == 2 && out[1] == ipv4(10, 0, 0, 1, 27900));
  CHECK(said.size() == 1);  // the folder's bad one is left out; the setting's own is refused
  CHECK(!master_addresses("10.0.0.2:99999", {}, out, said, error) && !error.empty());
}

TEST(masters_the_game_ships_are_asked_until_a_file_says_otherwise) {
  const ShippedServer ships[] = {{"one", "one.example.org:27000", "q1"},
                                 {"two", "two.example.org:27000", "q1"},
                                 {"both", "both.example.org:27900", "q1"},
                                 {"both", "both.example.org:27900", "q2"}};
  const fs::path dir = scratch("ships");
  SharedWant want;
  want.game = "q1";
  // A new player, with no folder at all.
  CHECK((shared_addresses(read_shared_servers("", ships), want) ==
         Words{"one.example.org:27000", "two.example.org:27000", "both.example.org:27900"}));
  want.announce = true;
  CHECK(shared_addresses(read_shared_servers(dir, ships), want).empty());
  want.announce = false;
  // A player with a master of their own, one switched off by its name's file, one by its address
  // for one game only.
  write(dir / "masters" / "mine.cfg", "address 10.0.0.1:27000\ngame q1\n");
  write(dir / "masters" / "two.cfg", "address elsewhere.example.org:27000\nask 0\n");
  SharedServer off;
  off.address = "BOTH.example.org:27900";
  off.game = "q1";
  off.ask = false;
  std::string error;
  CHECK_MSG(write_shared_server(dir, off, error), error);
  const SharedServers all = read_shared_servers(dir, ships);
  CHECK(all.problems.empty());
  CHECK((shared_addresses(all, want) == Words{"10.0.0.1:27000", "one.example.org:27000"}));
  want.game = "q2";
  CHECK((shared_addresses(all, want) == Words{"both.example.org:27900"}));
  // The next version ships another: it is asked beside what the player chose.
  const ShippedServer later[] = {{"two", "two.example.org:27000", "q1"},
                                 {"new", "new.example.org:27000", "q1"}};
  want.game = "q1";
  CHECK((shared_addresses(read_shared_servers(dir, later), want) ==
         Words{"10.0.0.1:27000", "new.example.org:27000"}));
  // Switched on again in the same file.
  off.ask = true;
  CHECK(write_shared_server(dir, off, error));
  CHECK((shared_addresses(read_shared_servers(dir), want) ==
         Words{"BOTH.example.org:27900", "10.0.0.1:27000"}));
}
