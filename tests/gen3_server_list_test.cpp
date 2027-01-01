// The server list's asks for a game on the kit (gen3/server_list.hpp), over a made-up game: its
// protocol in the master's ask, its kinds of match, its own folder's name, what is refused, and
// the short info asked too by a game that wants it.
//
// ge:summary Tests: a server list's asks and answers for a game on the kit
// ge:keywords test server-list getstatus getservers master listed_query listedgame getinfo
// ge:skill gen3 net testing
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/browse.hpp"
#include "gen3/server_list.hpp"

using namespace ge::gen3;
namespace gn = ge::net;

namespace {

constexpr const char* kModes[] = {"last-one", "relay"};
constexpr std::string_view kOwn[] = {"base0", "toymp"};
constexpr ListedGame kToy{.protocol = 41, .modes = kModes, .own_names = kOwn};
constexpr ListedGame kCurious{
    .protocol = 41, .modes = kModes, .own_names = kOwn, .asks_info = true};

const uint8_t* bytes(const std::string& s) { return reinterpret_cast<const uint8_t*>(s.data()); }

// The status answer of a server whose info is `info`, read.
gn::ServerInfo read(std::string info) {
  BrowseFacts facts;
  facts.server_info = std::move(info);
  facts.players = {{3, 40, "One"}};
  const std::string answer = std::string("\xff\xff\xff\xff") + status_answer(facts, "");
  gn::ServerInfo got;
  CHECK(listed_query<kToy>().read_status(bytes(answer), answer.size(), got));
  return got;
}
}  // namespace

TEST(the_asks_name_the_games_protocol_and_fit_their_room) {
  const gn::ServerQuery q = listed_query<kToy>();
  uint8_t out[64];
  size_t n = q.status(out, sizeof out);
  CHECK(std::string(reinterpret_cast<const char*>(out), n) == "\xff\xff\xff\xffgetstatus");
  n = q.master(out, sizeof out);
  CHECK(std::string(reinterpret_cast<const char*>(out), n) ==
        "\xff\xff\xff\xffgetservers 41 empty full");
  CHECK(q.status(out, 12) == 0 && q.status(out, 13) == 13);
  CHECK(q.protocol == 0 && q.listing == 0);  // the game's to fill
}

TEST(an_answer_is_read_by_the_games_words) {
  const gn::ServerInfo relay = read(
      "\\sv_hostname\\Hill\\mapname\\toy_hill\\g_gametype\\1\\sv_maxclients\\6\\gamename\\toymp");
  CHECK(relay.name == "Hill" && relay.map == "toy_hill" && relay.mode == "relay");
  CHECK(relay.max_players == 6 && relay.players == 1 && relay.game.empty() && !relay.locked);
  // A kind of match the game has no name for is left blank; a folder that is not its own is a mod.
  const gn::ServerInfo mod = read("\\g_gametype\\2\\game\\extra\\gamename\\toymp\\g_needpass\\1");
  CHECK(mod.mode.empty() && mod.game == "extra" && mod.locked);
  CHECK(read("\\g_gametype\\-1\\game\\base0").mode.empty());
}

TEST(a_name_is_plain_whatever_way_its_colours_are_written) {
  const auto plain = [](std::string_view name) { return ge::gen3::plain_listed_name(name); };
  CHECK(plain("^1Red ^7Rocket") == "Red Rocket");
  CHECK(plain("^^22Pub ^xArena") == "Pub Arena");
  CHECK(plain("^^^333deep\x01") == "deep");
  CHECK(plain("up ^ there") == "up ^ there");
}

TEST(what_is_no_answer_is_refused) {
  const gn::ServerQuery q = listed_query<kToy>();
  gn::ServerInfo info;
  std::vector<gn::Address> found;
  for (const std::string& s : {std::string("\xff\xff\xff"), std::string("statusResponse\n\\a\\b\n"),
                               std::string("\xff\xff\xff\xffinfoResponse\n\\a\\b")}) {
    CHECK(!q.read_status(bytes(s), s.size(), info));
    CHECK(!q.read_master(bytes(s), s.size(), found));
  }
  // A server cut short at the end of the datagram is not taken.
  const std::string cut("\xff\xff\xff\xffgetserversResponse\\\x0a\x01\x02\x03\x6d\x38\\\x0a\x01",
                        32);
  CHECK(q.read_master(bytes(cut), cut.size(), found) && found.size() == 1);
}

TEST(a_game_that_asks_for_the_short_info_gets_its_pairs_and_no_other_asks) {
  const gn::ServerQuery plain = listed_query<kToy>();
  CHECK(plain.more == nullptr && plain.read_more == nullptr);
  const gn::ServerQuery q = listed_query<kCurious>();
  uint8_t out[64];
  const size_t n = q.more(out, sizeof out);
  CHECK(std::string(reinterpret_cast<const char*>(out), n) == "\xff\xff\xff\xffgetinfo");
  BrowseFacts facts;
  facts.host_name = "Hill";
  facts.map = "toy_hill";
  facts.more = {{"kindness", "3"}};
  const std::string info = "\xff\xff\xff\xff" + info_answer(facts, "");
  gn::ServerKeys keys;
  CHECK(q.read_more(bytes(info), info.size(), keys));
  bool named = false, kind = false;
  for (const auto& [key, value] : keys) {
    named = named || (key == "hostname" && value == "Hill");
    kind = kind || (key == "kindness" && value == "3");
  }
  CHECK(named && kind);
  // Each question refuses the other's answer, so the list never takes one for the other.
  facts.server_info = "\\sv_hostname\\Hill";
  const std::string status = "\xff\xff\xff\xff" + status_answer(facts, "");
  gn::ServerInfo got;
  CHECK(!q.read_more(bytes(status), status.size(), keys));
  CHECK(!q.read_status(bytes(info), info.size(), got));
  CHECK(q.read_status(bytes(status), status.size(), got) && got.name == "Hill");
  const std::string bare("\xff\xff\xff\xffinfoResponse");
  CHECK(!q.read_more(bytes(bare), bare.size(), keys));
}
