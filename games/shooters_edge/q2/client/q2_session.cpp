// Quake II's session settings over the shared session (q2_session.hpp).
//
// ge:summary Quake II's session settings over the shared session, and its map's version check
// ge:keywords q2 cl_thirdperson_range timescale fixedtime cl_paused map-version
// ge:skill console shooter
// ge:test tests/shooters_edge_q2_session_test.cpp
#include "shooters_edge/q2/client/q2_session.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "shooters_edge/q2/server/q2_wire.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

void add_q2_session_cvars(con::Cvars& v, Session& s) {
  // Its camera behind you nearer than ours (`cam_dist`), and its spelling of it.
  v.bind({.name = "cam_dist",
          .fallback = "60",
          .flags = con::kArchive,
          .help = "How far behind the player the camera sits when he is seen from behind, in "
                  "units.",
          .min = 0,
          .max = 1000,
          .values = "60: the default; 0..1000: that many units, nearer where a wall is in the way",
          .overlap = con::Overlap::same},
         &s.third_range);
  v.add_synonym("cl_thirdperson_range", "cam_dist");
  v.bind({.name = "timescale",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "How fast a game you host runs.",
          .min = 0,
          .max = 1000,
          .values = "1: as it should (the default); 0..1000: that many times as fast, only while "
                    "the server allows cheats",
          .related = "host_framerate"},
         &s.timescale);
  // fixedtime: every game's host_framerate in milliseconds, a cheat under this name (THE CLOCK).
  v.add_scaled_synonym("fixedtime", "host_framerate", 1000, true);
  v.bind({.name = "cl_autopause",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether a game you play alone waits while the console or a menu is up.",
          .kind = con::CvarKind::boolean,
          .values = "1: it waits (the default); 0: it runs on",
          .related = "pausable"},
         &s.autopause);
  v.bind({.name = "in_enable",
          .fallback = "1",
          .help = "Whether the mouse turns your view; the keys work either way.",
          .kind = con::CvarKind::boolean,
          .values = "1: it does (the default); 0: the mouse is left alone",
          .related = "sensitivity"},
         &s.mouse);
  v.bind(
      {.name = "ogg_remap_tracks",
       .fallback = "1",
       .flags = con::kArchive,
       .help = "Whether a mission pack's music tracks are found by the digital release's numbers.",
       .kind = con::CvarKind::boolean,
       .values = "1: by the digital release's numbers (the default); 0: by the disc's",
       .related = "ogg_enable"},
      &s.remap_tracks);
  v.add(
      {.name = "cl_nodelta",
       .fallback = "0",
       .help = "Whether the server sends every frame whole, never as changes (read when you join).",
       .kind = con::CvarKind::boolean,
       .values = "0: changes (the default); 1: whole frames",
       .related = "cl_shownet"});
  // The later protocols (q2/net/q2_proto_in.hpp), read at each `connect`.
  v.add({.name = "cl_protocol",
         .fallback = "0",
         .help = "Which protocol joining a server speaks.",
         .kind = con::CvarKind::integer,
         .values = "0: the newest the server offers (the default); 36, 35: that one, or the next "
                   "one down the server offers; 34: the original",
         .related = "net_chantype net_maxmsglen"});
  v.add({.name = "net_maxmsglen",
         .fallback = "1390",
         .flags = con::kArchive,
         .help = "The largest packet a server speaking a later protocol may send you, in bytes.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 4086,
         .values = "512..4086: that many bytes (1390 the default); 0: the most, 4086",
         .related = "cl_protocol"});
  v.add({.name = "net_chantype",
         .fallback = "1",
         .help = "Which packet format joining a server on protocol 36 asks for.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 1,
         .values = "1: the newer, which splits a big message over packets (the default); 0: the "
                   "original",
         .related = "cl_protocol"});
  v.add({.name = "cl_batchcmds",
         .fallback = "1",
         .help = "Whether moves on protocol 36 go several to a packet.",
         .kind = con::CvarKind::boolean,
         .values = "1: they do (the default); 0: one packet a move, as the original",
         .related = "cl_packetdup cl_instantpacket"});
  v.add({.name = "cl_packetdup",
         .fallback = "1",
         .help =
             "How many earlier packets' moves each packet on protocol 36 carries again, against "
             "losses.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 3,
         .values = "0..3: that many (1 the default)",
         .related = "cl_batchcmds"});
  // The packets a second, our `cl_c2spps` (q1/net/qw_remote.cpp), its `cl_maxpackets` the same
  // setting: 0 one a move, else at most that many; its 30 by default, and room for more.
  v.add({.name = "cl_c2spps",
         .fallback = "30",
         .flags = con::kArchive,
         .help = "How many packets a second you send a server; the moves between ride in the next "
                 "one.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 1000,
         .values = "0: one a move; 10..1000: at most that many (30 the default; under 10 taken as "
                   "10)",
         .overlap = con::Overlap::same,
         .related = "rate"});
  v.add_synonym("cl_maxpackets", "cl_c2spps");
  v.add({.name = "cl_instantpacket",
         .fallback = "1",
         .help = "Whether pressing attack or use on protocol 36 sends a packet at once, past "
                 "cl_maxpackets.",
         .kind = con::CvarKind::boolean,
         .values = "1: it does (the default); 0: it waits its turn",
         .related = "cl_batchcmds"});
  // What joining a server fetches (q2/net/q2_downloads.hpp), read at each `connect`.
  v.add({.name = "allow_download",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "Whether joining a server fetches the files you lack.",
         .kind = con::CvarKind::integer,
         .min = -1,
         .max = 1,
         .values = "1: it does (the default); 0: nothing fetched; -1: not even by download"});
  const struct {
    const char* name;
    const char* fallback;
    const char* help;
  } kinds[] = {
      {"allow_download_maps", "1", "Whether joining fetches a map you lack."},
      {"allow_download_players", "1", "Whether joining fetches the player models and skins."},
      {"allow_download_models", "1", "Whether joining fetches models and sprites."},
      {"allow_download_sounds", "1", "Whether joining fetches sounds."},
      {"allow_download_textures", "1", "Whether joining fetches wall textures and skies."},
      {"allow_download_pics", "1", "Whether joining fetches pictures."},
      {"allow_download_others", "0", "Whether joining fetches any other file."},
  };
  for (const auto& k : kinds)
    v.add({.name = k.name,
           .fallback = k.fallback,
           .flags = con::kArchive,
           .help = k.help,
           .kind = con::CvarKind::boolean,
           .values = k.fallback[0] == '1' ? "1: fetched (the default); 0: not"
                                          : "0: not fetched (the default); 1: fetched"});
  const char* helps[4] = {
      "Whether the game is running: always 1.", "Whether the game you play is paused.",
      "Whether this window runs a server.", "Whether the server this window runs is paused."};
  for (int k = 0; k < 4; ++k)
    v.add({.name = kSessionStateNames[k],
           .fallback = k == 0 ? "1" : "0",
           .flags = con::kReadOnly,
           .help = helps[k],
           .kind = con::CvarKind::boolean,
           .values = "0: no; 1: yes (set by the game alone)"});
  v.bind({.name = "cl_warn_on_fps_rounding",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether you are told when cl_maxfps is rounded to whole milliseconds.",
          .kind = con::CvarKind::boolean,
          .values = "1: told (the default); 0: not"},
         &s.warn_fps);
  s.state = -1;
  s.fps_seen = 0;
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {{"cl_running", "cl_paused"}};
  for (const auto& [word, related] : kRelated)
    if (auto* cvar = v.find(word)) cvar->related = related;
}

std::string q2_map_version(std::string_view stated, std::span<const uint8_t> file, bool server) {
  if (stated.empty() || file.empty()) return {};
  const int32_t ours = shooters_edge::server::q2_map_checksum(file);
  const std::string theirs(stated);
  if (static_cast<int32_t>(std::strtoll(theirs.c_str(), nullptr, 10)) == ours) return {};
  return std::string("Local map version differs from ") + (server ? "server: " : "demo: ") +
         std::to_string(ours) + " != " + theirs;
}

}  // namespace shooters_edge::client
