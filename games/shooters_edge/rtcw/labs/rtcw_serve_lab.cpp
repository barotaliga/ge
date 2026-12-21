// LAB: Return to Castle Wolfenstein served (rtcw/net/rtcw_serve.hpp). A client of each release
// joins a server and wanders: on a small hall with a crate always, and with --content on the
// game's own maps (escape1 in single player and mp_beach in multiplayer unless --maps names
// others). Each run reports whether the client got in, how many snapshots it took and the most
// entities one carried, the brush models and spots the level holds, the campaign's scripts, and
// how far the player went; its path is drawn from above.
//
// ge:summary Lab: Return to Castle Wolfenstein served on a hall and the game's maps, a client of
// ge:summary each release joining and wandering
// ge:keywords rtcw serve served-match lab client join wander snapshot entities campaign-scripts
// ge:skill labs net shooter
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/rtcw/net/rtcw_serve.hpp"

namespace {

namespace br = ge::brush;
namespace cn = shooters_edge::net;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace g3 = ge::gen3;
namespace sv = shooters_edge::server;
using ge::core::num::to_fixed;

struct Mail {
  gn::Address from;
  std::vector<uint8_t> bytes;
};

// The datagrams between the server and its one client, carried by hand.
struct Wire {
  gn::Address server_at = gn::loopback_v4(27960), client_at = gn::loopback_v4(27961);
  std::deque<Mail> to_server, to_client;
};

bool wire_send(void* ctx, const gn::Address& /*to*/, const uint8_t* data, size_t size) {
  auto& w = *static_cast<Wire*>(ctx);
  w.to_client.push_back({w.server_at, {data, data + size}});
  return true;
}

int wire_receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from) {
  auto& w = *static_cast<Wire*>(ctx);
  if (w.to_server.empty()) return -1;
  const Mail mail = std::move(w.to_server.front());
  w.to_server.pop_front();
  const size_t n = std::min(capacity, mail.bytes.size());
  std::copy_n(mail.bytes.begin(), n, buffer);
  from = mail.from;
  return static_cast<int>(n);
}

// What one served level is put to.
struct Level {
  std::string name;
  const br::Map* map = nullptr;
  std::string entity_script, cast_script;
  std::vector<uint8_t> bot_small, bot_large, route_small, route_large;
};

struct Run {
  bool active = false;
  int snapshots = 0, most_entities = 0, brush_models = 0, spots = 0, scripts = 0;
  int casts = 0, casts_walked = 0;  // characters seated; those that left their spot by 32
  int noises = 0, casts_heard = 0;  // steps, landings and doors; characters who heard one
  int doors = 0, door_teams = 0, doors_locked = 0, doors_opened = 0,
      uses_refused = 0;  // the level's doors: parts, teams, locked
  double distance = 0;
  std::string fault, end;  // the fault that stopped it; where the player ended
  gl::Trace path;
};

template <gc::RtcwRelease kRelease>
Run serve_one(const Level& level, double seconds) {
  using End = cn::RtcwEndGame<kRelease>;
  Run out;
  out.path.label = level.name;
  br::BrushTracer tracer(*level.map);
  Wire wire;
  gn::Transport socket;
  gn::open_pipe_transport(socket, gn::DatagramPipe{wire_send, wire_receive, &wire});
  auto serve = std::make_unique<cn::RtcwServe<kRelease>>();
  cn::RtcwServeConfig config;
  config.host.server.max_clients = 8;
  config.rules.game_type =
      kRelease == gc::RtcwRelease::kSingle ? gc::kRtcwGameSingle : gc::kRtcwGameObjective;
  config.rules.entity_script = level.entity_script;
  config.rules.cast_script = level.cast_script;
  config.rules.bot_small = level.bot_small;
  config.rules.bot_large = level.bot_large;
  config.rules.route_small = level.route_small;
  config.rules.route_large = level.route_large;
  std::string error;
  if (!cn::rtcw_serve_open(*serve, socket, config, error)) {
    out.fault = error;
    return out;
  }
  if (!cn::rtcw_serve_level(*serve, level.name, level.map->entity_text,
                            sv::rtcw_brush_collide(tracer), level.map)) {
    out.fault = serve->fault;
    return out;
  }
  for (const sv::RtcwEnt& e : serve->rules.game.ents)
    out.brush_models += e.r.linked && e.r.brush_model ? 1 : 0;
  out.spots = static_cast<int>(serve->rules.spots.size());
  out.scripts = static_cast<int>(serve->rules.campaign.scripts.size());
  g3::ClientEnd<End> client;
  g3::ClientConfig cc;
  cc.qport = 2001;
  cc.info = "\\name\\BJ\\rate\\25000\\snaps\\20";
  g3::client_start(client, cc, [&wire](const gn::Address&, std::span<const uint8_t> d) {
    wire.to_server.push_back({wire.client_at, {d.begin(), d.end()}});
  });
  int64_t now_us = 1'000'000;
  g3::client_connect(client, wire.server_at, static_cast<int32_t>(now_us / 1000));
  bool asked_side = false;
  float yaw = 0;
  int held = 0;
  float last_x = 0, last_y = 0;
  std::array<bool, cn::kRtcwMaxClients> seen{};
  std::array<bool, sv::kRtcwWatchSlots> heard{};
  std::array<ge::shooter::Vec3f, cn::kRtcwMaxClients> first{};
  const int steps = static_cast<int>(seconds * 100);
  for (int i = 0; i < steps; ++i) {
    now_us += 10'000;
    const auto now = static_cast<int32_t>(now_us / 1000);
    serve->serve_frame(now_us);
    while (!wire.to_client.empty()) {
      const Mail mail = std::move(wire.to_client.front());
      wire.to_client.pop_front();
      g3::client_receive(client, mail.from, mail.bytes, now);
      for (const g3::ClientEvent& e : client.events) {
        if (e.kind != g3::ClientEvent::Kind::snapshot) continue;
        ++out.snapshots;
        out.most_entities = std::max(out.most_entities, client.stream.newest.entity_count);
      }
      client.events.clear();
    }
    g3::client_frame(client, now);
    if (client.stage == g3::ClientStage::active && kRelease == gc::RtcwRelease::kMulti &&
        !asked_side) {
      g3::client_command(client, "team b 0 3 0 0");
      asked_side = true;
    }
    if (client.stage >= g3::ClientStage::primed) {
      gc::RtcwCommand move{};
      move.server_time = client.stream.newest.server_time;
      move.forward_move = 127;
      move.angles[1] = gc::rtcw_angle_to_short(yaw);
      g3::client_move(client, move, now);
    }
    client.events.clear();
    for (size_t slot = 1; slot < seen.size(); ++slot) {
      const sv::RtcwEnt& e = serve->rules.game.ents[slot];
      if (slot < heard.size() && serve->rules.campaign.moods[slot].heard_at > 0) heard[slot] = true;
      if (seen[slot] || !e.r.linked || (e.r.sv_flags & sv::kRtcwSvCast) == 0) continue;
      seen[slot] = true;
      first[slot] = e.r.origin;
    }
    const gc::RtcwPlayerState& ps = serve->rules.game.clients[0];
    if (serve->rules.seats[0].state != sv::RtcwSeatState::kPlaying ||
        ps.move_type != gc::kRtcwMoveNormal)
      continue;
    const float dx = ps.origin[0] - last_x, dy = ps.origin[1] - last_y;
    const double step = std::sqrt(static_cast<double>(dx * dx + dy * dy));
    if (!out.path.x.empty() && step < 64) out.distance += step;
    last_x = ps.origin[0];
    last_y = ps.origin[1];
    held = step < 0.5 ? held + 1 : 0;
    if (held >= 30) {  // held up for 0.3 s: turn aside by an odd angle
      yaw += 97;
      held = 0;
    }
    if (i % 10 == 0) {
      out.path.x.push_back(ps.origin[0]);
      out.path.y.push_back(ps.origin[1]);
    }
  }
  out.active = client.stage == g3::ClientStage::active;
  for (size_t slot = 1; slot < seen.size(); ++slot) {
    if (!seen[slot]) continue;
    ++out.casts;
    const ge::shooter::Vec3f at = serve->rules.game.ents[slot].r.origin;
    const float dx = at.x - first[slot].x, dy = at.y - first[slot].y;
    out.casts_walked += dx * dx + dy * dy > 32.0f * 32.0f ? 1 : 0;
  }
  out.noises = serve->rules.noises;
  out.casts_heard = static_cast<int>(std::count(heard.begin(), heard.end(), true));
  for (const sv::RtcwDoorPart& d : serve->rules.door_parts.parts) {
    ++out.doors;
    out.door_teams += d.lead == d.entity ? 1 : 0;
    out.doors_locked += d.lead == d.entity && d.key >= sv::kRtcwDoorKeyNamed ? 1 : 0;
  }
  out.doors_opened = serve->rules.door_parts.opened;
  out.uses_refused = serve->rules.door_parts.refused;
  const gc::RtcwPlayerState& ps = serve->rules.game.clients[0];
  out.end = "side " + std::to_string(serve->rules.seats[0].team) + ", move type " +
            std::to_string(ps.move_type) + ", at " + to_fixed(ps.origin[0], 0) + " " +
            to_fixed(ps.origin[1], 0) + " " + to_fixed(ps.origin[2], 0);
  return out;
}

// A hall 1024 square with a floor and a crate (brush model 1), and its spots.
br::Map hall_map() {
  br::BrushWorld world;
  world.models.resize(2);
  const float floor_lo[3] = {-512, -512, -16}, floor_hi[3] = {512, 512, 0};
  const float roof_lo[3] = {-512, -512, 256}, roof_hi[3] = {512, 512, 272};
  world.models[0].push_back(br::box_brush(floor_lo, floor_hi));
  world.models[0].push_back(br::box_brush(roof_lo, roof_hi));
  const float walls[4][2][3] = {{{-528, -512, 0}, {-512, 512, 256}},
                                {{512, -512, 0}, {528, 512, 256}},
                                {{-512, -528, 0}, {512, -512, 256}},
                                {{-512, 512, 0}, {512, 528, 256}}};
  for (const auto& w : walls) world.models[0].push_back(br::box_brush(w[0], w[1]));
  const float crate_lo[3] = {224, -32, 0}, crate_hi[3] = {288, 32, 64};
  world.models[1].push_back(br::box_brush(crate_lo, crate_hi));
  const auto block = [](std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    return e;
  };
  world.entities = {
      block({{"classname", "info_player_start"}, {"origin", "0 0 24"}}),
      block({{"classname", "info_player_intermission"}, {"origin", "-256 0 128"}}),
      block({{"classname", "team_CTF_bluespawn"}, {"origin", "-128 0 24"}}),
      block({{"classname", "func_static"}, {"model", "*1"}}),
  };
  std::vector<uint8_t> bytes;
  std::string why;
  br::Map map;
  br::write_brush_world(world, &bytes, &why, br::Family::v46);
  br::read_bsp(bytes, &map, &why);
  return map;
}

// The multiplayer program's packs: the first pack and the `mp_` packs, in name order.
std::string text_of(const content::SearchPath& files, const std::string& path) {
  std::vector<uint8_t> store;
  const auto bytes = content::find_file(files, path, store);
  return {bytes.begin(), bytes.end()};
}

std::vector<uint8_t> bytes_of(const content::SearchPath& files, const std::string& path) {
  std::vector<uint8_t> store;
  const auto bytes = content::find_file(files, path, store);
  return {bytes.begin(), bytes.end()};
}

void report(gl::Lab& lab, gl::LabTable& table, const std::string& name, const char* release,
            const Run& r) {
  if (!r.fault.empty()) lab.note("rtcw-serve: " + name + ": " + r.fault);
  lab.note("rtcw-serve: " + name + ": the player ended " + r.end);
  if (r.casts > 0)
    lab.note("rtcw-serve: " + name + ": " + std::to_string(r.casts) + " characters seated, " +
             std::to_string(r.casts_walked) +
             " walked 32 units or more from where they appeared; " + std::to_string(r.noises) +
             " noises made, heard by " + std::to_string(r.casts_heard) + " of them");
  if (r.doors > 0)
    lab.note("rtcw-serve: " + name + ": " + std::to_string(r.doors) + " door parts in " +
             std::to_string(r.door_teams) + " doors, " + std::to_string(r.doors_locked) +
             " of them locked or opened only by what names them; characters opened " +
             std::to_string(r.doors_opened) + ", " + std::to_string(r.uses_refused) +
             " uses refused");
  table.rows.push_back({name, release, r.active ? "yes" : "no", std::to_string(r.snapshots),
                        std::to_string(r.most_entities), std::to_string(r.brush_models),
                        std::to_string(r.spots), std::to_string(r.scripts),
                        to_fixed(r.distance, 0)});
  lab.metric(name + ".active", r.active ? 1 : 0, "bool");
  lab.metric(name + ".snapshots", r.snapshots, "count");
  lab.metric(name + ".distance", r.distance, "u");
}

void shoot_paths(gl::Lab& lab, const std::string& id, const std::string& name, gl::Trace path) {
  gl::LineChart c;
  c.frame = {"RTCW SERVED: " + name + " FROM ABOVE", "the joined client's path", "x (u)", "y (u)"};
  c.spikes = false;
  c.traces.push_back(std::move(path));
  lab.shot({id,
            c.frame.title,
            "A client joins the served " + name +
                ", appears at its spot and runs ahead, turning aside by 97 degrees whenever it is "
                "held up for 0.3 s; its path from above as the server moved it.",
            "a path that leaves the spot and runs along the halls; none through a wall",
            {}},
           gl::to_picture(gl::line_chart(c).plot));
}

void run(gl::Lab& lab) {
  const double seconds = std::max(1.0, std::atof(lab.arg("seconds").c_str()));
  gl::LabTable table{
      "A client of each release served and wandering, " + to_fixed(seconds, 0) + " s",
      {"map", "release", "in", "snapshots", "most entities", "brush models", "spots", "scripts",
       "distance (u)"},
      {}};
  const br::Map hall = hall_map();
  const Level hall_level{"hall", &hall, {}, {}, {}, {}, {}, {}};
  const Run sp = serve_one<gc::RtcwRelease::kSingle>(hall_level, seconds);
  const Run mp = serve_one<gc::RtcwRelease::kMulti>(hall_level, seconds);
  report(lab, table, "hall-sp", "single player", sp);
  report(lab, table, "hall-mp", "multiplayer", mp);
  shoot_paths(lab, "hall-sp", "hall", sp.path);

  const std::string root = lab.arg("content");
  if (root.empty()) {
    lab.note("rtcw-serve: no --content, so the game's maps are not served");
    lab.table(table);
    return;
  }
  const content::Profile* row = content::find_profile("rtcw");
  content::SearchPath single, multi;
  std::string error;
  if (row == nullptr || !content::open_game_dir(root, "", single, error, *row)) {
    lab.fail("rtcw-serve: " + error, "next: point --content at the folder that holds main/");
    lab.table(table);
    return;
  }
  shooters_edge::labs::rtcw_lab_files(root, true, multi, error);
  const std::string maps = lab.arg("maps");
  std::vector<std::string> names;
  for (size_t at = 0; at <= maps.size();) {
    const size_t end = std::min(maps.find(',', at), maps.size());
    if (end > at) names.push_back(maps.substr(at, end - at));
    at = end + 1;
  }
  for (const std::string& name : names) {
    const bool mp_map = name.rfind("mp_", 0) == 0;
    const content::SearchPath& files = mp_map ? multi : single;
    std::vector<uint8_t> store;
    const auto bytes = content::find_file(files, "maps/" + name + ".bsp", store);
    br::Map map;
    if (bytes.empty() || !br::read_bsp(bytes, &map, &error)) {
      lab.note(std::string("rtcw-serve: ").append(name).append(" did not read: ").append(error));
      continue;
    }
    Level level{name, &map, {}, {}, {}, {}, {}, {}};
    if (!mp_map) {
      level.entity_script = text_of(files, "maps/" + name + ".script");
      level.cast_script = text_of(files, "maps/" + name + ".ai");
      level.bot_small = bytes_of(files, "maps/" + name + "_b0.aas");
      level.bot_large = bytes_of(files, "maps/" + name + "_b1.aas");
      level.route_small = bytes_of(files, "maps/" + name + "_b0.rcd");
      level.route_large = bytes_of(files, "maps/" + name + "_b1.rcd");
    }
    const Run r = mp_map ? serve_one<gc::RtcwRelease::kMulti>(level, seconds)
                         : serve_one<gc::RtcwRelease::kSingle>(level, seconds);
    report(lab, table, name, mp_map ? "multiplayer" : "single player", r);
    shoot_paths(lab, "map-" + name, name, r.path);
  }
  lab.table(table);
}

const gl::LabSpec kSpec{
    "rtcw-serve",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/rtcw/net/rtcw_serve.hpp (Return to Castle Wolfenstein served), "
    "rtcw/server/rtcw_game_rules.hpp",
    "net",
    "Does a client of each release of Return to Castle Wolfenstein get into a served level, take "
    "its snapshots, appear at a spot and move through it, on a hall and on the game's own maps?",
    {
        {"seconds", "12", "how long each client wanders"},
        {"content", "", "the folder that holds the game's main/ (the maps); empty: the hall alone"},
        {"maps", "escape1,mp_beach", "a comma list of the game's maps to serve"},
    },
    "--seconds=4",
    run,
};
GE_LAB(kSpec);

}  // namespace
