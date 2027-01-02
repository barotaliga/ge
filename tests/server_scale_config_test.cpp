// server/scale_config.hpp: scaling.cfg as it is first written reads back as the defaults, a game
// the program has no row for takes settings of its own, a file that does not read changes nothing,
// and the limits are worked out from the machine.
//
// ge:summary Test: scaling.cfg written, read, refused, and the limits worked out
// ge:keywords test server scaling scaling-cfg load_scale_cfg scale_limits
// ge:skill net testing
#include "server/scale_config.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "server/sample.hpp"
#include "temp_dir.hpp"

using namespace ge::server;
namespace fs = std::filesystem;

namespace {

constexpr ScaleEntry kGames[] = {{"aa", "Alpha", 1000, "+set game aa"}, {"bb", "Beta", 2000, ""}};

ServerGame two_games() {
  ServerGame g = sample_game();
  g.scale_games = kGames;
  g.scale_count = 2;
  return g;
}

std::string file(const std::string& text) {
  const fs::path dir = fs::temp_directory_path() / "ge_scale_config_test";
  fs::create_directories(dir);
  const fs::path p = dir / "scaling.cfg";
  std::ofstream(p, std::ios::binary) << text;
  return p.string();
}

std::string served(const ScaleSettings& s) {
  std::vector<const ScaleGameSettings*> out;
  std::string error, said;
  if (!scale_served(s, out, error)) return error;
  for (const ScaleGameSettings* g : out)
    said += (said.empty() ? "" : " ") + g->id + ":" + std::to_string(g->port);
  return said;
}

}  // namespace

TEST(scale_cfg_first_file_reads_back_as_the_defaults) {
  const ServerGame g = two_games();
  ScaleSettings s;
  std::string error;
  CHECK_MSG(load_scale_cfg(file(scale_cfg_text(g)), g, s, error), error);
  CHECK(served(s) == "aa:1000 bb:2000");
  CHECK(s.all[0].ports == "1000-1007" && s.all[0].count == kScalePorts);
  CHECK(s.max_servers == 16 && s.max_cpu == 0 && s.max_memory == 0 && s.close_after_s == 60);
  CHECK(s.all[0].own_args == "+set game aa");
  // A program of one game serves that one on its own port.
  CHECK_MSG(load_scale_cfg(file(scale_cfg_text(sample_game())), sample_game(), s, error), error);
  CHECK(s.all.size() == 1 && s.all[0].port == sample_game().default_port);
}

TEST(scale_cfg_settings_and_a_game_of_its_own) {
  const ServerGame g = two_games();
  ScaleSettings s;
  std::string error;
  CHECK_MSG(load_scale_cfg(
                file("scale_games \"bb cc\" // two\nscale_max_servers 5\nscale_max_players 40\n"
                     "scale_max_cpu 50\nscale_max_memory 900\nscale_close_after 60\n"
                     "scope cc {\n  scale_port 3000\n"
                     "  scale_args \"+set game cc --map=x\"\n}\n"
                     "scope bb\nscale_max_servers 2\nscale_max_players 8\n"),
                g, s, error),
            error);
  CHECK_MSG(served(s) == "bb:2000 cc:3000", served(s));
  CHECK(s.max_players == 40 && s.all[1].most_players == 8 && s.all[2].most_players == 0);
  CHECK(scale_limits(s, {4, 8000, 6000}).most_players == 40);
  CHECK(s.all[1].most == 2 && s.all[2].args == "+set game cc --map=x");
  MachineSize m{4, 8000, 6000};
  const ScaleLimits l = scale_limits(s, m);
  CHECK(l.most == 5 && l.cpu == 2 && l.memory_mb == 900 && l.close_after_us == 60'000'000);
  const ScaleLimits d = scale_limits(ScaleSettings{}, m);
  CHECK(d.cpu == 3 && d.memory_mb == 3000);
  CHECK(scale_limits(ScaleSettings{}, {1, 1000, 500}).cpu == 0.75);
}

TEST(scale_cfg_a_kind_is_its_game_with_a_file_of_its_own) {
  const ServerGame g = two_games();
  ScaleSettings s;
  std::string error;
  const std::string text =
      "scale_args \"+set rate 9\"\nscale_games \"aa aa_duel bb\"\n"
      "scope aa_duel {\n scale_port \"1011-1013\"\n scale_max_servers 3\n}\n"
      "scope bb { scale_args \"\" }\nscope bb_ffa { scale_port 7 }\n";
  CHECK_MSG(load_scale_cfg(file(text), g, s, error), error);
  CHECK_MSG(served(s) == "aa:1000 aa_duel:1011 bb:2000", served(s));
  CHECK(s.all[2].own_args == "+set game aa --cfg=servers/duel" && s.all[2].title == "Alpha duel");
  CHECK(s.all[2].count == 3 && scale_range_port(s.all[2].ports, 2) == 1012);
  // Outside every scope: every game's, until its own scope says something else.
  CHECK(s.all[0].args == "+set rate 9" && s.all[2].args == "+set rate 9" && s.all[1].args.empty());
  CHECK(s.all[2].most == 3 && s.all[0].most == 0 && s.max_servers == 16);
}

TEST(scale_cfg_the_hub_and_its_recordings_tv) {
  ServerGame g = two_games();
  g.scale_hub = "hub --http={port}";
  g.scale_demo_tv = "tv --port={port} --web={web} --source=hub:{hub}";
  ScaleSettings s;
  std::string error;
  CHECK_MSG(load_scale_cfg(file(scale_cfg_text(g)), g, s, error), error);
  CHECK(s.hub_on == 1 && s.demo_tv_port == 0 && served(s) == "aa:1000 bb:2000");
  // What the router is asked for, when it is.
  CHECK(s.open_ports == 0);
  CHECK_MSG(load_scale_cfg(file("scale_open_ports 1\nscale_games aa\nscope aa { scale_port 7-8 }\n"
                                "scale_hub_port 80\nscale_demo_tv_port 9\n"
                                "scale_demo_tv_web_port 90\n"),
                           g, s, error),
            error);
  std::string ports;
  for (const ScalePort& p : scale_ports(s))
    ports += (p.tcp ? " tcp" : " udp") + std::to_string(p.port);
  CHECK_MSG(ports == " udp7 udp8 tcp80 udp9 tcp90", ports);
  const auto says = [&](const std::string& text) {
    return load_scale_cfg(file(text), g, s, error) ? served(s) : error;
  };
  // A game's servers read by TV relays: TCP on its own port numbers, where the game can.
  ScaleEntry relayed = kGames[0];
  relayed.stream = "+set stream {port}";
  g.scale_games = &relayed;
  g.scale_count = 1;
  CHECK(says("scale_hub 0\nscope aa { scale_port 7-8\nscale_stream 1 }\n") == "aa:7");
  ports.clear();
  for (const ScalePort& p : scale_ports(s))
    ports += (p.tcp ? " tcp" : " udp") + std::to_string(p.port);
  CHECK_MSG(ports == " udp7 udp8 tcp7 tcp8", ports);
  g = two_games();
  g.scale_hub = "hub";
  g.scale_demo_tv = "tv";
  CHECK(says("scope aa { scale_stream 1 }\n").find("has none here") != std::string::npos);
  CHECK(says("scale_demo_tv_port 900\nscale_demo_tv_web_port 900\n") == "aa:1000 bb:2000");
  CHECK(says("scale_demo_tv_port 1007\n").find("both 1007") != std::string::npos);
  CHECK(says("scale_demo_tv_port 900\nscale_demo_tv_web_port 28080\n").find("both 28080") !=
        std::string::npos);
  CHECK(says("scale_demo_tv_web_port 900\n").find("needs scale_demo_tv_port") != std::string::npos);
  CHECK(says("scale_hub 0\nscale_demo_tv_port 900\n").find("set scale_hub 1") != std::string::npos);
  CHECK(says("scale_hub 0\nscale_demo_tv_port 900\nscale_demo_tv_args \"--playlist=a\"\n") ==
        "aa:1000 bb:2000");
}

TEST(scale_cfg_that_does_not_read_changes_nothing) {
  const ServerGame g = two_games();
  ScaleSettings s = scale_defaults(g);
  s.max_servers = 9;
  std::string error;
  const auto refused = [&](const char* text, const char* part) {
    error.clear();
    const bool ok = load_scale_cfg(file(text), g, s, error);
    CHECK_MSG(!ok && error.find(part) != std::string::npos, std::string(text) + ": " + error);
    CHECK(s.max_servers == 9);
  };
  refused("\nscale_max_server 5\n", "line 2");
  refused("scale_games cc\n", "scope cc { scale_port");
  refused("\nscope cc {\n scale_port 5\n}\n", "line 2: scope cc");
  refused("scope aa {\n scale_max_cpu 5\n}\n", "line 2");
  refused("scope aa { scale_port 2000 }\n", "give each its own ports");
  refused("scope aa { scale_port \"1998-2003\" }\n", "are both 2000");
  refused("scope aa { scale_port \"1000-999\" }\n", "write the first and the last port");
  refused("scope aa { scale_port \"1000-1256\" }\n", "at most 256");
  refused("scale_games \"a-b\"\n", "not a game's name");
  CHECK(!load_scale_cfg("/nowhere/scaling.cfg", g, s, error));
}

TEST(scale_words_keep_quoted_ones_whole) {
  const std::vector<std::string> w = scale_words("+set name \"My server\"  --map=x");
  CHECK(w.size() == 4 && w[2] == "My server" && w[3] == "--map=x");
}
