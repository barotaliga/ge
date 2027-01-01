// The game CLI's frame and its commands on Shooter's Edge's Spec: help, the catalog and the skill
// cover every row, refusals keep the answer's shape, the browser, one server's players and the
// remote console against a stand-in server on the loopback, a match a rendezvous on the loopback
// lists found with its reach, hosting and joining as dry runs (listed too), a
// started program asked after and stopped, a hosted server's record, the logs, the demos, and
// classic enhance's content refusing a folder with no packs.
//
// ge:summary Tests the game CLI: catalog, skill, refusals, servers, players, rcon, host, join
// ge:keywords test gamecli secli help catalog skill servers players rcon host join
// ge:keywords spawn_detached process_alive process_stop demos content logs demos-pack ged
// ge:skill agent-interface testing
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>

#include "bsp/write.hpp"
#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "core/json_read.hpp"
#include "net/hosting.hpp"
#include "net/rendezvous.hpp"
#include "net/udp_socket.hpp"
#include "server/process.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/net/native.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace gn = ge::net;

namespace {

fs::path fresh(const char* name) {
  const fs::path p = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p, ec);
  return p;
}

// The game's Spec without the masters shipped with it, so no test asks the internet's.
const gc::Spec& se() {
  static const gc::Spec spec = [] {
    gc::Spec s = shooters_edge::cli::spec();
    s.masters.shipped = {};
    return s;
  }();
  return spec;
}

// The per-user folder (gc::prefs_dir: the series' shared settings, sb_masters among them) under
// `root` too, so a machine's own settings never reach a test (a player's masters would make it ask
// the internet).
void own_home(const fs::path& root) {
  const std::string home = (root / "home").string();
#ifdef _WIN32
  _putenv_s("APPDATA", home.c_str());
#else
  setenv("HOME", home.c_str(), 1);
  setenv("XDG_DATA_HOME", home.c_str(), 1);
#endif
}

// Every call names its own install and its own state and logs, never the machine's.
int run(std::vector<std::string> args, std::string& out, const fs::path& root) {
  own_home(root);
  args.insert(args.begin(),
              {"--fs_basegame=q1", "--fs_basedir_q1=" + root.string(),
               "--state=" + (root / "state").string(), "--logs=" + (root / "logs").string()});
  return gc::run(se(), args, out, (root / "bin").string());
}

ge::core::FlatJson parse(const std::string& out) {
  ge::core::FlatJson j;
  std::string error;
  if (!ge::core::read_flat(out, j, error, true)) ge::test::fail(__FILE__, __LINE__, error + out);
  return j;
}

// A server on the loopback answering the status query and the remote console as a classic
// server does, for `seconds`.
struct StandIn {
  gn::UdpSocket sock;
  std::atomic<bool> stop{false};
  std::thread thread;

  // The words after the four 0xff bytes, answered as such a server would ("": no answer).
  static std::string answer(const std::string& asked) {
    const auto starts = [&asked](const char* with) { return asked.rfind(with, 0) == 0; };
    if (starts("status"))
      return "\\hostname\\Friday frags\\map\\e1m2\\maxclients\\8\\deathmatch\\1\n"
             "3 12 5 40 \"Ann\" \"base\" 4 4 \"red\"\n"
             "4 7 3 55 \"Bo\" \"base\" 13 13 \"blue\"\n";
    const std::string good = "rcon secret ";
    if (starts("rcon secret set ")) return "\n";  // a setting taken: nothing to say
    if (starts(good.c_str())) return "ran: " + asked.substr(good.size()) + "\n";
    if (starts("rcon ")) return "Bad rcon_password.\n";
    return "";
  }

  void serve() {
    std::array<uint8_t, 1500> packet{};
    while (!stop) {
      gn::Address from;
      const int got = gn::udp_receive(sock, packet.data(), packet.size(), from);
      const std::string said =
          got > 4 ? std::string(reinterpret_cast<const char*>(packet.data()) + 4, size_t(got) - 4)
                  : "";
      // a client may end its words with a NUL: they stop there
      const std::string reply = said.empty() ? "" : answer(said.substr(0, said.find('\0')));
      if (reply.empty()) {
        if (got <= 4) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        continue;
      }
      const std::string datagram = "\xff\xff\xff\xffn" + reply;
      gn::udp_send(sock, from, reinterpret_cast<const uint8_t*>(datagram.data()), datagram.size());
    }
  }

  bool open() {
    std::string error;
    if (!gn::udp_open(sock, gn::loopback_v4(0), &error)) return false;
    thread = std::thread([this] { serve(); });
    return true;
  }
  std::string address() const { return "127.0.0.1:" + std::to_string(sock.local.port); }
  ~StandIn() {
    stop = true;
    if (thread.joinable()) thread.join();
    gn::udp_close(sock);
  }
};

}  // namespace

TEST(help_catalog_and_skill_cover_every_row) {
  const fs::path root = fresh("ge_gamecli_help");
  std::string out;
  CHECK(run({"help", "--json"}, out, root) == 0);
  const ge::core::FlatJson j = parse(out);
  std::vector<std::string> names;
  for (int i = 0; j.count("result.commands." + std::to_string(i) + ".name") != 0; i++)
    names.push_back(j.at("result.commands." + std::to_string(i) + ".name").text);
  for (const char* want : {"settings set", "servers", "players", "rcon", "host", "host stop",
                           "join", "logs", "content", "demos play", "demos pack", "demos unpack",
                           "pak ls", "pak extract", "pak build", "pak convert", "pak sum"})
    CHECK_MSG(std::find(names.begin(), names.end(), want) != names.end() ||
                  (!SE_CLASSIC_ENHANCE && std::string_view(want) == "content"),
              want);  // content is classic enhance's, left out with it
  CHECK(run({"skill"}, out, root) == 0);
  CHECK(out.rfind("---\nname: shooters-edge\n", 0) == 0);
  for (const std::string& n : names)
    CHECK_MSG(out.find("`secli " + n) != std::string::npos, "skill lacks " + n);
  CHECK(run({"help", "servers"}, out, root) == 0);
  CHECK(out.find("--has=<text>") != std::string::npos);
  // Asked of a command itself, and of a group by its first word: the same answer.
  const auto asks_as = [&](const std::vector<std::string>& flag, const std::string& command) {
    std::string said, helped;
    CHECK_MSG(run(flag, said, root) == 0 && run({"help", command}, helped, root) == 0, said);
    CHECK_MSG(said == helped, said);
  };
  asks_as({"servers", "--help"}, "servers");
  asks_as({"settings", "set", "fov", "--help"}, "settings set");
  asks_as({"settings", "--help"}, "settings");
  CHECK(run({"--help"}, out, root) == 0);
  CHECK(out.find("settings set") != std::string::npos);
  CHECK(run({"fly", "--help"}, out, root) == 2);
  ge::test::clear_dir(root);
}

// The toolkit's pak group (engine/cli/toolkit) runs in the player's CLI through the same body as
// `ge pak`: its flags are known to the check and the help, and its answer names the CLI.
TEST(the_toolkit_pak_group_runs_as_the_players_cli) {
  const fs::path root = fresh("ge_gamecli_pak");
  fs::create_directories(root / "src");
  std::ofstream(root / "src/a.cfg", std::ios::binary) << "bind x jump\n";
  const std::string pak = (root / "mine.pak").string();
  std::string out;
  CHECK(run({"pak", "build", (root / "src").string(), "--out=" + pak}, out, root) == 0);
  CHECK(run({"pak", "ls", pak, "--sha256", "--json"}, out, root) == 0);
  const ge::core::FlatJson j = parse(out);
  CHECK(j.at("command").text == "secli pak ls");
  CHECK(j.at("result.files.0.path").text == "a.cfg");
  CHECK(j.at("next").text.rfind("secli pak extract ", 0) == 0);
  CHECK(run({"pak", "ls", pak, "--sha265"}, out, root) == 2);  // a typo is refused, not ignored
  CHECK(run({"help", "pak sum"}, out, root) == 0);
  CHECK(out.find("--check=<sums>") != std::string::npos);
  ge::test::clear_dir(root);
}

TEST(the_toolkit_qc_group_runs_in_the_players_cli) {
  // A mod's author builds and runs QC with the game's own CLI: the quakec plugin's tool runs in
  // secli's process, and the answers name secli.
  const fs::path root = fresh("ge_gamecli_qc");
  std::ofstream(root / "progs.src") << "out.dat\na.qc\n";
  std::ofstream(root / "a.qc") << "float(float n) twice = {\n  return n * 2;\n};\n";
  std::string out;
  CHECK(run({"qc", "build", (root / "progs.src").string(), "--json"}, out, root) == 0);
  ge::core::FlatJson j = parse(out);
  CHECK(j.at("command").text == "secli qc build");
  CHECK(j.at("next").text.rfind("secli qc disasm ", 0) == 0);
  CHECK(fs::exists(root / "out.dat"));
  CHECK(run({"qc", "run", (root / "out.dat").string(), "--function=twice", "--args=21"}, out,
            root) == 0);
  CHECK_MSG(out.find("42") != std::string::npos, out);
  CHECK(run({"qc", "run", (root / "out.dat").string(), "--fuction=twice"}, out, root) == 2);
  ge::test::clear_dir(root);
}

TEST(the_toolkit_map_group_runs_in_the_players_cli) {
  // A mapper reads a map with the game's own CLI: the bsp plugin's tool runs in secli's
  // process, and the answers name secli.
  const fs::path root = fresh("ge_gamecli_map");
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bytes, &error));
  std::ofstream(root / "one.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  std::string out;
  CHECK(run({"map", "info", (root / "one.bsp").string(), "--json"}, out, root) == 0);
  ge::core::FlatJson j = parse(out);
  CHECK(j.at("command").text == "secli map info");
  CHECK(j.at("next").text.rfind("secli map ents ", 0) == 0);
  CHECK(run({"map", "slice", (root / "one.bsp").string(), "--z=0"}, out, root) == 0);
  // A name that is no file is a map of the player's own game.
  const fs::path maps = root / "id1" / "maps";
  fs::create_directories(maps);
  fs::copy_file(root / "one.bsp", maps / "one.bsp");
  CHECK_MSG(run({"map", "ents", "one"}, out, root) == 0, out);
  CHECK(run({"map", "info", (root / "one.bsp").string(), "--deepest"}, out, root) == 2);
  ge::test::clear_dir(root);
}

TEST(refusals_keep_the_answer_shape) {
  const fs::path root = fresh("ge_gamecli_refuse");
  std::string out;
  CHECK(run({"fly", "--json"}, out, root) == 2);
  ge::core::FlatJson j = parse(out);
  CHECK(j["ok"].boolean == false && j["exit"].text == "2");
  CHECK(j["next"].text == "secli help");
  CHECK(run({"servers", "--colour=red", "--json"}, out, root) == 2);
  j = parse(out);
  CHECK(j["error"].text.find("--colour") != std::string::npos);
  CHECK(run({"players"}, out, root) == 2);
  ge::test::clear_dir(root);
}

TEST(servers_players_and_rcon_on_the_loopback) {
  const fs::path root = fresh("ge_gamecli_servers");
  StandIn s;
  if (!s.open()) {
    ge::test::skip("no loopback socket here");
    return;
  }
  std::string out;
  CHECK(run({"servers", "--lan=0", "--server=" + s.address(), "--wait=3", "--json"}, out, root) ==
        0);
  ge::core::FlatJson j = parse(out);
  CHECK_MSG(j["result.servers.0.name"].text == "Friday frags", out);
  CHECK(j["result.servers.0.map"].text == "e1m2");
  CHECK(j["result.servers.0.mode"].text == "ffa");
  CHECK(j["result.servers.0.players"].text == "2");
  CHECK(j["result.servers.0.from"].text == "named");
  CHECK_MSG(j["result.masters"].number == 0, out);  // none but this machine is asked
  // A filter that passes none.
  CHECK(run({"servers", "--lan=0", "--server=" + s.address(), "--has=ctf", "--json"}, out, root) ==
        0);
  CHECK(parse(out).count("result.servers.0.name") == 0);
  CHECK(run({"players", s.address(), "--json"}, out, root) == 0);
  j = parse(out);
  CHECK(j["result.players.0.name"].text == "Ann" && j["result.players.0.frags"].text == "12");
  CHECK(j["result.players.1.team"].text == "blue");
  CHECK(run({"server", "info", s.address(), "--json"}, out, root) == 0);
  CHECK(parse(out)["result.keys.deathmatch"].text == "1");
  CHECK(run({"--json", "rcon", s.address(), "--password=secret", "--", "kick", "Bo"}, out, root) ==
        0);
  CHECK_MSG(parse(out)["result.reply"].text == "ran: kick Bo\n", out);
  CHECK(run({"rcon", s.address(), "status"}, out, root) == 1);  // no password anywhere
  // The password from a file's first line, and a command that worked without a word says so.
  const std::string file = (root / "rcon.txt").string();
  std::ofstream(file, std::ios::binary) << "secret\r\nnot this\n";
  CHECK(run({"rcon", s.address(), "--password-file=" + file, "--", "status"}, out, root) == 0);
  CHECK_MSG(out == "ran: status\n", out);
  CHECK(run({"rcon", s.address(), "--password-file=" + file, "--", "set", "fraglimit", "20"}, out,
            root) == 0);
  CHECK_MSG(out == "done: " + s.address() + " ran 'set fraglimit 20' and had nothing to say\n",
            out);
  std::ofstream(file, std::ios::binary) << "\n";
  CHECK(run({"rcon", s.address(), "--password-file=" + file, "status"}, out, root) == 1);
  CHECK(run({"rcon", s.address(), "--password-file=" + file + ".none", "status"}, out, root) == 1);
  CHECK(run({"rcon", s.address(), "--password=x", "--password-file=" + file, "status"}, out,
            root) == 2);
  // A server that does not answer is said with the next step.
  CHECK(run({"players", "127.0.0.1:1", "--wait=0.3", "--json"}, out, root) == 1);
  CHECK(parse(out)["error"].text.find("did not answer") != std::string::npos);
  ge::test::clear_dir(root);
}

namespace {

// A rendezvous on the loopback and a QuakeWorld match listed there whose node answers no status
// query (a home router's way), each updated on a thread of its own by the wall clock.
struct ListedMatch {
  gn::Transport rv_t, host_t;
  gn::Rendezvous rv;
  gn::Node n;
  gn::Hosting h;
  std::atomic<bool> stop{false};
  std::thread thread;
  bool open() {
    std::string error;
    if (!gn::open_udp_transport(rv_t, gn::loopback_v4(0), &error) ||
        !gn::open_udp_transport(host_t, gn::loopback_v4(0), &error))
      return false;
    gn::rendezvous_init(rv, {}, rv_t);
    gn::NodeConfig nc;
    nc.protocol = shooters_edge::net::native_protocol();
    nc.accept = true;
    nc.seed = 7;
    gn::node_init(n, nc, host_t);
    gn::HostingConfig hc;
    hc.protocol = shooters_edge::net::listing_protocol("qw");
    hc.name = "behind the router";
    hc.rendezvous = rv_t.local;
    hc.seed = 7;
    hc.max_players = 8;
    gn::hosting_start(h, hc, n, nullptr, nullptr, 0);
    thread = std::thread([this] {
      const auto t0 = std::chrono::steady_clock::now();
      while (!stop) {
        const int64_t now = std::chrono::duration_cast<std::chrono::microseconds>(
                                std::chrono::steady_clock::now() - t0)
                                .count();
        gn::rendezvous_update(rv, now);
        gn::node_update(n, now);
        gn::hosting_update(h, now);
        gn::node_flush(n, now);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    });
    return true;
  }
  std::string address() const { return "127.0.0.1:" + std::to_string(rv_t.local.port); }
  ~ListedMatch() {
    stop = true;
    if (thread.joinable()) thread.join();
    gn::hosting_stop(h, 0);
    gn::close_transport(host_t);
    gn::close_transport(rv_t);
  }
};

}  // namespace

// `servers --rendezvous`: a match the rendezvous lists is shown though it never answers, with the
// `reach` that `join --reach` takes; the join's words carry it to the window as cl_reach.
TEST(servers_shows_a_listed_match_and_join_reaches_it) {
  const fs::path root = fresh("ge_gamecli_listed");
  ListedMatch m;
  if (!m.open()) {
    ge::test::skip("no loopback socket here");
    return;
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(300));  // registered and advertised
  std::string out;
  CHECK(run({"servers", "--lan=0", "--rendezvous=" + m.address(), "--wait=2", "--json"}, out,
            root) == 0);
  ge::core::FlatJson j = parse(out);
  CHECK_MSG(j["result.servers.0.name"].text == "behind the router", out);
  CHECK(j["result.servers.0.from"].text == "rendezvous");
  CHECK(j.count("result.servers.0.sealed") == 1 && !j["result.servers.0.sealed"].boolean);
  const std::string reach = j["result.servers.0.reach"].text;
  CHECK_MSG(!reach.empty() && reach != "0", out);
  CHECK(j["result.rendezvous"].text == m.address());
  CHECK_MSG(j["next"].text.find("--reach=" + reach) != std::string::npos, j["next"].text);
  const std::string address = j["result.servers.0.address"].text;
  CHECK(run({"join", address, "--reach=" + reach, "--rendezvous=" + m.address(), "--dry-run",
             "--json"},
            out, root) == 0);
  const std::string cmd = parse(out)["result.command"].text;
  CHECK_MSG(cmd.find("+set sb_rendezvous " + m.address() + " +set cl_reach " + reach + "@" +
                     address + " +connect " + address) != std::string::npos,
            cmd);
  ge::test::clear_dir(root);
}

TEST(host_and_join_as_dry_runs) {
  const fs::path root = fresh("ge_gamecli_dry");
  std::string out;
  CHECK(run({"host", "--dedicated", "--map=dm4", "--name=Friday", "--password=pw", "--dry-run",
             "--json"},
            out, root) == 0);
  ge::core::FlatJson j = parse(out);
  const std::string cmd = j["result.command"].text;
  CHECK(cmd.find("sesv") != std::string::npos);
  CHECK(cmd.find("--root=" + root.string()) != std::string::npos);
  CHECK(cmd.find("--map=dm4") != std::string::npos && cmd.find("--for=0") != std::string::npos);
  CHECK_MSG(cmd.find("--commands=") != std::string::npos, cmd);  // the console `host send` uses
  CHECK_MSG(cmd.find("pw") == std::string::npos && cmd.find("--password=***") != std::string::npos,
            cmd);
  CHECK(run({"host", "--map=e1m2", "--maxclients=4", "--dry-run", "--json"}, out, root) == 0);
  const std::string listen = parse(out)["result.command"].text;
  CHECK_MSG(listen.find("+sv deathmatch 1 +sv maxclients 4 +map e1m2") != std::string::npos,
            listen);
// The window's program first, its words after it (they once took its place).
#ifdef _WIN32
  const std::string program = (root / "bin" / "se.exe").string();
#else
  const std::string program = (root / "bin" / "se").string();
#endif
  CHECK_MSG(listen.rfind(program + " -game ", 0) == 0, listen);
  // The window's own server takes the name and the password as its hosting settings.
  CHECK(run({"host", "--map=dm6", "--name=Friday night", "--password=moon", "--dry-run", "--json"},
            out, root) == 0);
  const std::string named = parse(out)["result.command"].text;
  CHECK_MSG(
      named.find("+sv_hostname \"Friday night\" +sv_password *** +map dm6") != std::string::npos,
      named);
  CHECK_MSG(named.find("moon") == std::string::npos, named);
  CHECK(run({"join", "10.0.0.5:27500", "--dry-run", "--json"}, out, root) == 0);
  CHECK(parse(out)["result.command"].text.find("+connect 10.0.0.5:27500") != std::string::npos);
  CHECK(parse(out)["result.command"].text.rfind((root / "bin" / "se").string(), 0) == 0);
  CHECK(run({"host", "--port=70000"}, out, root) == 2);
  // A program that is not there is said, with the flag that points at it.
  CHECK(run({"join", "10.0.0.5"}, out, root) == 1);
  CHECK(out.find("--bin=") != std::string::npos);
  ge::test::clear_dir(root);
}

#if SE_BUILT_Q2
TEST(the_dedicated_server_and_its_settings_are_the_game_played_s) {
  const fs::path root = fresh("ge_gamecli_dedicated_game");
  own_home(root);
  const auto q2 = [&root](std::vector<std::string> args, std::string& out) {
    args.insert(args.begin(),
                {"--fs_basegame=q2", "--fs_basedir_q2=" + root.string(),
                 "--state=" + (root / "state").string(), "--logs=" + (root / "logs").string()});
    return gc::run(se(), args, out, (root / "bin").string());
  };
  std::string out;
  CHECK_MSG(q2({"host", "--dedicated", "--map=q2dm1", "--dry-run", "--json"}, out) == 0, out);
  const std::string cmd = parse(out)["result.command"].text;
  CHECK_MSG(cmd.find("+set fs_basegame q2") != std::string::npos, cmd);
  CHECK_MSG(q2({"server", "set", "timelimit", "20"}, out) == 0, out);
  CHECK(fs::is_regular_file(root / "baseq2" / "server.cfg") && !fs::exists(root / "id1"));
  ge::test::clear_dir(root);
}
#endif

TEST(host_open_port_asks_the_router_for_a_dedicated_server_and_the_window) {
  const fs::path root = fresh("ge_gamecli_open_port");
  std::string out;
  CHECK(run({"host", "--dedicated", "--open-port", "--gateway=192.168.1.1", "--dry-run", "--json"},
            out, root) == 0);
  const std::string cmd = parse(out)["result.command"].text;
  CHECK_MSG(cmd.find("+set sv_open_port 1") != std::string::npos, cmd);
  CHECK_MSG(cmd.find("+set sv_gateway 192.168.1.1") != std::string::npos, cmd);
  // The window's own server asks it too, by the same names.
  CHECK(run({"host", "--open-port", "--gateway=192.168.1.1", "--dry-run", "--json"}, out, root) ==
        0);
  const std::string window = parse(out)["result.command"].text;
  CHECK_MSG(window.find("+sv_open_port 1 +sv_gateway 192.168.1.1 +map") != std::string::npos,
            window);
  // --listed: both list the game at the rendezvous, found even behind a home router.
  CHECK(run({"host", "--dedicated", "--listed=rv.example:3478", "--dry-run", "--json"}, out,
            root) == 0);
  const std::string listed = parse(out)["result.command"].text;
  CHECK_MSG(listed.find("+set sv_rendezvous rv.example:3478 +set sv_visibility listed") !=
                std::string::npos,
            listed);
  CHECK(run({"host", "--listed=rv.example:3478", "--dry-run", "--json"}, out, root) == 0);
  const std::string own = parse(out)["result.command"].text;
  CHECK_MSG(
      own.find("+sv_rendezvous rv.example:3478 +sv_visibility listed +map") != std::string::npos,
      own);
  ge::test::clear_dir(root);
}

#ifndef _WIN32
TEST(a_started_program_is_kept_listed_and_stopped) {
  const fs::path root = fresh("ge_gamecli_host");
  fs::create_directories(root / "bin");
  fs::create_directories(root / "logs");
  long pid = 0;
  std::string error;
  const std::string log = (root / "logs" / "sh.log").string();
  CHECK_MSG(ge::server::spawn_detached({"/bin/sh", "-c", "echo started; exec sleep 30"}, "", log,
                                       pid, error),
            error);
  CHECK(ge::server::process_alive(pid));
  for (int i = 0; i < 200 && fs::file_size(log) == 0; i++)
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  CHECK(ge::server::process_stop(pid, 2000, error));
  CHECK(!ge::server::process_alive(pid));
  {
    std::ifstream f(log);
    std::string line;
    std::getline(f, line);
    CHECK(line == "started");
  }
  // A stand-in for the dedicated server: it runs and never answers, so `host` says it started
  // but does not answer yet, `host list` sees it run and `host stop` ends it.
  const fs::path server = root / "bin" / "sesv";
  std::ofstream(server) << "#!/bin/sh\necho \"serving $*\"\nexec sleep 600\n";
  fs::permissions(server, fs::perms::owner_all);
  std::string out;
  CHECK_MSG(run({"host", "--dedicated", "--port=27931", "--json"}, out, root) == 0, out);
  ge::core::FlatJson j = parse(out);
  CHECK(j["result.answering"].boolean == false);
  CHECK(run({"host", "--dedicated", "--port=27931"}, out, root) == 1);  // the port is taken
  CHECK(run({"host", "list", "--json"}, out, root) == 0);
  j = parse(out);
  CHECK(j["result.servers.0.port"].text == "27931" && j["result.servers.0.running"].boolean);
  CHECK(run({"logs", "--json"}, out, root) == 0);
  CHECK(parse(out)["result.logs.0.name"].text == "dedicated-27931");
  CHECK(run({"logs", "dedicated-27931", "--json"}, out, root) == 0);
  CHECK(parse(out)["result.text"].text.find("serving --root=") != std::string::npos);
  // A console line by the record; the stand-in never reads it, but it is there for a server to.
  CHECK_MSG(run({"host", "send", "27931", "mod", "arena", "--json"}, out, root) == 0, out);
  CHECK(parse(out)["result.line"].text == "mod arena");
  CHECK(run({"host", "send", "27932", "mod", "arena"}, out, root) == 1);  // nothing there
  CHECK(run({"host", "stop", "27931"}, out, root) == 0);
  CHECK(run({"host", "list", "--json"}, out, root) == 0);
  CHECK(parse(out).count("result.servers.0.port") == 0);
  // A stand-in for the window hosting: `host send` reaches it through its console file too, which
  // it was handed as -commands, and the answer names the window's log.
  const fs::path window = root / "bin" / "se";
  std::ofstream(window) << "#!/bin/sh\necho \"window $*\"\nexec sleep 600\n";
  fs::permissions(window, fs::perms::owner_all);
  CHECK_MSG(run({"host", "--port=27933", "--map=dm6", "--json"}, out, root) == 0, out);
  const fs::path console = root / "state" / "console-27933.txt";
  CHECK_MSG(parse(out)["result.command"].text.find("-commands " + fs::absolute(console).string()) !=
                std::string::npos,
            out);
  CHECK_MSG(run({"host", "send", "27933", "sv_countdown", "4", "--json"}, out, root) == 0, out);
  j = parse(out);
  CHECK(j["result.kind"].text == "listen" && j["result.line"].text == "sv_countdown 4");
  CHECK(j["next"].text.find("logs listen-27933") != std::string::npos);
  {
    std::ifstream f(console);
    std::string line;
    std::getline(f, line);
    CHECK_MSG(line == "sv_countdown 4", line);
  }
  CHECK(run({"host", "stop", "27933"}, out, root) == 0);
  ge::test::clear_dir(root);
}
#endif

TEST(path_demos_and_content) {
  const fs::path root = fresh("ge_gamecli_where");
  fs::create_directories(root / "id1" / "demos");
  std::ofstream(root / "id1" / "final.mvd") << "x";
  std::ofstream(root / "id1" / "demos" / "duel.mvdz") << "xy";
  std::ofstream(root / "id1" / "notes.txt") << "no";
  std::string out;
  CHECK(run({"path", "--json"}, out, root) == 0);
  ge::core::FlatJson j = parse(out);
  CHECK(j["result.settings"].text.find("settings") != std::string::npos);
  CHECK(j["result.catalog"].boolean == false);
  CHECK(run({"demos", "--json"}, out, root) == 0);
  j = parse(out);
  CHECK(j["result.demos.0.name"].text == "duel" || j["result.demos.0.name"].text == "final");
  CHECK(j.count("result.demos.1.name") == 1 && j.count("result.demos.2.name") == 0);
  CHECK(run({"demos", "play", "nothing"}, out, root) == 1);
#if SE_CLASSIC_ENHANCE
  // No packs in the folder: refused with the next step.
  CHECK(run({"content", "--json"}, out, root) == 1);
  CHECK(parse(out)["ok"].boolean == false);
#endif
  ge::test::clear_dir(root);
}

// `path <name>` lists one place's files newest first, with only the endings the place keeps;
// `--path-only` prints the bare path for a script (`--files`: the files' paths); a game's word
// first scopes to that game; an unknown name is a usage error that lists the names.
TEST(path_lists_one_place_and_scopes_to_a_game) {
  const fs::path root = fresh("ge_gamecli_path");
  const fs::path shots = root / "id1" / "screenshots";
  fs::create_directories(shots);
  std::ofstream(shots / "old.png") << "a";
  std::ofstream(shots / "new.jpg") << "bb";
  std::ofstream(shots / "notes.txt") << "no";
  const auto now = fs::file_time_type::clock::now();
  fs::last_write_time(shots / "old.png", now - std::chrono::hours(2));
  fs::last_write_time(shots / "new.jpg", now - std::chrono::hours(1));
  std::string out;
  CHECK(run({"path", "--json"}, out, root) == 0);
  ge::core::FlatJson j = parse(out);
  CHECK_MSG(j["result.game"].text == "Quake", out);
  bool listed = false;
  for (int i = 0; j.count("result.places." + std::to_string(i) + ".name") == 1; i++)
    listed = listed || j["result.places." + std::to_string(i) + ".name"].text == "screenshots";
  CHECK(listed);
  CHECK(run({"path", "screenshots", "--json"}, out, root) == 0);
  j = parse(out);
  CHECK(j["result.exists"].boolean && j["result.folder"].boolean);
  CHECK_MSG(j["result.files.0.name"].text == "new.jpg", out);
  CHECK(j["result.files.1.name"].text == "old.png");
  CHECK(j.count("result.files.2.name") == 0);  // notes.txt is no picture
  CHECK(run({"path", "q1", "screenshots", "--path-only"}, out, root) == 0);
  CHECK_MSG(fs::equivalent(out.substr(0, out.size() - 1), shots), out);
  CHECK(out.find('\n') == out.size() - 1);
  CHECK(run({"path", "screenshots", "--path-only", "--files"}, out, root) == 0);
  CHECK_MSG(out.find("new.jpg") < out.find("old.png") && out.find("notes") == std::string::npos,
            out);
  CHECK(run({"path", "saves", "--path-only"}, out, root) == 1);  // not there yet: exit 1
  CHECK(run({"path", "quake2", "--json"}, out, root) == 0);
  CHECK_MSG(parse(out)["result.game"].text == "Quake II", out);
  CHECK(run({"path", "nowhere"}, out, root) == 2);
  CHECK(out.find("screenshots") != std::string::npos && out.find("quake3") != std::string::npos);
  ge::test::clear_dir(root);
}

// A machine where the window never ran: Shooter's Edge's own folder is made by the first command,
// so `path` and a setting work at once; an install the player named that is not there is refused.
TEST(the_first_command_on_a_new_machine_makes_the_games_own_folder) {
  const fs::path root = fresh("ge_gamecli_first");
  own_home(root);
  const std::vector<std::string> own = {"--state=" + (root / "state").string(),
                                        "--logs=" + (root / "logs").string()};
  auto run_own = [&](std::vector<std::string> args, std::string& out) {
    args.insert(args.begin(), own.begin(), own.end());
    return gc::run(se(), args, out, (root / "bin").string());
  };
  std::string out;
  CHECK(run_own({"path", "--json"}, out) == 0);
  ge::core::FlatJson j = parse(out);
  CHECK(j["result.install_exists"].boolean == true);
  CHECK(fs::is_directory(j["result.install"].text));
  CHECK(run_own({"settings", "set", "sensitivity", "4.5", "--json"}, out) == 0);
  CHECK(run_own({"settings", "get", "sensitivity", "--json"}, out) == 0);
  CHECK(parse(out)["result.value"].text == "4.5");
  CHECK(run_own({"--fs_basegame=q1", "--fs_basedir_q1=" + (root / "no-such").string(), "path",
                 "--json"},
                out) == 1);
  CHECK(parse(out)["error"].text.find("is not a folder") != std::string::npos);
  CHECK(!fs::exists(root / "no-such"));
  ge::test::clear_dir(root);
}

TEST(demos_pack_and_unpack_a_replay_file) {
  const fs::path root = fresh("ge_gamecli_pack");
  fs::create_directories(root / "id1");
  namespace sc = shooters_edge::client;
  const auto rec = sc::write_multiview_demo(sc::loop_script("halls", {64, 32, 24}, 160, 600));
  std::ofstream(root / "id1" / "final.mvd", std::ios::binary)
      .write(reinterpret_cast<const char*>(rec.data()), static_cast<std::streamsize>(rec.size()));
  std::string out;
  CHECK_MSG(run({"demos", "pack", "final", "--json"}, out, root) == 0, out);
  ge::core::FlatJson j = parse(out);
  CHECK(j["result.format"].text == "multiview");
  CHECK(fs::exists(root / "id1" / "final.ged"));
  CHECK(run({"demos", "pack", "final"}, out, root) == 1);  // final.ged is already there
  fs::rename(root / "id1" / "final.mvd", root / "id1" / "kept.mvd");
  CHECK_MSG(run({"demos", "unpack", "final", "--json"}, out, root) == 0, out);
  {
    // Closed before the folder is removed: Windows refuses to delete a file that is open.
    std::ifstream in(root / "id1" / "final.mvd", std::ios::binary);
    const std::vector<uint8_t> back((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
    CHECK(back == rec);
  }
  CHECK(run({"demos", "unpack", "kept"}, out, root) == 1);  // not a replay file
  ge::test::clear_dir(root);
}
