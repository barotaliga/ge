// Return to Castle Wolfenstein's row of client/hud/page_files.hpp. The words of the packs go along
// whole and are small: the scripts say which pictures a name is drawn with, the lists of sounds and
// of calls which recording a word is heard as, the menus how the status bar is laid out. So do the
// folders any match draws from: the guns lying about and in hand, what they throw and leave, the
// items, the pieces a body or a crate comes apart in, the marks, the icons.
//
// A match and the campaign draw their own bars and hands, so the rest waits for the recording: a
// match's gear, calls, flags and portraits, or the campaign's few pictures. A character is a folder
// under `models/players/`, his voice one under `sound/player/`; the one the game falls back on goes
// along, for a look the packs lack. The campaign's spoken lines are named by its lists of sounds
// and by nothing the recording lists: a level's own lie in a folder of its name, the soldiers'
// talk in one they share, so both go with the level.
//
// What a match starts once it is under way (a gun on its stand, a door, a wall coming down, a
// chair pushed over) is in `heard`: a page watches or plays it before a word of the server's.
//
// ge:summary The files any picture of Return to Castle Wolfenstein reads, and its
// ge:summary characters' folders
// ge:keywords page_files rtcw rtcw_page_files basics content-pack characters portraits voice-list
// ge:skill shooter net
// ge:test tests/rtcw_page_files_test.cpp
#include <algorithm>
#include <array>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_files.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

constexpr std::string_view kAlways[] = {
    // Words.
    "scripts/",
    "sound/scripts/",
    "text/",
    "fonts/",
    // Pictures.
    "gfx/2d/",
    "gfx/damage/",
    "gfx/misc/",
    "icons/",
    "sprites/",
    // Things.
    "models/ammo/",
    "models/gibs/",
    "models/mapobjects/debris/",
    "models/powerups/",
    "models/shards/",
    "models/weaphits/",
    "models/weapons2/",
    // What those things' skins and fires borrow from elsewhere in the packs.
    "models/furniture/chair/wood1.jpg",  // the splinters of anything made of wood
    "models/mapobjects/book/",
    "models/mapobjects/clipboard/",
    "models/mapobjects/furniture/",
    "models/mapobjects/goblet/gob1.tga",
    "models/mapobjects/test3/c_water2.jpg",
    "models/mapobjects/torture/glass.tga",
    "models/mapobjects/vehicles/gunflare.mdc",
    "models/mapobjects/vehicles/layout.jpg",
    "models/mapobjects/vehicles/m109_prop.mdc",
    "models/mapobjects/vehicles/plane_flare.tga",
    "models/mapobjects/vehicles/propeller1.tga",
    "models/mapobjects/vehicles/sherman_s.tga",
    "models/mapobjects/weapons/mg42b.jpg",
    "models/players/officerss/o_body3.jpg",
    "textures/alpha/barb_wire.tga",
    "textures/effects/chrome4.jpg",
    "textures/metal_misc/shiny_metal_small.jpg",
    "textures/props/gold_m01.tga",
    "textures/props/letter.jpg",
    "textures/town_wall/town_c38a.jpg",
    // Sounds.
    "sound/items/",
    "sound/misc/",
    "sound/pickup/",
    "sound/player/footsteps/",
    "sound/player/gibimp1.wav",
    "sound/player/gibimp2.wav",
    "sound/player/gibimp3.wav",
    "sound/player/gibsplt1.wav",
    "sound/player/land1.wav",
    "sound/player/talk.wav",
    "sound/player/watr_in.wav",
    "sound/player/watr_out.wav",
    "sound/player/watr_un.wav",
    "sound/weapons/",
    "sound/working/",
    // Things breaking, a shock and a fire.
    "sound/world/block.wav",
    "sound/world/boardbreak.wav",
    "sound/world/brick.wav",
    "sound/world/brick2.wav",
    "sound/world/ceramicbreak.wav",
    "sound/world/debris_hit.wav",
    "sound/world/electrocute.wav",
    "sound/world/electzap1.wav",
    "sound/world/electzap2.wav",
    "sound/world/electzap3.wav",
    "sound/world/firecrack1.wav",
};

constexpr std::string_view kMatch[] = {
    "models/multiplayer/",
    "sound/multiplayer/",
    "ui_mp/hud.menu",
    "ui_mp/hud.txt",
    "ui_mp/menudef.h",
    "ui_mp/assets/ger_flag.tga",
    "ui_mp/assets/gradientbar2.tga",
    "ui_mp/assets/hudsprint.tga",
    "ui_mp/assets/hudtrim.tga",
    "ui_mp/assets/mp_line_strip.tga",
    "ui_mp/assets/mp_score_objectives.tga",
    "ui_mp/assets/mp_score_team.tga",
    "ui_mp/assets/portraits/",
    "ui_mp/assets/usa_flag.tga",
};

// Whoever may join a match: a man of either side, and the voice of one without his own.
constexpr std::string_view kFighters[] = {
    "models/players/multi/",
    "models/players/multi_axis/",
    "sound/player/bj2/",
};

// What a match's map stands about without naming its file: a gun on its stand, a barrel, a chair.
// A recording lists each one its server took up; a live match's page is made before a word of the
// server's is read.
constexpr std::string_view kPlaced[] = {
    "models/furniture/barrel/",
    "models/furniture/chair/",
    "models/mapobjects/weapons/",
};

// What the same match may sound of in its course: its calls and blasts, a door that says only
// which kind it is, a wall that says only what it is made of, a chair pushed about. The big gates
// of mp_assault and mp_base are heard by their maps' scripts, which no page reads.
constexpr std::string_view kHeard[] = {
    "sound/movers/",
    "sound/multiplayer/",
    "sound/player/gurp1.wav",
    "sound/player/gurp2.wav",
    "sound/props/chair/",
    "sound/props/throw/",
    "sound/scenaric/assault/big_gate1.wav",
    "sound/scenaric/assault/big_gate2.wav",
    "sound/scenaric/assault/big_gate3.wav",
    "sound/world/brickfall.wav",
    "sound/world/chaircreak.wav",
    "sound/world/electro.wav",
    "sound/world/glassbreak.wav",
    "sound/world/hurt_me.wav",
    "sound/world/metal_chair_break.wav",
    "sound/world/metalbreak.wav",
    "sound/world/stonefall.wav",
};

// A live match's page has no recording to say what kind it is: only a match is broadcast. A visitor
// who plays from his own folder names a map's files by the same row.
constexpr auto kAnyMatch = [] {
  std::array<std::string_view, std::size(kMatch) + std::size(kPlaced)> all{};
  std::ranges::copy(kPlaced, std::ranges::copy(kMatch, all.begin()).out);
  return all;
}();

constexpr std::string_view kCampaign[] = {
    "ui/assets/gradientbar2.tga",
    "ui/hud.menu",
    "ui/hud.txt",
    "ui/menudef.h",
    // The spirits that fly at him, and the searchlights.
    "models/mapobjects/light/",
    "models/mapobjects/skull/",
    "models/players/bj/",
    "models/players/beast/ghost.mdc",
    "models/players/beast/ghost.tga",
    "sound/beast/tortured_souls_loop.wav",
    "sound/zombie/attack/",
};

void character(std::string_view model, std::vector<std::string>& out) {
  for (const std::string_view under : {"models/players/", "sound/player/"})
    out.push_back(std::string(under).append(model).append("/"));
}

// The lines spoken in a campaign's level: its own folder, a cutscene's under its number, and what
// the soldiers of any level say.
void spoken(std::string_view map, std::vector<std::string>& out) {
  if (map.empty()) return;
  constexpr std::string_view kScene = "cutscene";
  std::string folder = "sound/scenaric/";
  if (map.starts_with(kScene))
    folder.append("cs").append(map.substr(kScene.size()));
  else
    folder.append(map);
  out.push_back(folder + "/");
  out.emplace_back("sound/scenaric/general/");
}

void recorded(const DemoState& s, std::vector<std::string>& out) {
  const bool match = s.figure_keys[0] == "multi";
  if (match) {
    out.insert(out.end(), std::begin(kMatch), std::end(kMatch));
  } else {
    out.insert(out.end(), std::begin(kCampaign), std::end(kCampaign));
    spoken(s.map, out);
  }
  character(gc::rtcw_default_model(match ? gc::RtcwRelease::kMulti : gc::RtcwRelease::kSingle),
            out);
  character("bj2", out);  // whose voice a character without one speaks with
  // The first row names the program, each other one `<model>/<skin>/<head>`.
  for (size_t n = 1; n < s.figure_keys.size(); ++n)
    if (const std::string_view key = s.figure_keys[n]; !key.empty())
      character(key.substr(0, key.find('/')), out);
}

}  // namespace

const PageFiles kRtcwPageFiles{.basics = kAlways,
                               .model_folders = true,
                               .recorded = recorded,
                               .figures = kFighters,
                               .heard = kHeard,
                               .match = kAnyMatch};

}  // namespace shooters_edge::client
