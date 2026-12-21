// Return to Castle Wolfenstein's labs' files: the player's own packs mounted for one release. The
// campaign's search path is the content row's (pak0 and the sp_ packs); multiplayer's is pak0 and
// the mp_ packs, which the row's own search leaves out.
//
// ge:summary Return to Castle Wolfenstein labs' files: the packs of one release mounted
// ge:keywords rtcw lab packs mount single-player multiplayer mp_pak search-path
// ge:skill labs shooter
#pragma once

#include <string>

#include "shooters_edge/classic/content/files.hpp"

namespace shooters_edge::labs {

// The packs under `root` (the folder holding main/, or main/ itself) as `multiplayer`'s or the
// campaign's search path. False with the reason in `error`.
bool rtcw_lab_files(const std::string& root, bool multiplayer,
                    ge::classic::content::SearchPath& out, std::string& error);

}  // namespace shooters_edge::labs
