// LAB `se-inputs`: EVERY PLAYER'S INPUT IN A SHOOTER'S EDGE SERVER'S RECORDING (the commands track,
// engine/replay/commands.hpp; the hand-over, games/shooters_edge/server/commands_ran.hpp and
// games/q3/net/q3_serve.hpp). Each game's dedicated server plays a match over the simulated network
// with the core's recorder on: Quake's sebot clients on the halls, two scripted Quake II clients in
// a walled hall, scripted Quake III Arena clients in the fixture's hall. The recording's commands
// track is read back as `secli replay inputs` reads it and held to what was played: every player
// has commands at the rate its client sent them, Quake II's and Quake III's commands are the ones
// the clients sent, and the recording still plays back frame for frame past the track.
//
// The pictures: each player's input over the match, a strip per player (the view's yaw, every
// button held, the moves forward, right and up), as a keys overlay or a trainer reads it.
//
// ge:summary Lab: every player's commands in each classic server's recording, read back, pictured
// ge:keywords lab se-inputs commands-track player-input keys buttons usercmd demo-inputs recording
// ge:keywords tv_commands keys-timeline
// ge:skill replay labs
// ge:test tests/shooters_edge_commands_ran_test.cpp
#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "bot/squad/beside.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "hud/keys_overlay.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "net/sim_network.hpp"
#include "replay/commands.hpp"
#include "replay/keys_trail.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_commands.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/ged_rows.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_game_tv.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_game_tv.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_command_replay.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"
#include "shooters_edge/games/q3/net/q3_predict_solids.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/games/q3/net/q3_serve_tv.hpp"
#include "shooters_edge/games/q3/net/q3_tv.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace rp = ge::replay;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gc = ge::classic;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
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

// The Quake III Arena hall's floor (x, y) and what stands on it: a step, a crate too high to step
// onto and a pillar (x0 y0 z0 x1 y1 z1).
constexpr float kQ3HallLo[2] = {-64, -64}, kQ3HallHi[2] = {1024, 704};
constexpr float kQ3HallBlocks[3][6] = {
    {360, 260, 0, 520, 340, 16}, {780, 380, 0, 860, 460, 48}, {440, 40, 0, 480, 80, 256}};

// A walled hall as a Quake III Arena map, written as <root>/baseq3/maps/hall.bsp with four starts
// (its bytes kept in `bytes`): a floor, four walls, a step, a crate and a pillar to walk into and
// over; false with `error`.
bool write_q3_hall(const fs::path& root, std::vector<uint8_t>& bytes, std::string& error) {
  const auto box = [](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    return br::box_brush(lo, hi, 1, "world/wall");
  };
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(kQ3HallLo[0], kQ3HallLo[1], -16, kQ3HallHi[0], kQ3HallHi[1], 0));  // the floor
  m.push_back(box(-80, -64, -16, -64, 704, 256));                                    // the walls
  m.push_back(box(1024, -64, -16, 1040, 704, 256));
  m.push_back(box(-80, 704, -16, 1040, 720, 256));
  m.push_back(box(-80, -80, -16, 1040, -64, 256));
  m.push_back(box(360, 260, 0, 520, 340, 16));  // a step
  m.push_back(box(780, 380, 0, 860, 460, 48));  // a crate too high to step onto
  m.push_back(box(440, 40, 0, 480, 80, 256));   // a pillar
  for (const char* at : {"256 192 64", "700 256 64", "256 400 64", "600 120 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    w.entities.push_back(e);
  }
  if (!br::write_brush_world(w, &bytes, &error, br::Family::v46)) return false;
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
  int32_t mouse_max = 0;  // a client's own recording: the pointer's counts get a row
  for (const rp::TimedCommand& t : all)
    mouse_max = std::max(mouse_max, std::abs(t.command.mouse[0]));
  const int left = 150, width = 860, row = 11, yaw_h = 40, mouse_h = mouse_max > 0 ? 30 : 0;
  const int strip = yaw_h + row * (static_cast<int>(bits.size()) + 3) + mouse_h + 14;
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
    if (mouse_h > 0) {
      gl::draw_text(pic, 10, ry + 1, "mouse right", {150, 155, 170});
      const double mid_y = ry + mouse_h / 2.0;
      for (const rp::TimedCommand* t : list) {
        const int32_t m = t->command.mouse[0];
        if (m == 0) continue;
        const double h = double(std::abs(m)) / mouse_max * (mouse_h / 2.0 - 2);
        gl::fill_rect(pic, px(t->time_ms), m > 0 ? mid_y - h : mid_y, 2, std::max(1.0, h),
                      m > 0 ? gl::Rgba{110, 200, 120} : gl::Rgba{230, 90, 70});
      }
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

// THE KEYS OVER A DEMO (hud/keys_overlay.hpp, `demo_keys 1`): one player's keys at four moments
// of a recording, drawn as the window draws them over the demo, each panel captioned with its time.
gl::Picture keys_strip(const rp::InputTrack& keys, uint32_t player, const std::string& title) {
  constexpr int kPanelW = 330, kPanelH = 200, kMoments = 4;
  const int w = kPanelW * kMoments, h = kPanelH + 30;
  ge::ui::DrawList dl;
  dl.begin(w, h);
  dl.rect({0, 0, float(w), float(h)}, ge::ui::hex(0x12141a));
  std::vector<int64_t> times;
  for (const rp::TimedCommand& t : keys.commands)
    if (t.command.player == player) times.push_back(t.time_ms);
  std::vector<double> at;
  for (int k = 0; k < kMoments && !times.empty(); k++) {
    const size_t i = times.size() * size_t(2 * k + 1) / size_t(2 * kMoments);
    at.push_back(double(times[i]) / 1000.0);
    const float x0 = float(k * kPanelW);
    dl.rect({x0 + 6, 30, kPanelW - 12, kPanelH - 6}, ge::ui::hex(0x2a2f3a), 6);
    ge::hud::draw_keys(dl, ge::hud::Style{}, {x0 + 18, 44}, 30,
                       rp::keys_picture(keys, player, at.back() * 1000));
  }
  ge::ui::Image img = ge::ui::make_image(w, h, {0, 0, 0, 1});
  ge::ui::render(dl, img);
  gl::Picture pic{img.width, img.height, std::move(img.rgba)};
  gl::draw_text(pic, 12, 9, title, {200, 205, 215});
  for (size_t k = 0; k < at.size(); k++)
    gl::draw_text(pic, int(k) * kPanelW + 14, kPanelH + 12, "at " + fmt(at[k], 2) + " s",
                  {150, 155, 170});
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
  std::vector<uint8_t> level;     // the map served, for a game the lab writes one for
  std::vector<int64_t> frame_ms;  // each recorded frame's time, as the recording stamps it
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
  c.bots_rest = 0;     // the match plays from the first frame, before anyone joins
  if (game == "q1") {  // the halls, which the sebot clients read too
    c.root = (fs::temp_directory_path() / "ge_lab_se_inputs_q1").string();
    c.map = "halls";
    if (!cn::team_halls_folder(c.root, error)) return false;
  } else {
    const fs::path root = fs::temp_directory_path() / ("ge_lab_se_inputs_" + game);
    std::error_code ec;
    fs::remove_all(root, ec);
    if (!(game == "q2" ? write_q2_hall(root, error) : write_q3_hall(root, out.level, error)))
      return false;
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

  // The clients: Quake II's two scripted ones, Quake III's scripted ones; Quake's are sebot
  // clients of a free for all.
  cn::Beside bots;
  const int wanted = game == "q1" ? static_cast<int>(lab.arg_num("bots")) : 0;
  if (game == "q1") {
    cn::BesideConfig bc;
    bc.game = &cn::squad_q1();
    bc.net = &net;
    bc.server = gn::sim_address(0, server_port);
    bc.sides = {{"", 4, wanted}};
    bc.seed = seed;
    bc.basedir = c.root;
    if (!cn::beside_start(bots, bc, error)) return false;
  }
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
    cn::beside_tick(bots, s.now_us);
  };
  const int64_t per_s = std::llround(1.0 / s.frame_s);
  for (int64_t f = 0; f < 2 * per_s; f++) step();  // the players join and play
  for (int64_t f = 0; f < 12 * per_s && cn::beside_on_map(bots) < wanted; f++) step();
  gs::Recording rec;
  rec.keyframe_seconds = 2;
  if (!gs::record_begin(rec, s, error)) return false;
  const int64_t frames = seconds * per_s;
  for (int64_t f = 0; f < frames; f++) {
    step();
    gs::record_frame(rec, s);
    out.frame_ms.push_back(s.now_us / 1000);
  }
  gs::record_finish(rec, s);
  cn::beside_stop(bots);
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

// THROUGH THE MOVE: each player's commands off the track run again from the recording's first
// keyframe (q3_command_replay.hpp), held after every frame to the place, speed and time the
// recording shows him at.
struct Replayed {
  uint32_t player = 0;
  int64_t commands = 0, frames = 0, exact = 0;
  int64_t by_rules = 0;  // frames the rules moved him (a hit, a teleporter, a death, a start)
  double worst = 0;      // units
  std::vector<std::pair<sh::Vec3f, sh::Vec3f>> path;  // recorded, replayed, a pair a frame
  std::vector<double> miss;                           // units, a frame
};

// Three floats the same to the bit.
bool same_bits(const float a[3], const float b[3]) {
  for (int k = 0; k < 3; k++)
    if (std::bit_cast<uint32_t>(a[k]) != std::bit_cast<uint32_t>(b[k])) return false;
  return true;
}

std::vector<Replayed> replay_q3(const Match& m, const std::vector<rp::TimedCommand>& commands,
                                std::string& error) {
  std::vector<Replayed> out;
  br::Map level;
  if (!br::read_bsp(m.level, &level, &error)) return out;
  br::BrushTracer tracer(level, br::TraceRules::q3);
  cn::Q3MatchReplay replay;
  replay.solids.map = shooters_edge::server::q3_brush_collide(tracer);
  gs::Playback pb;
  if (!gs::playback_open(pb, cn::q3_dedicated_game(), m.bytes, error)) return out;
  if (!gs::playback_seek(pb, 0, error)) return out;
  const auto& st = *static_cast<const cn::Q3TvState*>(pb.watch);
  std::array<bool, gc::kQ3MaxClients> present{};
  std::array<gc::Q3PlayerState, gc::kQ3MaxClients> states{};
  for (size_t n = 0; n < st.players.size(); n++) {
    present[n] = st.players[n].present;
    states[n] = st.players[n].state;
    if (!present[n]) continue;
    out.emplace_back();
    out.back().player = uint32_t(n);
  }
  cn::q3_match_replay_start(replay, present.data(), states.data(), gc::kQ3MaxClients);
  int32_t clock = st.server_time;
  size_t next = 0;
  std::array<gc::Q3PlayerState, gc::kQ3MaxClients> before = states;
  for (size_t f = 0; f < m.frame_ms.size(); f++) {
    if (!gs::playback_step(pb, error)) break;
    // The commands the frame shows run, in the order the server ran them: on until the next
    // one's player stands at the time the frame has him at.
    for (; next < commands.size(); next++) {
      const uint32_t p = commands[next].command.player;
      if (p < present.size() && present[p] &&
          replay.players[p].state.command_time >= st.players[p].state.command_time)
        break;
      cn::q3_match_replay_run(replay, commands[next].command, clock);
    }
    for (Replayed& r : out) {
      const gc::Q3PlayerState& rec = st.players[r.player].state;
      const cn::Q3CommandReplay& run = replay.players[r.player];
      r.commands = run.run;
      // Moved by the rules: his state is taken off the recording again.
      if (cn::q3_moved_by_rules(std::exchange(before[r.player], rec), rec)) {
        cn::q3_match_replay_take(replay, int(r.player), rec);
        r.by_rules++;
        r.path.emplace_back(gc::q3_vec(rec.origin), gc::q3_vec(rec.origin));
        r.miss.push_back(-1);
        continue;
      }
      const sh::Vec3f a = gc::q3_vec(rec.origin), b = gc::q3_vec(run.state.origin);
      const double dx = double(a.x) - b.x, dy = double(a.y) - b.y, dz = double(a.z) - b.z;
      const double miss = std::sqrt(dx * dx + dy * dy + dz * dz);
      const bool same = same_bits(rec.origin, run.state.origin) &&
                        same_bits(rec.velocity, run.state.velocity) &&
                        rec.command_time == run.state.command_time;
      r.frames++;
      r.exact += same ? 1 : 0;
      r.worst = std::max(r.worst, miss);
      r.path.emplace_back(a, b);
      r.miss.push_back(miss);
    }
    clock = st.server_time;
  }
  error.clear();
  return out;
}

// THE REPLAY PICTURED: each player's path over the hall from above as the recording has it (his
// colour) with the replay's place each frame on it (white where it landed to the bit, red where
// it did not), the frames the rules moved him marked in grey; under it a strip a player, a tick a
// frame: green landed, grey taken off the recording again, red missed.
gl::Picture replay_picture(const std::vector<Replayed>& rs) {
  const float lo_x = kQ3HallLo[0], lo_y = kQ3HallLo[1], hi_x = kQ3HallHi[0], hi_y = kQ3HallHi[1];
  const int map_w = 640, map_h = 412, left = 20, top = 30, strip = 16;
  const int h = top + map_h + 20 + strip * int(rs.size()) + 30;
  gl::Picture pic = gl::create_picture(left * 2 + map_w + 150, h, {18, 20, 26});
  gl::draw_text(pic, 12, 9,
                "Q3: EACH PLAYER'S COMMANDS RUN AGAIN THROUGH THE MOVE FROM THE KEYFRAME",
                {200, 205, 215});
  gl::fill_rect(pic, left, top, map_w, map_h, {28, 31, 40});
  const double span = std::max(double(hi_x - lo_x), double(hi_y - lo_y) * map_w / map_h);
  const auto px = [&](sh::Vec3f v) {
    return std::pair<double, double>{left + (v.x - lo_x) / span * map_w,
                                     top + map_h - (v.y - lo_y) / span * map_w};
  };
  for (const auto& b : kQ3HallBlocks) {
    const auto [x0, y0] = px({b[0], b[4], 0});
    const auto [x1, y1] = px({b[3], b[1], 0});
    gl::fill_rect(pic, x0, y0, x1 - x0, y1 - y0, {58, 62, 74});
  }
  int n = 0;
  for (const Replayed& r : rs) {
    const gl::Rgba c = colour_of(n);
    for (size_t i = 1; i < r.path.size(); i++) {
      const auto [x0, y0] = px(r.path[i - 1].first);
      const auto [x1, y1] = px(r.path[i].first);
      if (std::abs(x1 - x0) + std::abs(y1 - y0) < 40) gl::draw_line(pic, x0, y0, x1, y1, c);
    }
    for (size_t i = 0; i < r.path.size(); i += 8) {
      const auto [x, y] = px(r.path[i].second);
      const gl::Rgba dot = r.miss[i] < 0    ? gl::Rgba{120, 125, 135}
                           : r.miss[i] == 0 ? gl::Rgba{240, 240, 240}
                                            : gl::Rgba{240, 60, 60};
      gl::fill_rect(pic, x - 1, y - 1, 2, 2, dot);
    }
    gl::draw_text(pic, left + map_w + 14, top + 6 + n * 52, "player " + std::to_string(r.player),
                  c);
    gl::draw_text(pic, left + map_w + 14, top + 18 + n * 52,
                  std::to_string(r.exact) + " of " + std::to_string(r.frames) + " landed",
                  {170, 175, 185});
    gl::draw_text(pic, left + map_w + 14, top + 30 + n * 52,
                  std::to_string(r.by_rules) + " by the rules", {130, 135, 145});
    // The strip.
    const int y = top + map_h + 20 + strip * n;
    gl::draw_text(pic, left, y + 3, std::to_string(r.player), c);
    const double w = double(map_w - 20) / double(std::max<size_t>(1, r.miss.size()));
    for (size_t i = 0; i < r.miss.size(); i++)
      gl::fill_rect(pic, left + 20 + double(i) * w, y + 2, std::max(1.0, w), strip - 5,
                    r.miss[i] < 0    ? gl::Rgba{90, 95, 105}
                    : r.miss[i] == 0 ? gl::Rgba{90, 190, 110}
                                     : gl::Rgba{240, 60, 60});
    n++;
  }
  gl::draw_text(pic, left, h - 18,
                "green: landed to the bit   grey: a hit, a death or a start, taken off the "
                "recording again   red: missed",
                {150, 155, 170});
  return pic;
}

void through_the_move(gl::Lab& lab, const Match& m, const std::vector<rp::TimedCommand>& commands) {
  std::string error;
  const std::vector<Replayed> rs = replay_q3(m, commands, error);
  if (!error.empty() || rs.empty()) {
    lab.fail("q3: the commands could not be run again from the recording's keyframe: " + error,
             "next: check q3_command_replay.hpp and the recording's keyframe; skill: replay.");
    return;
  }
  int64_t frames = 0, exact = 0, by_rules = 0;
  double worst = 0;
  gl::LabTable table{"q3: each player's commands run again through the move from the keyframe",
                     {"player", "commands run", "frames held", "landed to the bit",
                      "moved by the rules", "worst miss (units)"},
                     {}};
  for (const Replayed& r : rs) {
    frames += r.frames;
    exact += r.exact;
    by_rules += r.by_rules;
    worst = std::max(worst, r.worst);
    table.rows.push_back({std::to_string(r.player), std::to_string(r.commands),
                          std::to_string(r.frames), std::to_string(r.exact),
                          std::to_string(r.by_rules), fmt(r.worst, 3)});
  }
  lab.table(table);
  lab.metric("q3.replay.frames", double(frames), "count");
  lab.metric("q3.replay.landed", double(exact), "count");
  lab.metric("q3.replay.by-rules", double(by_rules), "count");
  lab.metric("q3.replay.worst-miss", worst, "units");
  lab.shot({"replay-q3",
            "Q3: EACH PLAYER'S COMMANDS RUN AGAIN THROUGH THE MOVE",
            "From the recording's first keyframe, every player's commands off the track run in "
            "the order the server ran them through the game's move over the hall, the others in "
            "the way; after every frame the replay is held to the place, speed and time the "
            "recording shows. A hit, a death or a fresh start moves a player by the rules, not his "
            "commands: there he is taken off the recording again.",
            "every white dot on its path and a green strip: the commands alone landed each player "
            "where the recording has him, to the bit",
            {{"seconds", lab.arg("seconds")}, {"seed", lab.arg("seed")}}},
           replay_picture(rs));
  if (exact != frames)
    lab.fail("q3: " + std::to_string(frames - exact) + " of " + std::to_string(frames) +
                 " frames: a player's commands run again did not land where the recording has "
                 "him (worst " +
                 fmt(worst, 3) + " units)",
             "next: compare q3_command_replay.cpp's command and move with q3_turn.cpp's `run`; "
             "a push the rules gave that q3_moved_by_rules missed; skill: replay.");
}

// THE ROWS (M82e): every player's samples read off the recording by the game's watcher
// (client/demos/ged_rows.hpp), each command paired with his place in the frame before; drawn from
// above, a line a player, bright where a move key was down.
gl::Picture rows_picture(const cl::GedRowRead& r, const std::string& title) {
  constexpr int kW = 560, kH = 420, kPad = 30;
  float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
  for (const cl::GedPlayerTrack& p : r.players)
    for (const cl::RowSample& m : p.track.samples) {
      lo[0] = std::min(lo[0], m.origin.x);
      lo[1] = std::min(lo[1], m.origin.y);
      hi[0] = std::max(hi[0], m.origin.x);
      hi[1] = std::max(hi[1], m.origin.y);
    }
  gl::Picture pic = gl::create_picture(kW, kH, {14, 16, 22});
  gl::draw_text(pic, 12, 9, title, {200, 205, 215});
  const float span = std::max({hi[0] - lo[0], hi[1] - lo[1], 64.0f});
  const double k = double(std::min(kW, kH) - 2 * kPad - 20) / span;
  const auto at = [&](const sh::Vec3f& o) {
    return std::pair<double, double>{kPad + (o.x - lo[0]) * k, kH - kPad - (o.y - lo[1]) * k};
  };
  int n = 0;
  for (const cl::GedPlayerTrack& p : r.players) {
    const gl::Rgba c = colour_of(n);
    const gl::Rgba dim{uint8_t(c.r / 3), uint8_t(c.g / 3), uint8_t(c.b / 3), 255};
    const std::vector<cl::RowSample>& v = p.track.samples;
    for (size_t i = 1; i < v.size(); i++) {
      if (v[i].segment != v[i - 1].segment) continue;
      const auto [x0, y0] = at(v[i - 1].origin);
      const auto [x1, y1] = at(v[i].origin);
      const bool keys = v[i].action.forward != 0 || v[i].action.side != 0;
      gl::draw_line(pic, x0, y0, x1, y1, keys ? c : dim);
    }
    gl::draw_text(pic, kW - 150, 30 + 14 * n,
                  "slot " + std::to_string(p.slot) + ": " + std::to_string(v.size()) + " rows", c);
    n++;
  }
  return pic;
}

void rows_of_game(gl::Lab& lab, const std::string& game, const Match& m, gl::LabTable& table) {
  cl::GedRowGame g;
  g.game = &game_of(game);
  g.place = game == "q2"   ? cn::q2_watch_place()
            : game == "q3" ? cn::q3_watch_place()
                           : cn::qw_watch_place();
  cl::GedRowRead r;
  std::string error;
  if (!cl::ged_row_tracks(m.bytes, g, r, error)) {
    lab.fail(game + ": the recording gave no training samples: " + error,
             "next: run make test T=shooters_edge_ged_rows; skill: shooterbots.");
    return;
  }
  int64_t samples = 0, segments = 0, keys = 0;
  for (const cl::GedPlayerTrack& p : r.players) {
    samples += int64_t(p.track.samples.size());
    segments += p.track.segments;
    for (const cl::RowSample& s : p.track.samples)
      keys += s.action.forward != 0 || s.action.side != 0 || s.action.jump ? 1 : 0;
  }
  const double paired = r.commands > 0 ? 100.0 * double(r.paired) / double(r.commands) : 0.0;
  lab.metric(game + ".rows.players", double(r.players.size()), "count");
  lab.metric(game + ".rows.samples", double(samples), "count");
  lab.metric(game + ".rows.paired", paired, "%");
  table.rows.push_back({game, std::to_string(r.players.size()), std::to_string(r.frames),
                        std::to_string(r.commands), fmt(paired, 1), std::to_string(samples),
                        std::to_string(segments), std::to_string(keys)});
  lab.shot({"rows-" + game,
            "EVERY PLAYER'S SAMPLES: " + upper(game),
            "The server's own recording read for the bots' net: the game's watcher stepped over "
            "the frames, each player's commands paired with his place in the frame before. Each "
            "line is a player seen from above, bright where a move key was down.",
            "a line for every player alive in the recording; few dim stretches",
            {{"game", game}}},
           rows_picture(r, upper(game) + ": " + std::to_string(samples) + " samples, " +
                               fmt(paired, 1) + "% of commands paired"));
  if (r.players.empty() || samples == 0)
    lab.fail(game + ": no player gave a training sample",
             "next: check the game's WatchPlaceFn (server/watch_place.hpp); skill: shooterbots.");
}

void run_game(gl::Lab& lab, const std::string& game, gl::LabTable& table, gl::LabTable& rows) {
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
  std::map<std::string, int> shots;  // the shots by the weapon that made them
  int as_sent = 0, moving = 0, in_hand = 0, fired_up = 0;
  for (const rp::TimedCommand& t : commands) {
    per_player[t.command.player]++;
    in_hand += t.command.weapon != 0 ? 1 : 0;
    if (t.command.fired != 0) {
      shots[rp::weapon_name(layout, t.command.fired)]++;
      fired_up += (t.command.buttons & 1u) == 0 ? 1 : 0;
    }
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
  int shot_total = 0;
  std::string by_weapon;
  for (const auto& [name, n] : shots) {
    shot_total += n;
    by_weapon += (by_weapon.empty() ? "" : ", ") + name + " " + std::to_string(n);
  }
  lab.metric(game + ".commands-weapon-in-hand", in_hand, "count");
  lab.metric(game + ".shots", shot_total, "count");
  lab.metric(game + ".shots-attack-up", fired_up, "count");
  table.rows.push_back(
      {game, layout.buttons, std::to_string(per_player.size()), std::to_string(commands.size()),
       fmt(rate, 1), game == "q1" ? "bots" : std::to_string(as_sent),
       std::to_string(played) + " of " + std::to_string(m.frames),
       std::to_string(100 * in_hand / std::max<int>(1, int(commands.size()))) + "%",
       by_weapon.empty() ? "none" : by_weapon});
  const char* who = game == "q1"   ? "Quake's sebot clients on the halls"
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
  std::string no_keys;
  const std::optional<rp::InputTrack> keys = rp::find_input(m.bytes, {}, no_keys);
  if (keys) {
    // The window draws the keys at the demo's own clock: it runs on the track's.
    cl::Demo d;
    double first = -1, last = -1;
    if (cl::open_demo(m.bytes, d, error)) {
      first = d.state.time;
      while (cl::next_frame(d, error) == cl::DemoRead::frame) last = d.state.time;
    }
    if (first >= 0) {  // a recording the window plays (Quake III Arena's, here)
      lab.metric(game + ".keys.demo-clock-first-s", first, "s");
      lab.metric(game + ".keys.demo-clock-last-s", last, "s");
      lab.metric(game + ".keys.track-last-s", double(keys->commands.back().time_ms) / 1000.0, "s");
    }
  }
  if (keys)
    lab.shot({"keys-over-" + game,
              "THE KEYS OVER THE " + upper(game) + " SERVER'S RECORDING (DEMO_KEYS 1)",
              "One player's keys as the window draws them over the server's recording, read by "
              "the names its header gives the buttons; the path box shows the view's turn, since "
              "a server never sees the mouse.",
              "the keys lit as the bot moves and fires; VIEW under the path box",
              {{"game", game}}},
             keys_strip(*keys, keys->commands.front().command.player,
                        upper(game) + " SERVER RECORDING: DEMO_KEYS 1"));
  if (game == "q3") through_the_move(lab, m, commands);
  rows_of_game(lab, game, m, rows);
  if (game != "q1" && as_sent != static_cast<int>(commands.size()))
    lab.fail(game + ": " + std::to_string(int(commands.size()) - as_sent) +
                 " recorded commands are none the clients sent",
             "next: compare the hand-over's fields with the client's command; skill: replay.");
}

// A CLIENT RECORDING PACKED (client/demos/demo_commands.hpp): a QuakeWorld client recording of a
// player walking a loop through the halls, packed into a replay file as `secli demos pack` packs
// it; its commands track read back is held to the recording's own commands, one for one.
void run_client_pack(gl::Lab& lab, gl::LabTable& table) {
  namespace cl = shooters_edge::client;
  const std::vector<uint8_t> bytes =
      cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 600));
  std::vector<cl::DemoCmd> own;
  cl::Demo d;
  std::string error;
  if (cl::open_demo(bytes, d, error)) {
    own.insert(own.end(), d.state.commands.begin(), d.state.commands.end());
    while (cl::next_frame(d, error) == cl::DemoRead::frame)
      own.insert(own.end(), d.state.commands.begin(), d.state.commands.end());
  }
  // The counts a mouse at 0.022 degrees a count, sensitivity 3, gave for each turn of the view (a
  // turn left is a move left): what the window keeps beside each command it sends (M84c).
  cl::DemoPackOptions options;
  for (size_t i = 0; i < own.size(); i++) {
    double turn = i == 0 ? 0.0 : double(own[i].angles.y) - double(own[i - 1].angles.y);
    turn -= 360.0 * std::round(turn / 360.0);
    options.mouse.push_back(
        {static_cast<int32_t>(std::lround(-turn / 0.066)), static_cast<int32_t>(i % 3) - 1});
  }
  std::vector<uint8_t> packed;
  rp::CommandLayout layout;
  std::vector<rp::TimedCommand> got;
  if (!cl::pack_demo(bytes, packed, error, options) ||
      !rp::stream_commands(packed, layout, got, error)) {
    lab.fail("qwd: the packed client recording's commands did not read back: " + error,
             "next: run make test T=shooters_edge_demo_commands; skill: replay.");
    return;
  }
  int same = 0;
  for (size_t i = 0; i < std::min(got.size(), own.size()); i++) {
    const rp::PlayerCommand& p = got[i].command;
    const cl::DemoCmd& c = own[i];
    same += p.msec == uint32_t(c.msec) && p.buttons == uint32_t(c.buttons) &&
                    p.view[1] == c.angles.y && p.move[0] == float(c.forward) &&
                    p.move[1] == float(c.side) && p.mouse[0] == options.mouse[i][0] &&
                    p.mouse[1] == options.mouse[i][1]
                ? 1
                : 0;
  }
  lab.metric("qwd.commands.recorded", double(own.size()), "count");
  lab.metric("qwd.commands.read-back", double(got.size()), "count");
  lab.metric("qwd.commands.same", same, "count");
  lab.metric("qwd.packed.bytes", double(packed.size()), "bytes");
  table.rows.push_back({"qwd (" + layout.by + ")", layout.buttons, "1", std::to_string(got.size()),
                        "-", std::to_string(same), "-", "-", "-"});
  lab.shot({"keys-qwd",
            "A QUAKEWORLD CLIENT RECORDING'S OWN COMMANDS, PACKED WITH THE MOUSE",
            "A client recording keeps every command its player sent; packed into a replay file "
            "they go onto the commands track too, each with the pointer's raw counts the window "
            "kept beside it, read back here as the game's CLI reads them.",
            "the loop's steady turn of the view, the mouse moving left with it, and forward held "
            "throughout",
            {}},
           timeline(layout, got, "QWD PACKED: " + layout.buttons));
  std::string no_keys;
  if (const auto keys = rp::find_input(packed, {}, no_keys))
    lab.shot({"keys-over-qwd",
              "THE KEYS OVER A QUAKEWORLD DEMO (DEMO_KEYS 1)",
              "The keys the window draws over a demo of a player's own recording: the move keys "
              "lit by the way the command moved, jump and fire while held, and the mouse's path "
              "over the last half second (the newest point at the red mark).",
              "W lit throughout the loop; the mouse's path running left as the view turns left",
              {}},
             keys_strip(*keys, keys->commands.front().command.player, "QWD: DEMO_KEYS 1"));
  if (got.empty() || got.size() != own.size() || same != int(own.size()))
    lab.fail("qwd: " + std::to_string(got.size()) + " commands read back of " +
                 std::to_string(own.size()) + " recorded, " + std::to_string(same) + " the same",
             "next: compare demo_commands.cpp's fields with the demo reader's DemoCmd; skill: "
             "replay.");
}

void run(gl::Lab& lab) {
  gl::LabTable table{
      "each game's recording: the commands track read back",
      {"game", "buttons named", "players", "commands", "per player a second", "as the clients sent",
       "frames played back", "weapon in hand", "shots by weapon"},
      {}};
  gl::LabTable rows{
      "each game's recording read into training samples (M82e)",
      {"game", "players", "frames", "commands", "paired %", "samples", "segments", "keys down"},
      {}};
  for (const std::string& game : split(lab.arg("games"))) {
    if (game == "qwd") {
      run_client_pack(lab, table);
      continue;
    }
    if (game != "q1" && game != "q2" && game != "q3") {
      lab.fail("unknown game '" + game + "'", "next: pass --games=q1,q2,q3,qwd.");
      return;
    }
    run_game(lab, game, table, rows);
  }
  lab.table(table);
  if (!rows.rows.empty()) lab.table(rows);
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
        {"games", "q1,q2,q3,qwd",
         "the games served: q1 (sebot clients on the halls), q2 (two clients in a hall), q3 (four "
         "clients in a hall); qwd: a QuakeWorld client recording packed"},
        {"bots", "4", "Quake's bots"},
        {"seconds", "8", "the recording's length"},
        {"seed", "5", "the match's and the network's stream"},
    },
    "--seconds=3",
    run,
};
GE_LAB(kSpec);

}  // namespace
