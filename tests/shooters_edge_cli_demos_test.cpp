// The game's own `demos export` (cli/spec.cpp) is the engine's export over the game's formats:
// a plain multiview recording and the replay file packed from it give the same recordings, one
// a player, one player's by `--pov`, in another of the game's formats by `--as`. And `demos
// convert` and `demos unpack` to QuakeWorld's own packing (`.mvdz`) and back, the same bytes each
// way.
//
// ge:summary Test: secli demos export from a plain and a packed match, one player, another format
// ge:keywords test secli demos-export replay-export pov as multiview replay-file
// ge:keywords mvdz demos-convert demos-unpack
// ge:skill agent-interface replay testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "core/json_read.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace sc = shooters_edge::client;

namespace {

// Every call names its own install, state, logs and per-user folder, never the machine's.
int run(std::vector<std::string> args, std::string& out, const fs::path& root) {
  const std::string home = (root / "home").string();
#ifdef _WIN32
  _putenv_s("APPDATA", home.c_str());
#else
  setenv("HOME", home.c_str(), 1);
  setenv("XDG_DATA_HOME", home.c_str(), 1);
#endif
  args.insert(args.begin(),
              {"--fs_basegame=q1", "--fs_basedir_q1=" + root.string(),
               "--state=" + (root / "state").string(), "--logs=" + (root / "logs").string()});
  return gc::run(shooters_edge::cli::spec(), args, out, (root / "bin").string());
}

ge::core::FlatJson parse(const std::string& out) {
  ge::core::FlatJson j;
  std::string error;
  if (!ge::core::read_flat(out, j, error, true)) ge::test::fail(__FILE__, __LINE__, error + out);
  return j;
}

}  // namespace

TEST(demos_export_writes_a_recording_a_player_from_a_plain_or_a_packed_match) {
  const fs::path root = fs::temp_directory_path() / "ge_secli_demos_export";
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "id1");
  const sc::MatchScript match = sc::highlight_match();
  const auto rec = sc::write_multiview_match(match);
  std::ofstream(root / "id1" / "final.mvd", std::ios::binary)
      .write(reinterpret_cast<const char*>(rec.data()), static_cast<std::streamsize>(rec.size()));
  std::string out;
  CHECK_MSG(run({"demos", "export", "final", "--pov=1", "--json"}, out, root) == 0, out);
  ge::core::FlatJson j = parse(out);
  CHECK_MSG(j.count("result.files.0.file") == 1 && j.count("result.files.1.file") == 0, out);
  CHECK(j["result.files.0.map"].text == match.map && j["result.files.0.player"].text == "1");
  const fs::path one = j["result.files.0.file"].text;
  CHECK_MSG(fs::exists(one) && one.extension() == ".qwd", one.string());
  CHECK(run({"demos", "export", "final", "--pov=1"}, out, root) == 1);  // already there
  fs::remove(one);
  // Packed, every player's, as single-player demos.
  CHECK_MSG(run({"demos", "pack", "final", "--json"}, out, root) == 0, out);
  fs::remove(root / "id1" / "final.mvd");
  CHECK_MSG(run({"demos", "export", "final", "--as=dem", "--json"}, out, root) == 0, out);
  j = parse(out);
  const std::string last = "result.files." + std::to_string(match.players.size() - 1) + ".file";
  CHECK_MSG(j.count(last) == 1, out);
  CHECK(fs::path(j[last].text).extension() == ".dem" && fs::exists(j[last].text));
  CHECK(run({"demos", "export", "final", "--pov=nobody"}, out, root) == 1);
  fs::remove_all(root, ec);
}

// A conversion nothing does says why and what does it instead: a replay file is packed, another
// game's own format comes off a replay file, and an unknown ending gets every one there is.
TEST(demos_convert_says_what_makes_the_format_it_cannot) {
  const fs::path root = fs::temp_directory_path() / "ge_secli_demos_convert";
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "id1");
  std::ofstream(root / "id1" / "old.dem", std::ios::binary) << "2\n";
  std::string out;
  CHECK(run({"demos", "convert", "old.dem", "new.ged"}, out, root) != 0);
  CHECK_MSG(out.find("secli demos pack old.dem") != std::string::npos, out);
  CHECK(run({"demos", "convert", "old.dem", "new.xyz"}, out, root) != 0);
  CHECK_MSG(out.find("names no recording format") != std::string::npos, out);
  CHECK_MSG(out.find(".mvd2") != std::string::npos, out);
  for (const shooters_edge::net::NetModule* m : shooters_edge::net::net_modules()) {
    if (m->demo_convert == nullptr || m->record_ext == nullptr) continue;
    const std::string to = std::string("new.") + m->record_ext;
    CHECK(run({"demos", "convert", "old.dem", to}, out, root) != 0);
    CHECK_MSG(out.find("names no recording format") == std::string::npos, out);
  }
  fs::remove_all(root, ec);
}

TEST(demos_go_to_the_games_own_packing_and_back) {
  const fs::path root = fs::temp_directory_path() / "ge_secli_demos_packing";
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "id1");
  const auto rec = sc::write_multiview_match(sc::highlight_match());
  std::ofstream(root / "id1" / "final.mvd", std::ios::binary)
      .write(reinterpret_cast<const char*>(rec.data()), static_cast<std::streamsize>(rec.size()));
  const auto same = [&](const char* name) {
    std::ifstream in(root / "id1" / name, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {}) == rec;
  };
  std::string out;
  CHECK_MSG(run({"demos", "convert", "final.mvd", "small.mvdz"}, out, root) == 0, out);
  CHECK(fs::file_size(root / "id1" / "small.mvdz") * 2 < rec.size());
  CHECK_MSG(run({"demos", "convert", "small.mvdz", "again.mvd"}, out, root) == 0, out);
  CHECK(same("again.mvd"));
  CHECK_MSG(run({"demos", "unpack", "small.mvdz"}, out, root) == 0, out);
  CHECK(same("small.mvd"));
  CHECK(run({"demos", "convert", "final.mvd", "old.qwz"}, out, root) != 0);
  CHECK_MSG(out.find("never written") != std::string::npos, out);
  CHECK_MSG(run({"demos", "pack", "final"}, out, root) == 0, out);
  CHECK_MSG(run({"demos", "convert", "final.ged", "from-ged.mvdz"}, out, root) == 0, out);
  CHECK(fs::file_size(root / "id1" / "from-ged.mvdz") ==
        fs::file_size(root / "id1" / "small.mvdz"));
  fs::remove_all(root, ec);
}
