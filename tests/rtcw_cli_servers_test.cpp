// What `secli servers` makes of a multiplayer server of Return to Castle Wolfenstein: a stand-in
// on the loopback, and a folder with one map for the player's files. It is found by the filters
// JOIN A GAME gives the game, says whether its map is here, and takes its password unseen.
//
// ge:summary Test: secli finds and joins a Return to Castle Wolfenstein server as JOIN A GAME does
// ge:keywords test rtcw secli servers-find servers-join servers-filters has_map password maxlives
// ge:skill agent-interface net testing
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "net/address.hpp"
#include "net/udp_socket.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gn = ge::net;

namespace {

constexpr std::string_view kTold =
    "\\sv_hostname\\Beachhead\\mapname\\mp_beach\\sv_maxclients\\20\\g_gametype\\6\\g_needpass\\1"
    "\\g_maxlives\\3\\g_friendlyFire\\1\\g_antilag\\0\\protocol\\60\\gamename\\main";

// Answers a status question with the match, and the shorter one with what it asked back.
class Beach {
 public:
  Beach() {
    std::string why;
    if (!gn::udp_open(socket_, gn::loopback_v4(0), &why)) return;
    open = true;
    answers_ = std::thread([this] {
      while (!done_) {
        std::array<uint8_t, 1400> asked{};
        gn::Address who;
        const auto size = gn::udp_receive(socket_, asked.data(), asked.size(), who);
        if (size <= 4) {
          std::this_thread::sleep_for(std::chrono::milliseconds(2));
          continue;
        }
        const std::string_view ask(reinterpret_cast<const char*>(asked.data()) + 4,
                                   static_cast<size_t>(size) - 4);
        std::string said(4, '\xff');
        if (ask.starts_with("getinfo ")) {
          const auto end = ask.find_first_of(std::string_view("\n\0", 2));
          said += "infoResponse\n\\challenge\\" + std::string(ask.substr(8, end - 8));
          said += std::string(kTold) + "\\hostname\\Beachhead\\clients\\1\\tourney\\0";
        } else {
          said += "statusResponse\n" + std::string(kTold) + "\n7 48 \"Karl\"\n";
        }
        gn::udp_send(socket_, who, reinterpret_cast<const uint8_t*>(said.data()), said.size());
      }
    });
  }
  ~Beach() {
    done_ = true;
    if (answers_.joinable()) answers_.join();
  }
  std::string address() const { return "127.0.0.1:" + std::to_string(socket_.local.port); }
  bool open = false;

 private:
  gn::UdpSocket socket_;
  std::atomic<bool> done_{false};
  std::thread answers_;
};

// A player's own folders, made new, and the CLI run on them.
struct Player {
  fs::path root = fs::temp_directory_path() / "ge_rtcw_cli_servers";
  Player() {
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "game" / "main" / "maps", ec);
  }
  ~Player() { ge::test::clear_dir(root); }
  void add_map() const { std::ofstream(root / "game/main/maps/mp_beach.bsp") << "a map"; }
  std::pair<int, std::string> secli(std::vector<std::string> words) const {
    ge::gamecli::Spec spec = shooters_edge::cli::spec();
    spec.masters.shipped = {};  // the internet is not asked
    const std::string home = (root / "home").string();
#ifdef _WIN32
    _putenv_s("APPDATA", home.c_str());
#else
    setenv("HOME", home.c_str(), 1);
    setenv("XDG_DATA_HOME", home.c_str(), 1);
#endif
    for (const char* own : {"state", "logs"})
      words.push_back("--" + std::string(own) + "=" + (root / own).string());
    words.push_back("--game=wolfenstein");
    words.push_back("--fs_basedir_rtcw=" + (root / "game").string());
    std::string out;
    const int code = ge::gamecli::run(spec, words, out, (root / "bin").string());
    return {code, out};
  }
};

bool has(const std::string& text, std::string_view words) {
  return text.find(words) != std::string::npos;
}

}  // namespace

TEST(a_wolfenstein_server_is_found_by_the_games_own_filters) {
  const Beach beach;
  if (!beach.open) return ge::test::skip("no loopback socket here");
  const Player player;
  const auto find = [&](std::vector<std::string> more) {
    more.insert(more.begin(), {"servers", "find", "--server=" + beach.address(), "--lan=0"});
    more.emplace_back("--json");
    return player.secli(more).second;
  };
  const std::string far = find({});
  CHECK_MSG(has(far, "\"name\":\"Beachhead\""), far);
  CHECK_MSG(has(far, "stopwatch"), far);
  CHECK_MSG(has(far, "\"map_missing\":true"), far);
  player.add_map();
  CHECK(has(find({}), "\"map_missing\":false"));
  CHECK(has(find({"--filter=friendly fire=friendly fire only"}), "Beachhead"));
  CHECK(!has(find({"--filter=limited lives=no limited lives"}), "Beachhead"));
}

TEST(a_wolfenstein_servers_password_is_sent_and_not_shown) {
  const Beach beach;
  if (!beach.open) return ge::test::skip("no loopback socket here");
  const Player player;
  player.add_map();
  CHECK(player.secli({"servers", "join", beach.address(), "--dry-run"}).first == 1);
  const auto [code, out] = player.secli(
      {"servers", "join", beach.address(), "--dry-run", "--anyway", "--password=atlantik"});
  CHECK_MSG(code == 0, out);
  CHECK_MSG(has(out, "+set password ***") && !has(out, "atlantik"), out);
  CHECK_MSG(has(out, "fs_basegame rtcw") && has(out, "+connect " + beach.address()), out);
}

TEST(the_filters_told_are_those_of_join_a_game) {
  const auto [code, out] = Player().secli({"servers", "filters", "--json"});
  CHECK_MSG(code == 0, out);
  for (const char* name : {"friendly fire", "limited lives", "tournament", "lag compensation"})
    CHECK_MSG(has(out, name), out);
}
