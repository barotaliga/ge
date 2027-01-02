// A multiplayer match as the server core's game (games/rtcw/net/rtcw_match_dedicated.hpp) and the
// one server game that is a match or the campaign (games/rtcw/net/rtcw_server_game.hpp): maps and
// what follows them, settings by name, bots by name and by number, kicks, and who may come in.
//
// ge:summary Tests of a hosted Return to Castle Wolfenstein match: maps, settings, bots, joining
// ge:keywords rtcw match server-game addbot bot_minplayers kick nextmap sv_maprotation password
// ge:skill net shooter
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "replay/metadata_stream.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "temp_dir.hpp"

namespace {

namespace br = ge::bsp;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;
namespace gc = ge::classic;
namespace g3 = ge::gen3;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

// Two small maps for two sides under a fresh folder; only the yard has checkpoints.
fs::path write_maps(std::string_view name) {
  const fs::path root = fs::temp_directory_path() / name;
  ge::test::clear_dir(root);
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi));
  for (const char* side : {"team_CTF_redplayer", "team_CTF_redspawn"})
    world.entities.push_back({{{"classname", side}, {"origin", "-200 0 24"}}});
  for (const char* side : {"team_CTF_blueplayer", "team_CTF_bluespawn"})
    world.entities.push_back({{{"classname", side}, {"origin", "200 0 24"}}});
  world.entities.push_back({{{"classname", "script_multiplayer"}, {"scriptname", "game_manager"}}});
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  fs::create_directories(root / "main" / "maps");
  for (const char* file : {"mp_hall.bsp", "mp_yard.bsp"})
    std::ofstream(root / "main" / "maps" / file, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  // The fort's world says it has neither the objectives nor the stopwatch: its text goes after
  // the rest of the file, where the first lump (at byte 8: its place, its length) now points.
  std::string text =
      "{\n\"classname\" \"worldspawn\"\n\"spawnflags\" \"3\"\n"
      "\"message\" \"THE FORT\"\n\"music\" \"sound/music/fort\"\n}\n";
  for (const br::Entity& e : world.entities) {
    text += "{\n";
    for (const auto& [key, value] : e.pairs)
      text.append("\"").append(key).append("\" \"").append(value).append("\"\n");
    text += "}\n";
  }
  text += '\0';
  const std::array<uint32_t, 2> lump = {uint32_t(bytes.size()), uint32_t(text.size())};
  std::memcpy(bytes.data() + 8, lump.data(), sizeof lump);
  bytes.insert(bytes.end(), text.begin(), text.end());
  std::ofstream(root / "main" / "maps" / "mp_fort.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  std::ofstream(root / "main" / "maps" / "mp_fort_cp.script") << "game_manager\n{\n}\n";
  std::ofstream(root / "main" / "maps" / "mp_yard_cp.script")
      << "game_manager\n{\n\tspawn\n\t{\n\t\twm_mapdescription \"A yard\"\n"
         "\t\twm_set_round_timelimit 8\n\t\twm_axis_respawntime 20\n\t}\n}\n";
  return root;
}

gs::ServerConfig on(const fs::path& root) {
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "mp_hall";
  c.maxclients = 8;
  c.offline = true;
  c.rules["sv_protocol"] = "classic";
  c.rules["g_warmup"] = "0";
  return c;
}

// A match with no network, by its console.
struct Match {
  const gs::ServerGame& kind = cn::rtcw_match_game();
  void* game = nullptr;
  std::string said;

  explicit Match(const gs::ServerConfig& c) {
    std::string error;
    game = kind.create(c, error);
    CHECK_MSG(game != nullptr, error);
    listen();
  }
  Match(const Match&) = delete;
  Match& operator=(const Match&) = delete;
  ~Match() {
    if (game != nullptr) kind.destroy(game);
  }
  void listen() {
    std::vector<std::string> lines;
    kind.console_lines(game, lines);
    for (const std::string& line : lines) said += line + "\n";
  }
  bool type(const std::string& line) {
    said.clear();
    const bool taken = kind.console(game, line);
    listen();
    return taken;
  }
  void run(double seconds) {
    double run = 0;
    while (run < seconds) {
      run += kind.frame_seconds(game);
      kind.frame(game);
    }
    listen();
  }
  cn::RtcwMpServe& serve() { return cn::rtcw_match_serve(game); }
  std::string map() {
    const std::string line = kind.status(game);  // "map=<name> frames=..."
    return line.substr(4, line.find(' ') - 4);
  }
  int on_side(int32_t team) {
    return int(std::ranges::count_if(serve().rules.seats, [team](const sv::RtcwSeat& s) {
      return s.state != sv::RtcwSeatState::kEmpty && s.team == team;
    }));
  }
  bool told(std::string_view words) const { return said.find(words) != std::string::npos; }
};

}  // namespace

TEST(bots_are_asked_for_by_name_and_removed) {
  const fs::path root = write_maps("ge_rtcw_match_bots");
  Match m(on(root));
  if (m.game == nullptr) return;
  CHECK_MSG(m.type("addbot Fritz 4 axis medic"), m.said);
  CHECK(m.type("addbot Hans 9"));
  CHECK_MSG(m.told("\"9\" is no skill"), m.said);
  CHECK(m.type("addbot Joe allies"));
  m.run(0.5);
  CHECK(m.kind.seated(m.game) == 2);
  CHECK(m.on_side(sv::kRtcwTeamAxis) == 1 && m.on_side(sv::kRtcwTeamAllies) == 1);
  CHECK(m.type("status"));
  CHECK_MSG(m.told("Fritz") && m.told("Joe") && m.told("bot"), m.said);
  CHECK(m.type("kick Hans"));
  CHECK_MSG(m.told("No player here is named Hans."), m.said);
  CHECK(m.type("kick fritz"));
  m.run(0.2);
  CHECK(m.on_side(sv::kRtcwTeamAxis) == 0);
  // They come along to another map, and go when told.
  CHECK(m.type("map mp_yard"));
  m.run(1);
  CHECK_MSG(m.map() == "mp_yard", m.said);
  CHECK(m.kind.seated(m.game) == 1);
  CHECK(m.type("kick allbots"));
  m.run(0.2);
  CHECK(m.kind.seated(m.game) == 0);
}

TEST(a_match_is_kept_at_a_number_of_players) {
  const fs::path root = write_maps("ge_rtcw_match_number");
  gs::ServerConfig c = on(root);
  c.rules["bot_minplayers"] = "4";
  Match m(c);
  if (m.game == nullptr) return;
  m.run(4);
  CHECK(m.on_side(sv::kRtcwTeamAxis) == 2 && m.on_side(sv::kRtcwTeamAllies) == 2);
  CHECK(m.type("bot_minplayers 1"));
  m.run(3);
  CHECK(m.kind.seated(m.game) == 1);
  // The other spelling; and with no bots allowed they are gone from the next map on.
  CHECK(m.type("bot_miniplayers 3"));
  m.run(3);
  CHECK(m.kind.seated(m.game) == 3);
  CHECK(m.type("bot_enable 0"));
  m.run(1);
  CHECK(m.kind.seated(m.game) == 3);
  CHECK(m.type("map mp_yard"));
  m.run(2);
  CHECK(m.kind.seated(m.game) == 0);
  CHECK(m.type("addbot Fritz"));
  CHECK_MSG(m.told("Bots are not allowed here"), m.said);
  CHECK(m.kind.seated(m.game) == 0);
}

TEST(bots_think_as_often_as_told) {
  const fs::path root = write_maps("ge_rtcw_match_think");
  gs::ServerConfig c = on(root);
  c.rules["bot_minplayers"] = "2";
  c.rules["bot_thinktime"] = "200";  // a cheat
  c.cheats = 1;
  Match m(c);
  if (m.game == nullptr) return;
  m.run(3);
  CHECK(m.serve().bots && m.serve().bots->think_ms == 200);
  CHECK(m.serve().bots->held.size() == 2);
  const int32_t thought = m.serve().bots->last_ms;
  m.run(0.1);
  const int32_t since = m.serve().rules.game.level_time - m.serve().bots->last_ms;
  CHECK(since < 200 && (since > 0 || m.serve().bots->last_ms > thought));
  // Their commands go on in between.
  CHECK(m.serve().bots->held[0].command.server_time == m.serve().rules.game.level_time);
}

TEST(the_files_are_asked_for_on_the_console) {
  const fs::path root = write_maps("ge_rtcw_match_files");
  Match m(on(root));
  if (m.game == nullptr) return;
  CHECK(m.type("path"));
  CHECK_MSG(m.told("main"), m.said);
  CHECK(m.type("fdir *mp_yard*"));
  CHECK_MSG(m.told("mp_yard.bsp"), m.said);
  CHECK(m.type("vminfo"));
  CHECK_MSG(m.told("qagame"), m.said);
}

TEST(the_match_s_log_is_added_to_a_file) {
  const fs::path root = write_maps("rtcw_match_log_file");
  gs::ServerConfig c = on(root);
  c.rules["g_log"] = "games.log";
  for (int round = 0; round < 2; ++round) {
    Match m(c);
    m.run(1);
  }
  std::ifstream file(root / "main" / "games.log");
  const std::string text{std::istreambuf_iterator<char>(file), {}};
  const size_t first = text.find("InitGame: ");
  CHECK(first != std::string::npos);
  CHECK(text.find("mapname\\mp_hall", first) != std::string::npos);
  const size_t ended = text.find("ShutdownGame:", first);
  CHECK(ended != std::string::npos);
  CHECK(text.find("InitGame: ", ended) != std::string::npos);

  // In a folder that carries everything with it, the log is in its `se/`.
  const auto before = fs::file_size(root / "main" / "games.log");
  ge::classic::content::set_game_homes(
      {.homes = {{.install = fs::canonical(root).string(), .keeps = (root / "se").string()}},
       .shared_config = {}});
  {
    Match m(c);
    m.run(1);
  }
  ge::classic::content::set_game_homes({});
  CHECK(fs::file_size(root / "se" / "main" / "games.log") > 0);
  CHECK(fs::file_size(root / "main" / "games.log") == before);
}

TEST(settings_follow_the_map_and_the_kind_of_match_its_layout) {
  const fs::path root = write_maps("ge_rtcw_match_settings");
  gs::ServerConfig c = on(root);
  c.rules["g_gametype"] = "7";
  Match m(c);
  if (m.game == nullptr) return;
  CHECK_MSG(m.told("mp_hall is not laid out for that kind of match"), m.said);
  CHECK(m.serve().rules.set.game_type == ge::classic::kRtcwGameObjective);
  // The kind asked for is played on the next map that has it.
  CHECK(m.type("map mp_yard g_maxlives \"3\" g_friendlyFire \"0\""));
  CHECK(m.serve().rules.set.game_type == ge::classic::kRtcwGameCheckpoint);
  // The minutes and the waves its script sets are what the players are told.
  const std::string& told = m.serve().host.end.game.strings[0];
  CHECK_MSG(told.find("\\timelimit\\8") != std::string::npos, told);
  CHECK_MSG(told.find("\\g_redlimbotime\\20000") != std::string::npos, told);
  CHECK(m.type("g_maxlives"));
  CHECK_MSG(m.told("g_maxlives is \"3\""), m.said);
  CHECK(m.type("map mp_nowhere"));
  CHECK_MSG(!m.said.empty() && m.map() == "mp_yard", m.said);
  CHECK(!m.type("dance"));
}

TEST(a_map_with_nothing_but_checkpoints_is_played_for_them) {
  const fs::path root = write_maps("ge_rtcw_match_flags");
  gs::ServerConfig c = on(root);
  c.map = "mp_fort";
  Match m(c);
  if (m.game == nullptr) return;
  CHECK(m.serve().rules.set.game_type == ge::classic::kRtcwGameCheckpoint);
  CHECK_MSG(m.told("so its checkpoints are played"), m.said);
  CHECK(m.serve().rules.texts[3] == "THE FORT");  // the world's message
  CHECK(m.serve().rules.texts[2] == "sound/music/fort");
  // The next map plays what was asked for.
  CHECK(m.type("map mp_hall"));
  CHECK(m.serve().rules.set.game_type == ge::classic::kRtcwGameObjective);
}

TEST(a_match_over_goes_on_to_the_next_map) {
  const fs::path root = write_maps("ge_rtcw_match_next");
  gs::ServerConfig c = on(root);
  c.maprotation = "mp_yard mp_hall";
  Match m(c);
  if (m.game == nullptr) return;
  CHECK(m.type("vstr nextmap"));
  CHECK_MSG(m.map() == "mp_yard", m.said);
  CHECK(m.type("vstr nextmap"));
  CHECK_MSG(m.map() == "mp_hall", m.said);
  CHECK(m.type("set nextmap \"map mp_yard\""));
  CHECK(m.type("vstr nextmap"));
  CHECK_MSG(m.map() == "mp_yard", m.said);
  // A next map that is not there: the rotation's, never a match that stands still.
  CHECK(m.type("set nextmap \"map mp_nowhere\""));
  CHECK(m.type("vstr nextmap"));
  CHECK_MSG(m.told("Playing mp_"), m.said);
}

TEST(the_server_is_a_match_or_the_campaign_by_its_map) {
  gs::ServerConfig c;
  CHECK(!cn::rtcw_is_match(c));
  c.map = "escape1";
  CHECK(!cn::rtcw_is_match(c));
  c.rules["g_gametype"] = "6";
  CHECK(cn::rtcw_is_match(c));
  c.rules["g_gametype"] = "2";
  CHECK(!cn::rtcw_is_match(c));
  c.map = "mp_beach";
  CHECK(cn::rtcw_is_match(c));

  const gs::ServerGame& game = cn::rtcw_server_game();
  const auto has_word = [&game](std::string_view name) {
    return std::count_if(game.words, game.words + game.word_count,
                         [name](const gs::GameWord& w) { return name == w.name; });
  };
  for (const char* word : {"spmap", "map", "addbot", "loadgame", "start_match"})
    CHECK_MSG(has_word(word) == 1, word);
  for (const char* rule :
       {"g_gametype", "g_gameskill", "g_maxlives", "bot_minplayers", "sv_save", "g_log"})
    CHECK_MSG(std::count_if(
                  game.rules, game.rules + game.rule_count,
                  [rule](const gs::GameRule& r) { return std::string_view(rule) == r.name; }) == 1,
              rule);
  // The remote console's password, set by the game's own name in a server.cfg.
  ge::console::Cvars settings;
  gs::ServerConfig named;
  gs::add_server_cvars(settings, named, game);
  settings.set("rconPassword", "tulip", ge::console::Source::local);
  CHECK_MSG(named.rcon_password == "tulip", named.rcon_password);

  const fs::path root = write_maps("ge_rtcw_match_or_campaign");
  gs::ServerConfig match = on(root);
  std::string error;
  void* made = game.create(match, error);
  CHECK_MSG(made != nullptr, error);
  if (made == nullptr) return;
  CHECK(game.console(made, "addbot Fritz"));
  game.frame(made);
  CHECK(game.seated(made) == 1);
  gn::Status st;
  game.fill_status(made, st);
  CHECK(st.map == "mp_hall" && st.mode == "objective" && st.max_players == 8);
  // Its players with their sides, and the sides' scores, as a hub draws its scoreboard from them.
  CHECK(st.teams.size() == 2 && st.teams[0].name == "axis" && st.teams[1].name == "allies");
  CHECK(st.players.size() == 1);
  if (st.players.size() == 1) {
    CHECK(st.players[0].name == "Fritz" && st.players[0].flags == gn::kPlayerBot);
    CHECK_MSG(st.players[0].team == "axis" || st.players[0].team == "allies", st.players[0].team);
  }
  game.destroy(made);
}

namespace {

using Mail = std::vector<uint8_t>;

// A match on a socket of its own, and one player knocking from another machine.
struct Door {
  std::deque<Mail> to_server, to_client;
  std::string apart;  // the server's answers outside a connection
  gn::Address here = gn::ipv4(10, 0, 0, 1, 27960), from_away = gn::ipv4(10, 0, 0, 2, 27961);
  gn::Transport port;
  gs::Server server;
  cn::RtcwMpClientEnd player;
  std::string heard;  // what the server told the player

  static bool send(void* ctx, const gn::Address& /*to*/, const uint8_t* data, size_t size) {
    static_cast<Door*>(ctx)->to_client.emplace_back(data, data + size);
    return true;
  }
  static int receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from) {
    auto& d = *static_cast<Door*>(ctx);
    if (d.to_server.empty()) return -1;
    const Mail mail = std::move(d.to_server.front());
    d.to_server.pop_front();
    from = d.from_away;
    const size_t n = std::min(capacity, mail.size());
    std::copy_n(mail.begin(), n, buffer);
    return static_cast<int>(n);
  }
  bool open(const gs::ServerConfig& c) {
    CHECK(gn::open_pipe_transport(port, gn::DatagramPipe{send, receive, this}));
    std::string error;
    const bool ok = gs::server_open(server, cn::rtcw_server_game(), c, &port, nullptr, error);
    CHECK_MSG(ok, error);
    return ok;
  }
  void knock(const std::string& info) {
    g3::ClientConfig cc;
    cc.qport = 2001;
    cc.info = info;
    g3::client_start(player, cc, [this](const gn::Address&, std::span<const uint8_t> d) {
      to_server.emplace_back(d.begin(), d.end());
    });
    g3::client_connect(player, here, static_cast<int32_t>(server.now_us / 1000));
  }
  // A line from the player's machine outside any connection: a browser's, a remote console's.
  void ask(std::string_view line) {
    apart.clear();
    Mail mail(4, 0xff);
    mail.insert(mail.end(), line.begin(), line.end());
    to_server.push_back(std::move(mail));
    run(0.2);
  }
  void run(double seconds) {
    const int64_t until = server.now_us + static_cast<int64_t>(seconds * 1e6);
    while (server.now_us < until) {
      gs::server_frame(server);
      const auto now = static_cast<int32_t>(server.now_us / 1000);
      for (; !to_client.empty(); to_client.pop_front()) {
        const Mail& mail = to_client.front();
        if (mail.size() > 4 &&
            std::all_of(mail.begin(), mail.begin() + 4, [](uint8_t b) { return b == 0xff; }))
          apart.append(mail.begin() + 4, mail.end());
        g3::client_receive(player, here, mail, now);
      }
      for (const g3::ClientEvent& e : player.events) heard += e.text + "\n";
      player.events.clear();
      g3::client_frame(player, now);
      if (player.stage >= g3::ClientStage::primed) {
        ge::classic::RtcwCommand move{};
        move.server_time = player.stream.newest.server_time;
        g3::client_move(player, move, now);
      }
    }
  }
  int people() { return cn::rtcw_server_game().people(server.state); }
};

}  // namespace

TEST(a_player_from_another_machine_gives_the_password_and_takes_a_bot_s_place) {
  const fs::path root = write_maps("ge_rtcw_match_door");
  gs::ServerConfig c = on(root);
  c.offline = false;
  c.maxclients = 4;
  c.password = "rose";
  c.rules["bot_minplayers"] = "2";
  Door d;
  if (!d.open(c)) return;
  d.knock("\\name\\Ann\\rate\\25000\\snaps\\20\\password\\tulip");
  d.run(2);
  CHECK(d.people() == 0);
  d.knock("\\name\\Ann\\rate\\25000\\snaps\\20\\password\\rose");
  d.run(4);
  CHECK(d.player.stage == g3::ClientStage::active && d.people() == 1);
  // She watches, so two bots play; with her on a side one of them goes.
  CHECK(cn::rtcw_server_game().seated(d.server.state) == 3);
  // The side is taken right behind other words, which are held to a pace.
  g3::client_command(d.player, "say hello");
  g3::client_command(d.player, "team red 0 0 0 0 0");
  d.run(3);
  CHECK(cn::rtcw_server_game().seated(d.server.state) == 2);
  CHECK(cn::rtcw_server_game().console(d.server.state, "say mind the gap"));
  d.run(0.5);
  CHECK_MSG(d.heard.find("chat \"console: mind the gap\n\"") != std::string::npos, d.heard);
}

TEST(a_player_from_a_banned_address_is_not_let_in) {
  const fs::path root = write_maps("ge_rtcw_match_ban");
  gs::ServerConfig c = on(root);
  c.offline = false;
  c.motd = "Mind the gap";
  Door d;
  if (!d.open(c)) return;
  const gs::ServerGame& game = cn::rtcw_server_game();
  CHECK(game.console(d.server.state, "addip 10.0.0.2"));
  CHECK(game.console(d.server.state, "map mp_yard"));  // the list outlasts the map
  d.knock("\\name\\Ann\\rate\\25000\\snaps\\20");
  d.run(2);
  CHECK(d.people() == 0);
  CHECK(game.console(d.server.state, "removeip 10.0.0.2"));
  d.knock("\\name\\Ann\\rate\\25000\\snaps\\20");
  d.run(4);
  CHECK(d.people() == 1);
  CHECK(d.player.stream.game.strings[4] == "Mind the gap");
}

TEST(a_competition_server_lets_in_who_keeps_its_ruleset) {
  gs::ServerConfig c = on(write_maps("ge_rtcw_match_ruleset"));
  c.offline = false;
  c.rules["sv_ruleset"] = "competition";
  Door d;
  if (!d.open(c)) return;
  d.knock("\\name\\Ann\\rate\\25000\\snaps\\20");
  d.run(2);
  CHECK(d.people() == 0);
  d.knock("\\name\\Ann\\rate\\25000\\snaps\\20\\rsn\\competition");
  d.run(4);
  CHECK(d.people() == 1);
  CHECK(g3::packet_info_value(d.player.stream.game.strings[0], "ruleset") == "competition");
  // At the next map she is not asked again.
  CHECK(cn::rtcw_server_game().console(d.server.state, "map mp_yard"));
  d.run(3);
  CHECK(d.people() == 1);
}

TEST(the_owner_answers_from_afar_and_a_browser_hears_the_program) {
  Door d;
  gs::ServerConfig c = on(write_maps("ge_rtcw_match_owner_afar"));
  c.offline = false;
  c.rcon_password = "tulip";
  if (!d.open(c)) return;
  struct Asked {
    const char* line;
    const char* answer;
    bool holds;  // whether the answer has it
  };
  for (const Asked& a :
       {Asked{"getinfo xyz", "\\gamename\\wolfmp", true},
        Asked{"rcon rose sv_timeout", "240", false}, Asked{"rcon tulip sv_timeout", "240", true}}) {
    d.ask(a.line);
    CHECK_MSG(!d.apart.empty() && (d.apart.find(a.answer) != std::string::npos) == a.holds,
              d.apart);
    d.run(1);
  }
  d.ask("rcon tulip addbot Fritz axis");
  CHECK(cn::rtcw_server_game().seated(d.server.state) == 1);
}

// A player in the match, the text the server sent them before that forgotten.
bool ann_plays(Door& d, const char* folder) {
  gs::ServerConfig c = on(write_maps(folder));
  c.offline = false;
  c.rcon_password = "tulip";
  if (!d.open(c)) return false;
  d.knock("\\name\\Ann\\rate\\25000\\snaps\\20");
  d.run(3);
  d.heard.clear();
  return d.people() == 1;
}

TEST(one_put_out_from_afar_is_told_so_in_the_game_s_words) {
  Door d;
  CHECK(ann_plays(d, "ge_rtcw_match_put_out"));
  d.ask("rcon tulip kick ann");
  CHECK(d.people() == 0);
  CHECK_MSG(d.heard.find("[lof]Ann^7 [lon]player kicked") != std::string::npos, d.heard);
}

TEST(talk_waits_its_turn_and_a_side_is_picked_however_fast_it_comes) {
  Door d;
  CHECK(ann_plays(d, "ge_rtcw_match_pace"));
  for (const char* typed : {"say first", "say second", "team red 0 0 0 0 0"})
    g3::client_command(d.player, typed);
  d.run(1);
  const auto told = [&d](const char* text) { return d.heard.find(text) != std::string::npos; };
  CHECK_MSG(told("first") && !told("second") && told("joined the Axis team"), d.heard);
}

TEST(the_warmup_over_the_match_is_fought_with_its_clock_told) {
  const fs::path root = write_maps("ge_rtcw_match_warmup");
  Match m(on(root));
  if (m.game == nullptr) return;
  CHECK(m.type("addbot Fritz axis"));
  m.run(2);
  CHECK(m.serve().rules.rounds.stage == sv::RtcwStage::kCounting);
  m.run(9);
  CHECK_MSG(m.serve().rules.rounds.stage == sv::RtcwStage::kFight,
            std::to_string(int(m.serve().rules.rounds.stage)));
  // The players, who stayed as the level started again, have the count's end and the new clock.
  const auto& texts = m.serve().host.end.game.strings;
  CHECK_MSG(texts[5].empty(), texts[5]);
  CHECK_MSG(std::stoi(texts[13]) > 5000, texts[13]);
}

TEST(a_kind_of_match_the_game_does_not_have_is_said_and_the_objectives_are_played) {
  const fs::path root = write_maps("ge_rtcw_match_kind");
  gs::ServerConfig c = on(root);
  c.rules["g_gametype"] = "3";
  Match m(c);
  if (m.game == nullptr) return;
  CHECK_MSG(m.told("There is no kind of match 3"), m.said);
  CHECK(m.serve().rules.set.game_type == ge::classic::kRtcwGameObjective);
}

// Another classic game's map (classic remix): read out of that game's folder while `cr_enabled` is
// on, fought for kills, and told to who joins; the next map is played as was asked before it.
TEST(another_games_map_is_played_while_the_remix_is_on) {
  const fs::path root = write_maps("ge_rtcw_match_other_map");
  const fs::path theirs = fs::temp_directory_path() / "ge_rtcw_other_game";
  ge::test::clear_dir(theirs);
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi));
  for (const char* at : {"-300 0 24", "-300 200 24", "300 0 24", "300 200 24"})
    world.entities.push_back({{{"classname", "info_player_deathmatch"}, {"origin", at}}});
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  fs::create_directories(theirs / "baseq3" / "maps");
  std::ofstream(theirs / "baseq3" / "maps" / "arena.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));

  gs::ServerConfig c = on(root);
  // A server started on such a map plays a match, not the campaign.
  c.map = "arena";
  c.rules["fs_basedir_q3"] = theirs.string();
  CHECK(!cn::rtcw_is_match(c));
  c.rules["cr_enabled"] = "1";
  CHECK(cn::rtcw_is_match(c));
  c = on(root);
  c.rules["g_gametype"] = "6";  // stopwatch
  Match m(c);
  if (m.game == nullptr) return;
  const auto told_remix = [&m] {
    std::string info;
    m.serve().rules_info_pairs(info);
    return info.find("cr_enabled\\1") != std::string::npos;
  };
  CHECK(m.type("map arena"));
  CHECK_MSG(m.told("There is no map") || m.map() == "mp_hall", m.said);
  CHECK(!m.serve().rules.set.foreign && !told_remix());
  CHECK(m.type("map arena cr_enabled 1 fs_basedir_q3 " + theirs.string()));
  CHECK_MSG(m.map() == "arena", m.said);
  CHECK(m.serve().rules.set.foreign && told_remix());
  CHECK(m.serve().rules.set.game_type == ge::classic::kRtcwGameObjective);
  CHECK(m.type("addbot Fritz axis"));
  CHECK(m.type("addbot Joe allies"));
  m.run(1);
  CHECK(m.on_side(sv::kRtcwTeamAxis) == 1 && m.on_side(sv::kRtcwTeamAllies) == 1);
  CHECK(m.type("map mp_hall"));
  CHECK_MSG(m.map() == "mp_hall", m.said);
  CHECK(!m.serve().rules.set.foreign && !told_remix());
  CHECK(m.serve().rules.set.game_type == ge::classic::kRtcwGameStopwatch);
}

TEST(who_joins_is_told_that_the_things_look_like_ours_only_when_it_is_set) {
  const fs::path root = write_maps("ge_rtcw_match_looks");
  for (const bool ours : {false, true}) {
    gs::ServerConfig c = on(root);
    if (ours) c.rules["cr_items_look"] = "se";
    Match m(c);
    if (m.game == nullptr) return;
    std::string info;
    m.serve().rules_info_pairs(info);
    CHECK((info.find("\\cr_items_look\\se") != std::string::npos) == ours);
    CHECK((info.find("\\cr_enabled\\1") != std::string::npos) == ours);
    CHECK(!m.serve().rules.set.foreign);
  }
}

TEST(who_joins_is_told_whose_things_a_match_is_played_with) {
  const fs::path root = write_maps("ge_rtcw_match_worn");
  for (const char* name : {"sv_wear", "cr_items"}) {
    gs::ServerConfig c = on(root);
    c.rules[name] = "q3";
    Match m(c);
    if (m.game == nullptr) return;
    if (ge::classic::rtcw_worn("q3", ge::classic::RtcwRelease::kMulti) == nullptr) return;
    CHECK_MSG(m.serve().rules.set.wear == "q3", name);
    std::string info;
    m.serve().rules_info_pairs(info);
    CHECK(info.find("\\cr_enabled\\1") != std::string::npos);
    CHECK_MSG(info.find("\\cr_items\\q3") != std::string::npos, info);
  }
}

// A round decided is told once: to our masters as a report, and to a recording of it.
TEST(a_round_decided_is_told_with_who_did_what) {
  const fs::path root = write_maps("ge_rtcw_match_told");
  Match m(on(root));
  if (m.game == nullptr) return;
  m.type("addbot Fritz axis");
  m.type("addbot Arthur allies");
  m.type("addbot Kenneth allies");
  m.run(12);
  sv::RtcwGameRules& r = m.serve().rules;
  CHECK(r.rounds.stage == sv::RtcwStage::kFight);
  const auto slot = [&r](std::string_view name) {
    for (size_t n = 0; n < r.seats.size(); ++n)
      if (r.seats[n].name == name) return int32_t(n);
    return -1;
  };
  const int32_t fritz = slot("Fritz"), arthur = slot("Arthur"), kenneth = slot("Kenneth");
  CHECK(fritz >= 0 && arthur >= 0 && kenneth >= 0);
  if (fritz < 0 || arthur < 0 || kenneth < 0) return;
  // The bots may have met already: from here on only what follows counts.
  for (sv::RtcwMatchPlayer& p : r.match.players) p.tally = {};
  const auto fell = [&r](int32_t who, int32_t by, int32_t cause) {
    r.game.clients[size_t(who)].move_type = 0;
    sv::rtcw_match_die(r, {.target = who, .attacker = by, .cause = cause});
  };
  fell(fritz, arthur, gc::kRtcwMpDeathVenom);
  fell(kenneth, arthur, gc::kRtcwMpDeathVenom);
  fell(arthur, arthur, gc::kRtcwMpDeathSuicide);
  fell(fritz, -1, gc::kRtcwMpDeathFalling);
  ge::net::MatchReport told;
  CHECK(!m.kind.match_report(m.game, told));
  CHECK(m.type("kick Kenneth"));
  sv::rtcw_match_set_winner(r, 1);
  sv::rtcw_match_end_round(r);
  CHECK(m.kind.match_report(m.game, told));
  ge::net::MatchReport again;
  CHECK(!m.kind.match_report(m.game, again));
  CHECK(told.map == "mp_hall" && told.mode == "objective" && told.teams.size() == 2);
  CHECK(told.duration_ms > 0);
  CHECK_MSG(told.players.size() == 3, std::to_string(told.players.size()));

  namespace md = ge::replay::metadata;
  md::Demo demo;
  md::Match& match = md::add_match(demo, told);
  m.kind.demo_match(m.game, told, demo, match);
  CHECK(demo.game == "rtcw" && !demo.mod);
  CHECK(match.mode_name == "Objective");
  md::Demo named;
  m.kind.demo_game(m.game, named);
  CHECK(named.game == "rtcw" && !named.mod);
  CHECK(match.winner && match.winner->team == "allies");
  size_t met = 0;
  for (size_t n = 0; n < told.players.size() && n < match.players->size(); ++n) {
    const ge::net::ReportPlayer& p = told.players[n];
    const md::MatchPlayer& to = (*match.players)[n];
    CHECK(p.bot);
    if (p.name == "Arthur") {
      ++met;
      CHECK(p.frags == 1 && p.team_kills == 1 && p.suicides == 1 && p.deaths == 1);
      CHECK(p.team == "allies" && to.stats && to.stats->kills == 1);
      CHECK(to.stats->weapons.size() == 1 && to.stats->weapons[0].first == "venom");
      CHECK(!to.left && to.role && to.more.empty());
    } else if (p.name == "Fritz") {
      ++met;
      CHECK(p.team == "axis" && p.deaths == 2 && to.stats->world_deaths == 1);
    } else {
      ++met;
      CHECK(p.name == "Kenneth" && to.left == true && p.deaths == 1);
    }
  }
  CHECK(met == 3);
}

TEST(a_recording_of_controls_joins_as_the_player_it_was_cut_from) {
  const fs::path root = write_maps("ge_rtcw_match_host_plays");
  gs::ServerConfig c = on(root);
  c.offline = false;
  c.rules["g_hostPlays"] = "1 2 4";
  std::ifstream file(root / "main" / "maps" / "mp_hall.bsp", std::ios::binary);
  const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
  br::Map map;
  std::string why;
  CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, socket;
  const gn::Address at = gn::sim_address(0, 27960);
  gn::open_sim_transport(port, net, at);
  gn::open_sim_transport(socket, net, gn::sim_address(1, 27960));
  gs::Server server;
  std::string error;
  const bool open = gs::server_open(server, cn::rtcw_server_game(), c, &port, nullptr, error);
  CHECK_MSG(open, error);
  if (!open) return;
  const auto he = std::make_unique<cn::Remote>();
  const cn::NetModule& module = *cn::net_module("rtcw");
  he->game = [] { return cn::net_module("rtcw"); };
  he->setting = [](const std::string&) -> std::string { return "0"; };  // the Axis' picked before
  cn::JoinConfig cfg;
  cfg.name = "Blazko";
  cn::remote_start(*he, socket, at, cfg);
  std::vector<std::string> said;
  int64_t now_us = 0;
  const auto run = [&](double seconds) {
    for (const int64_t until = now_us + int64_t(seconds * 1e6); now_us < until;) {
      gs::server_frame(server);
      const int64_t was = std::exchange(now_us, server.now_us);
      gn::sim_advance(net, now_us);
      if (cn::remote_step(*he, double(now_us - was) * 1e-6, said) == cn::RemoteStep::new_level)
        module.remote_world(*he, &map);
    }
  };
  run(3);
  const sv::RtcwGameRules& rules = cn::rtcw_server_rules(server.state);
  for (int n = 0; n < 8; n++) {
    module.serve_past_opening(*he, server.state);
    run(0.5);
  }
  CHECK_MSG(rules.seats[0].team == sv::kRtcwTeamAllies, std::to_string(rules.seats[0].team));
  const auto& body = rules.game.clients[0];
  CHECK_MSG(body.stats[gc::kRtcwStatPlayerClass] == 2,
            std::to_string(body.stats[gc::kRtcwStatPlayerClass]));

  // Put somewhere else with a clock far ahead of the server's, he is held a moment at most.
  sv::PlayerPlace place;
  CHECK(sv::rtcw_place_of(rules, 0, place));
  cn::rtcw_joined(cn::rtcw_remote(*he), [](auto& q) { return q.move_time += 60'000; });
  CHECK(module.serve_player_at(*he, server.state, place));
  CHECK(body.command_time <= rules.game.level_time + 200);
}
