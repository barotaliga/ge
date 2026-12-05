// LAB `se-inputs`: EVERY PLAYER'S INPUT IN A SHOOTER'S EDGE SERVER'S RECORDING (the commands track,
// engine/replay/commands.hpp; the hand-over, games/shooters_edge/server/commands_ran.hpp and
// q3/net/q3_serve.hpp). Each game's dedicated server plays a match over the simulated network with
// the core's recorder on: Quake's bots on the arena, two scripted Quake II clients in a walled
// hall, scripted Quake III Arena clients in the fixture's hall. The recording's commands track is
// read back as `secli replay inputs` reads it and held to what was played: every player has
// commands at the rate its client sent them, Quake II's and Quake III's commands are the ones the
// clients sent, and the recording still plays back frame for frame past the track.
//
// The pictures: each player's input over the match, a strip per player (the view's yaw, every
// button held, the moves forward, right and up), as a keys overlay or a trainer reads it.
//
// ge:summary Lab: every player's commands in each classic server's recording, read back and pictured
// ge:keywords lab se-inputs commands-track player-input keys buttons usercmd demo-inputs recording
// ge:keywords tv_commands keys-timeline
// ge:skill replay labs
// ge:test tests/shooters_edge_commands_ran_test.cpp
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "brush/write.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "net/sim_network.hpp"
#include "replay/commands.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q2/defs/q2_move.hpp"
#include "shooters_edge/q2/net/q2_client.hpp"
#include "shooters_edge/q2/net/q2_game.hpp"
#include "shooters_edge/q2/net/q2_net.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_net_client.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"
#include "shooters_edge/q3/net/q3_serve_trial.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace rp = ge::replay;
namespace br = ge::brush;
namespace sh = ge::shooter;
namespace gc = ge::classic;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;

std::string fmt(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

std::string upper(std::string s) {
  for (char& ch : s) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  return s;
}

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at <= s.size()) {
    const size_t comma = s.find(',', at);
    std::string part = s.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
    if (!part.empty()) out.push_back(part);
    if (comma == std::string::npos) break;
    at = comma + 1;
  }
  return out;
}

// The fixture's hall as a Quake III Arena map, written as <root>/baseq3/maps/hall.bsp with four
// starts; false with `error`.
bool write_q3_hall(const fs::path& root, std::string& error) {
  br::Fixture hall = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64", "256 400 64", "600 120 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    hall.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  if (!br::write_bsp(hall, br::Family::v46, &bytes, &error)) return false;
  std::error_code ec;
  fs::create_directories(root / "baseq3" / "maps", ec);
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

// A walled hall of Quake II's map family, written as <root>/baseq2/maps/hall.bsp with two starts;
// false with `error`.
bool write_q2_hall(const fs::path& root, std::string& error) {
  const auto box = [](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
  };
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-1024, -1024, -16, 1024, 1024, 0));
  m.push_back(box(-1040, -1024, -16, -1024, 1024, 256));
  m.push_back(box(1024, -1024, -16, 1040, 1024, 256));
  m.push_back(box(-1040, 1024, -16, 1040, 1040, 256));
  m.push_back(box(-1040, -1040, -16, 1040, -1024, 256));
  br::Entity a, b;
  a.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "-400 -400 24"}, {"angle", "0"}};
  b.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "400 400 24"}, {"angle", "180"}};
  w.entities = {a, b};
  std::vector<uint8_t> bytes;
  if (!br::write_brush_world(w, &bytes, &error)) return false;
  std::error_code ec;
  fs::create_directories(root / "baseq2" / "maps", ec);
  std::ofstream(root / "baseq2" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

// Quake II's two clients: one runs and turns, one strafes side to side looking up and down.
sh::MoveCmd runner(int tick) {
  sh::MoveCmd m;
  m.forward = 300;
  m.angles[1] = static_cast<float>((tick * 2) % 360);
  return m;
}

sh::MoveCmd dodger(int tick) {
  sh::MoveCmd m;
  m.forward = 150;
  m.side = (tick / 40) % 2 == 0 ? 300 : -300;
  m.angles[0] = static_cast<float>((tick % 60) - 30);
  m.angles[1] = static_cast<float>((tick / 3) % 360);
  m.buttons = (tick / 25) % 4 == 0 ? sh::kButtonAttack : 0;
  return m;
}

gl::Rgba colour_of(int n) {
  static const gl::Rgba kColours[] = {{230, 90, 70},   {80, 170, 230},  {240, 190, 60},
                                      {110, 200, 120}, {190, 120, 220}, {240, 140, 190},
                                      {120, 220, 210}, {200, 200, 200}};
  return kColours[static_cast<size_t>(n) % (sizeof kColours / sizeof kColours[0])];
}

// THE KEYS TIMELINE: a strip per player over the recording's time: the view's yaw as a line, a
// row per button the player held (a bar while held), and the moves forward, right and up (green
// one way, red the other).
gl::Picture timeline(const rp::CommandLayout& layout, const std::vector<rp::TimedCommand>& all,
                     const std::string& title) {
  std::map<uint32_t, std::vector<const rp::TimedCommand*>> by;
  int64_t t0 = INT64_MAX, t1 = 0;
  uint32_t held_any = 0;
  for (const rp::TimedCommand& t : all) {
    by[t.command.player].push_back(&t);
    t0 = std::min(t0, t.time_ms);
    t1 = std::max(t1, t.time_ms);
    held_any |= t.command.buttons;
  }
  std::vector<int> bits;
  for (int b = 0; b < 32; b++)
    if ((held_any >> b) & 1U) bits.push_back(b);
  const int left = 150, width = 860, row = 11, yaw_h = 40;
  const int strip = yaw_h + row * (static_cast<int>(bits.size()) + 3) + 14;
  const int top = 28;
  gl::Picture pic =
      gl::create_picture(left + width + 20, top + strip * int(by.size()) + 26, {18, 20, 26});
  gl::draw_text(pic, 12, 9, title, {200, 205, 215});
  const double span = std::max<double>(1.0, double(t1 - t0));
  const auto px = [&](int64_t t) { return left + double(t - t0) / span * width; };
  int y = top;
  int n = 0;
  for (const auto& [player, list] : by) {
    const gl::Rgba c = colour_of(n++);
    gl::fill_rect(pic, left, y, width, strip - 8, {28, 31, 40});
    gl::draw_text(pic, 10, y + 4, "player " + std::to_string(player), c);
    gl::draw_text(pic, 10, y + 16, std::to_string(list.size()) + " commands", {150, 155, 170});
    gl::draw_text(pic, 10, y + yaw_h - 12, "yaw", {150, 155, 170});
    double last_x = -1, last_y = 0;
    for (const rp::TimedCommand* t : list) {
      double yaw = t->command.view[1];
      yaw -= 360.0 * static_cast<int>(yaw / 360.0);
      if (yaw < 0) yaw += 360.0;
      const double x = px(t->time_ms), yy = y + 4 + (1.0 - yaw / 360.0) * (yaw_h - 8);
      if (last_x >= 0 && std::abs(yy - last_y) < (yaw_h - 8) / 2.0)
        gl::draw_line(pic, last_x, last_y, x, yy, c);
      last_x = x;
      last_y = yy;
    }
    int ry = y + yaw_h;
    for (const int b : bits) {
      std::string name = rp::button_name(layout, b);
      if (name.empty()) name = "bit" + std::to_string(b);
      gl::draw_text(pic, 10, ry + 1, name, {150, 155, 170});
      for (const rp::TimedCommand* t : list)
        if ((t->command.buttons >> b) & 1U)
          gl::fill_rect(pic, px(t->time_ms), ry + 2, 2, row - 3, c);
      ry += row;
    }
    static const char* kMoves[] = {"forward", "right", "up"};
    for (int k = 0; k < 3; k++) {
      gl::draw_text(pic, 10, ry + 1, kMoves[k], {150, 155, 170});
      for (const rp::TimedCommand* t : list) {
        const float m = t->command.move[k];
        if (m == 0) continue;
        gl::fill_rect(pic, px(t->time_ms), ry + 2, 2, row - 3,
                      m > 0 ? gl::Rgba{110, 200, 120} : gl::Rgba{230, 90, 70});
      }
      ry += row;
    }
    y += strip;
  }
  const gl::Rgba grey{150, 155, 170};
  const std::string end = fmt(span / 1000.0, 1) + " s", mid = "time in the recording";
  gl::draw_text(pic, left, y + 6, "0 s", grey);
  gl::draw_text(pic, left + (width - gl::text_width(mid)) / 2.0, y + 6, mid, grey);
  gl::draw_text(pic, left + width - gl::text_width(end), y + 6, end, grey);
  return pic;
}

// What one game's match gave: the recording, and the commands each client sent (Quake II's and
// Quake III's), as the fields a server keeps.
using Sent = std::set<std::tuple<uint32_t, int, int, int, int>>;  // buttons, moves, choice

Sent::value_type key_of(const rp::PlayerCommand& c) {
  return {c.buttons, int(c.move[0]), int(c.move[1]), int(c.move[2]), c.select};
}

struct Match {
  std::vector<uint8_t> bytes;
  Sent sent;
  int frames = 0;
  double seconds = 0;
};

const gs::ServerGame& game_of(const std::string& game) {
  return game == "q2" ? cn::q2_game() : game == "q3" ? cn::q3_dedicated_game() : cn::qw_game();
}

bool serve(gl::Lab& lab, const std::string& game, Match& out, std::string& error) {
  const uint32_t seed = static_cast<uint32_t>(lab.arg_num("seed"));
  const int seconds = static_cast<int>(lab.arg_num("seconds"));
  gn::SimNetwork net = gn::make_sim_network(seed, {});
  gn::Transport port;
  const uint16_t server_port = game == "q2" ? cn::kPortQ2 : game == "q3" ? cn::kPortQ3 : 27500;
  gn::open_sim_transport(port, net, gn::sim_address(0, server_port));
  gs::ServerConfig c;
  c.hostname = "The lab's";
  c.maxclients = 8;
  c.seed = seed;
  if (game == "q1") {
    c.map = "arena";
    c.bots = static_cast<int>(lab.arg_num("bots"));
  } else {
    const fs::path root = fs::temp_directory_path() / ("ge_lab_se_inputs_" + game);
    std::error_code ec;
    fs::remove_all(root, ec);
    if (!(game == "q2" ? write_q2_hall(root, error) : write_q3_hall(root, error))) return false;
    c.root = root.string();
    c.map = "hall";
  }
  const gs::ServerGame& g = game_of(game);
  gs::Server s;
  if (!gs::server_open(s, g, c, &port, nullptr, error)) return false;
  if (game == "q3") {
    g.console(s.state, "fraglimit 0");
    g.console(s.state, "timelimit 0");
  }

  // The clients: Quake II's two scripted ones, Quake III's scripted ones; Quake's bots are the
  // server's own.
  const int players = game == "q1" ? 0 : game == "q2" ? 2 : 4;
  std::vector<std::unique_ptr<gn::Transport>> ports;
  std::vector<std::unique_ptr<cn::Q2ClientEnd>> q2s;
  std::vector<std::unique_ptr<cn::Q3Join>> q3s;
  std::vector<int32_t> snapshot_ms(size_t(players), 0);
  for (int n = 0; n < players; n++) {
    ports.push_back(std::make_unique<gn::Transport>());
    gn::open_sim_transport(*ports.back(), net, gn::sim_address(uint32_t(n + 1), server_port + 1));
    if (game == "q2") {
      q2s.push_back(std::make_unique<cn::Q2ClientEnd>());
      cn::Q2ClientConfig cc;
      cc.name = n == 0 ? "runner" : "dodger";
      cc.brain = n == 0 ? runner : dodger;
      cc.qport = static_cast<uint16_t>(100 + n);
      cn::q2_client_start(*q2s.back(), *ports.back(), gn::sim_address(0, server_port), cc,
                          static_cast<double>(s.now_us) / 1e6);
    } else {
      q3s.push_back(std::make_unique<cn::Q3Join>());
      cn::Q3ClientConfig cc;
      cc.info = std::string("\\name\\Player") + char('A' + n) + "\\rate\\25000\\snaps\\20";
      cc.packs = cn::q3_dedicated_serve(s.state).host.end.packs;
      cn::q3_join_start(*q3s.back(), *ports.back(), cc, gn::sim_address(0, server_port), true,
                        uint64_t{7} + uint64_t(n), s.now_us);
    }
  }
  const auto step = [&] {
    gn::sim_advance(net, s.now_us);
    for (auto& cl : q2s) cn::q2_client_tick(*cl, s.now_us);
    const int32_t now = int32_t(s.now_us / 1000);
    for (size_t i = 0; i < q3s.size(); i++) {
      cn::Q3Join& j = *q3s[i];
      cn::q3_join_frame(j, s.now_us);
      for (const cn::Q3ClientEvent& e : j.end.events)
        if (e.kind == cn::Q3ClientEvent::Kind::snapshot) snapshot_ms[i] = now;
      j.end.events.clear();
      if (j.end.stage >= cn::Q3ClientStage::primed) {
        const gc::Q3Command m = cn::q3_scripted_move(j.end, int(i), now, snapshot_ms[i], false);
        rp::PlayerCommand sent;
        sent.buttons = uint32_t(m.buttons);
        sent.move[0] = m.forward_move;
        sent.move[1] = m.right_move;
        sent.move[2] = m.up_move;
        sent.select = m.weapon;
        out.sent.insert(key_of(sent));
        cn::q3_client_move(j.end, m, now);
      }
      cn::q3_join_flush(j, s.now_us);
    }
    gs::server_frame(s);
  };
  const int64_t per_s = std::llround(1.0 / s.frame_s);
  for (int64_t f = 0; f < 2 * per_s; f++) step();  // the players join and play
  gs::Recording rec;
  rec.keyframe_seconds = 2;
  if (!gs::record_begin(rec, s, error)) return false;
  const int64_t frames = seconds * per_s;
  for (int64_t f = 0; f < frames; f++) {
    step();
    gs::record_frame(rec, s);
  }
  gs::record_finish(rec, s);
  gs::server_close(s);
  out.bytes = std::move(rec.bytes);
  out.frames = static_cast<int>(frames);
  out.seconds = seconds;
  lab.metric(game + ".commands.bytes", static_cast<double>(rec.command_bytes), "bytes");
  lab.metric(game + ".commands.count", static_cast<double>(rec.command_count), "count");
  lab.metric(game + ".recording.bytes", static_cast<double>(out.bytes.size()), "bytes");
  if (game == "q2")  // what the scripted clients send, as a server keeps them
    for (int tick = 0; tick < 4000; tick++)
      for (const auto& brain : {runner, dodger}) {
        const sh::MoveCmd m = brain(tick);
        rp::PlayerCommand sent;
        sent.buttons = m.buttons;
        sent.move[0] = m.forward;
        sent.move[1] = m.side;
        sent.move[2] = m.up;
        sent.select = m.impulse;
        out.sent.insert(key_of(sent));
      }
  return true;
}

void run_game(gl::Lab& lab, const std::string& game, gl::LabTable& table) {
  std::string error;
  Match m;
  if (!serve(lab, game, m, error)) {
    lab.fail(game + ": the match was not served and recorded: " + error,
             "next: run make test T=shooters_edge_commands_ran; skill: replay.");
    return;
  }
  rp::CommandLayout layout;
  std::vector<rp::TimedCommand> commands;
  if (!rp::stream_commands(m.bytes, layout, commands, error)) {
    lab.fail(game + ": the recording's commands did not read back: " + error,
             "next: check the game's ServerGame::tv_commands; skill: replay.");
    return;
  }
  std::map<uint32_t, int> per_player;
  int as_sent = 0, moving = 0;
  for (const rp::TimedCommand& t : commands) {
    per_player[t.command.player]++;
    moving += t.command.move[0] != 0 || t.command.move[1] != 0 ? 1 : 0;
    as_sent += m.sent.count(key_of(t.command)) != 0 ? 1 : 0;
  }
  const double rate =
      per_player.empty() ? 0.0 : double(commands.size()) / double(per_player.size()) / m.seconds;
  // The recording plays back past the track: a frame for each one recorded.
  gs::Playback pb;
  int played = 0;
  if (gs::playback_open(pb, game_of(game), m.bytes, error)) played = int(pb.frames.size());
  lab.metric(game + ".players", double(per_player.size()), "count");
  lab.metric(game + ".commands-per-player-s", rate, "per s");
  lab.metric(game + ".commands-moving", moving, "count");
  lab.metric(game + ".playback.frames", played, "count");
  if (game != "q1") lab.metric(game + ".commands-as-sent", as_sent, "count");
  table.rows.push_back({game, layout.buttons, std::to_string(per_player.size()),
                        std::to_string(commands.size()), fmt(rate, 1),
                        game == "q1" ? "bots" : std::to_string(as_sent),
                        std::to_string(played) + " of " + std::to_string(m.frames)});
  const char* who = game == "q1"   ? "Quake's bots on the arena"
                    : game == "q2" ? "Quake II's runner and dodger in a hall"
                                   : "Quake III Arena's scripted players in a hall";
  lab.shot({"keys-" + game,
            "EVERY PLAYER'S INPUT IN THE " + upper(game) + " SERVER'S RECORDING",
            std::string("The commands track of a recording the dedicated server made of ") + who +
                ", read back as the game's CLI reads it: a strip per player of the view's yaw, "
                "each button held and the moves forward, right and up.",
            game == "q2" ? "the runner's steady forward and turning yaw; the dodger's right and "
                           "left in turn and its attack every second"
                         : "yaw turning as each player looks round; attack held while it fires",
            {{"game", game}, {"seconds", lab.arg("seconds")}, {"seed", lab.arg("seed")}}},
           timeline(layout, commands, upper(game) + ": " + layout.buttons));

  if (per_player.empty() || commands.empty())
    lab.fail(game + ": the recording holds no player's commands",
             "next: check that the game's rules push each command run onto `sv.ran` (or "
             "q3_serve.cpp's `arrived`); skill: replay.");
  if (played != m.frames)
    lab.fail(game + ": the recording plays back " + std::to_string(played) + " frames of " +
                 std::to_string(m.frames) + ": " + error,
             "next: a reader of the stream must take chunks by their track; skill: replay.");
  if (game != "q1" && as_sent != static_cast<int>(commands.size()))
    lab.fail(game + ": " + std::to_string(int(commands.size()) - as_sent) +
                 " recorded commands are none the clients sent",
             "next: compare the hand-over's fields with the client's command; skill: replay.");
}

void run(gl::Lab& lab) {
  gl::LabTable table{"each game's recording: the commands track read back",
                     {"game", "buttons named", "players", "commands", "per player a second",
                      "as the clients sent", "frames played back"},
                     {}};
  for (const std::string& game : split(lab.arg("games"))) {
    if (game != "q1" && game != "q2" && game != "q3") {
      lab.fail("unknown game '" + game + "'", "next: pass --games=q1,q2,q3.");
      return;
    }
    run_game(lab, game, table);
  }
  lab.table(table);
}

const gl::LabSpec kSpec{
    "se-inputs",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/server/commands_ran: every player's commands in each classic server's "
    "recording, read back and pictured",
    "replay",
    "Does each classic server's recording hold every player's commands as the server ran them, at "
    "the rate the clients sent them, as they sent them, and does it still play back?",
    {
        {"games", "q1,q2,q3",
         "the games served: q1 (bots on the arena), q2 (two clients in a hall), q3 (four "
         "clients in a hall)"},
        {"bots", "4", "Quake's bots"},
        {"seconds", "8", "the recording's length"},
        {"seed", "5", "the match's and the network's stream"},
    },
    "--seconds=3",
    run,
};
GE_LAB(kSpec);

}  // namespace
