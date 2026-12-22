// Return to Castle Wolfenstein's labs' files: the player's own packs mounted for one release. The
// campaign's search path is the content row's (pak0 and the sp_ packs); multiplayer's is pak0 and
// the mp_ packs, which the row's own search leaves out.
//
// ge:summary Return to Castle Wolfenstein labs' files: the packs of one release mounted
// ge:keywords rtcw lab packs mount single-player multiplayer mp_pak search-path
// ge:skill labs shooter
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::labs {

// The packs under `root` (the folder holding main/, or main/ itself) as `multiplayer`'s or the
// campaign's search path. False with the reason in `error`.
bool rtcw_lab_files(const std::string& root, bool multiplayer,
                    ge::classic::content::SearchPath& out, std::string& error);

// The files the campaign's map `name` is played by, into its rules' settings: its scripts, its bot
// maps with their route caches, and `files` (which must outlive the rules) for the figures.
void rtcw_lab_campaign(const ge::classic::content::SearchPath& files, const std::string& name,
                       server::RtcwRulesSettings& rules);

// The files a match of `game_type` on the map `name` is played by: the map's script, and `files`
// (which must outlive the rules) for the figures.
void rtcw_lab_match(const ge::classic::content::SearchPath& files, const std::string& name,
                    int32_t game_type, server::RtcwRulesSettings& rules);

// The names in a comma list.
std::vector<std::string> rtcw_lab_names(const std::string& list);

}  // namespace shooters_edge::labs
