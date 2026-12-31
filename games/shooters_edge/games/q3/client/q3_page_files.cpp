// Quake III Arena's row of client/hud/page_files.hpp. Its scripts say which pictures a name is
// drawn with, so they all go along, and so do the folders the game itself draws from in any match:
// the items, the weapons in the world and in hand, their hits, marks and flashes, the status bar's
// figures and icons, the medals. A map's own pictures are named by the map through those scripts
// (`content_needs`). A figure is a folder of parts and skins under `models/players/`, its head
// maybe another's or one of the shared heads, with its voice under `sound/player/`.
//
// ge:summary The files any picture of Quake III Arena reads and how its recordings name figures
// ge:keywords page_files q3 scripts figures icons sprites basics content-pack
// ge:skill shooter net
// ge:test tests/shooters_edge_demo_content_test.cpp
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::string_view kBasics[] = {
    "scripts/",
    "gfx/",
    "icons/",
    "menu/medals/",
    "menu/tab/",
    "sprites/",
    "textures/effects/",
    "models/ammo/",
    "models/flags/",
    "models/gibs/",
    "models/misc/",
    "models/powerups/",
    "models/weaphits/",
    "models/weapons2/",
    "sound/feedback/",
    "sound/items/",
    "sound/misc/",
    "sound/player/footsteps/",
    "sound/player/fry.wav",
    "sound/player/gibimp1.wav",
    "sound/player/gibimp2.wav",
    "sound/player/gibimp3.wav",
    "sound/player/gibsplt1.wav",
    "sound/player/gurp1.wav",
    "sound/player/gurp2.wav",
    "sound/player/land1.wav",
    "sound/player/talk.wav",
    "sound/player/watr_in.wav",
    "sound/player/watr_out.wav",
    "sound/player/watr_un.wav",
    "sound/weapons/",
    "sound/world/jumppad.wav",
    "sound/world/telein.wav",
    "sound/world/teleout.wav",
    // The figure drawn for one the files lack, and its voice.
    "models/players/sarge/",
    "sound/player/sarge/",
};

// Their voices are left out: they are half as large again, and one is heard for any (above).
constexpr std::string_view kFigures[] = {"models/players/"};

void figure(std::string_view name, std::vector<std::string>& out) {
  if (name.empty()) return;
  if (name[0] == '*') name.remove_prefix(1);  // one of the shared heads
  const std::string n(name);
  for (const char* under :
       {"models/players/", "models/players/characters/", "models/players/heads/", "sound/player/"})
    out.push_back(under + n + "/");
}

void recorded(const DemoState& s, std::vector<std::string>& out) {
  for (const std::string& key : s.figure_keys) {
    if (key.empty()) continue;
    const ge::classic::content::Q3FigureAsk ask = ge::classic::content::q3_figure_ask_of(key);
    figure(ask.model, out);
    figure(ask.head_model, out);
  }
}

}  // namespace

const PageFiles kQ3PageFiles{
    .basics = kBasics, .model_folders = true, .recorded = recorded, .figures = kFigures};

}  // namespace shooters_edge::client
