// Team Arena's own settings of the rules (q3_obelisks.cpp reads them): Overload's obelisks and
// Harvester's cubes, the proximity mines' wait (q3_team_arena_arms.cpp) and the teams' names the
// figures are dressed by, each bound by the name the pack's configs set it by. And which folder is
// the pack's (`q3_team_arena_folder`): there our rules play Team Arena's game unless the server
// asks for the pack's own module.
//
// ge:summary Team Arena's rules settings: obelisk health, regrowth, respawn, cube time, mine wait
// ge:keywords q3 team-arena settings cvars g_obeliskhealth g_obeliskregenperiod
// ge:keywords g_obeliskregenamount g_obeliskrespawndelay g_cubetimeout g_proxminetimeout
// ge:keywords overload harvester q3_team_arena_folder sv_packrules mission-pack-rules
// ge:keywords g_redteam g_blueteam team-name
// ge:skill shooter classic console
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <filesystem>
#include <string>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"

namespace shooters_edge::server {

namespace con = ge::console;

bool q3_team_arena_folder(std::string_view folder) {
  std::string path(folder);
  while (!path.empty() && (path.back() == '/' || path.back() == '\\')) path.pop_back();
  if (path.empty()) return false;
  const std::string leaf = std::filesystem::path(path).filename().string();
  const ge::classic::content::Profile* q3 = ge::classic::content::find_profile("q3");
  return q3 != nullptr && ge::classic::content::find_pack(*q3, leaf) != nullptr;
}

void q3_bind_team_arena_settings(con::Cvars& c, Q3Settings& set) {
  c.bind({.name = "g_obeliskhealth",
          .fallback = "2500",
          .flags = con::kServer,
          .help = "Team Arena's Overload: the health each side's obelisk stands with.",
          .values = "2500 by default",
          .related = "g_obeliskregenperiod g_obeliskregenamount g_obeliskrespawndelay"},
         &set.obelisk_health);
  c.bind({.name = "g_obeliskregenperiod",
          .fallback = "1",
          .flags = con::kServer,
          .help = "Team Arena's Overload: the seconds between an obelisk's regrowths.",
          .values = "1 by default",
          .related = "g_obeliskregenamount g_obeliskhealth"},
         &set.obelisk_regen_period);
  c.bind({.name = "g_obeliskregenamount",
          .fallback = "15",
          .flags = con::kServer,
          .help = "Team Arena's Overload: the health an obelisk grows back each time.",
          .values = "15 by default",
          .related = "g_obeliskregenperiod g_obeliskhealth"},
         &set.obelisk_regen_amount);
  c.bind({.name = "g_obeliskrespawndelay",
          .fallback = "10",
          .flags = con::kServer | con::kServerInfo,
          .help = "Team Arena's Overload: the seconds a destroyed obelisk stays down.",
          .values = "10 by default",
          .related = "g_obeliskhealth"},
         &set.obelisk_respawn_delay);
  c.bind({.name = "g_cubetimeout",
          .fallback = "30",
          .flags = con::kServer,
          .help = "Team Arena's Harvester: the seconds a cube lies before it fades.",
          .values = "30 by default",
          .related = "g_gametype"},
         &set.cube_timeout);
  c.bind({.name = "g_proxminetimeout",
          .fallback = "20000",
          .flags = con::kServer,
          .help = "Team Arena's proximity mines: the milliseconds an armed mine waits for someone "
                  "before it goes off by itself.",
          .values = "20000 by default",
          .related = "g_gametype"},
         &set.prox_mine_timeout);
  c.bind({.name = "g_redteam",
          .fallback = "Stroggs",
          .flags = con::kServer | con::kServerInfo,
          .help = "Team Arena: the red side's team, whose skins its players wear.",
          .values = "a team's name: Stroggs by default; Pagans, Intruders, Crusaders",
          .related = "g_blueteam"},
         &set.red_team);
  c.bind({.name = "g_blueteam",
          .fallback = "Pagans",
          .flags = con::kServer | con::kServerInfo,
          .help = "Team Arena: the blue side's team, whose skins its players wear.",
          .values = "a team's name: Pagans by default; Stroggs, Intruders, Crusaders",
          .related = "g_redteam"},
         &set.blue_team);
}

}  // namespace shooters_edge::server
