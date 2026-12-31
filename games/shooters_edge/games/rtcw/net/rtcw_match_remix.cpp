// The other classic games' maps on a match's server (rtcw_match_remix.hpp).
//
// ge:summary Return to Castle Wolfenstein's match server: the other games' installs and maps read
// ge:keywords rtcw remix cr_enabled cr_expansions fs_basedir other-game-map install
// ge:skill net classic variables
// ge:test tests/rtcw_match_dedicated_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_match_remix.hpp"

#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/remix/remix.hpp"

namespace shooters_edge::net {

namespace con = ge::console;

void rtcw_other_maps_bind(con::Cvars& cvars, RtcwOtherMaps& to) {
  cvars.bind(
      {.name = "cr_enabled",
       .fallback = "0",
       .flags = con::kServer,
       .help = "Whether the server plays Quake's, Quake II's and Quake III Arena's maps too: "
               "one asked for that this game does not have is read out of theirs, its items "
               "made this game's, and two sides fight on it for kills.",
       .kind = con::CvarKind::boolean,
       .values = "0: this game's maps alone (the default); 1: the other games' too",
       .related = "fs_basedir_q1 fs_basedir_q2 fs_basedir_q3 cr_expansions"},
      &to.on);
  cvars.bind(
      {.name = "cr_expansions",
       .fallback = "1",
       .flags = con::kServer,
       .help = "Whether the other games' mission packs' maps are played too while cr_enabled "
               "is on.",
       .kind = con::CvarKind::boolean,
       .values = "1: played (the default); 0: their base games' maps alone",
       .related = "cr_enabled"},
      &to.expansions);
  constexpr std::array<const char*, RtcwOtherMaps::kGames.size()> kNames = {"Quake", "Quake II",
                                                                            "Quake III Arena"};
  for (size_t i = 0; i < kNames.size(); ++i)
    cvars.bind({.name = client::basedir_setting(RtcwOtherMaps::kGames[i]),
                .fallback = "",
                .flags = con::kServer,
                .help = std::string("The folder ") + kNames[i] +
                        " is installed in, whose maps are read while cr_enabled is on.",
                .kind = con::CvarKind::text,
                .values = "\"\": none (the default); FOLDER: that install",
                .related = "cr_enabled"},
               &to.installs[i]);
}

bool rtcw_other_map(const RtcwOtherMaps& from, const std::string& name,
                    std::vector<uint8_t>& bytes) {
  if (!from.on || name.empty() || name.find_first_of("/\\.") != std::string::npos) return false;
  std::vector<client::KnownGame> others;
  for (size_t i = 0; i < from.installs.size(); ++i)
    if (!from.installs[i].empty())
      others.push_back({std::string(RtcwOtherMaps::kGames[i]),
                        client::resolve_basedir(from.installs[i], ""), client::Edition::full});
  return client::find_other_map(others, from.expansions, name, bytes);
}

}  // namespace shooters_edge::net
