// Quake II's row of client/hud/page_files.hpp: a model is the folder it sits in with its skins, a
// player's look the folder of his model, and the status bar's icons are pictures the recording
// lists.
//
// ge:summary The files any picture of Quake II reads and how its recordings name theirs
// ge:keywords page_files q2 pics looks model-folder basics status-bar-pictures
// ge:skill shooter net
// ge:test tests/shooters_edge_demo_content_test.cpp
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::string_view kBasics[] = {
    "pics/colormap.pcx",
    "particles/",
    // The status bar's numbers and its letters; its icons are the recording's own list's.
    "pics/conchars.pcx",
    "pics/field_3.pcx",
    "pics/num_minus.pcx",
    "pics/anum_minus.pcx",
    "pics/num_0.pcx",
    "pics/num_1.pcx",
    "pics/num_2.pcx",
    "pics/num_3.pcx",
    "pics/num_4.pcx",
    "pics/num_5.pcx",
    "pics/num_6.pcx",
    "pics/num_7.pcx",
    "pics/num_8.pcx",
    "pics/num_9.pcx",
    "pics/anum_0.pcx",
    "pics/anum_1.pcx",
    "pics/anum_2.pcx",
    "pics/anum_3.pcx",
    "pics/anum_4.pcx",
    "pics/anum_5.pcx",
    "pics/anum_6.pcx",
    "pics/anum_7.pcx",
    "pics/anum_8.pcx",
    "pics/anum_9.pcx",
    // The scoreboard's marks behind the viewer's own row and the one who killed him.
    "pics/tag1.pcx",
    "pics/tag2.pcx",
    // What the client starts by itself: hits, blasts, falls and steps (q2_temp_fx.hpp and the
    // frames' own events), and the voice heard for a figure with none of its own.
    "sound/items/respawn1.wav",
    "sound/misc/bigtele.wav",
    "sound/misc/fhit3.wav",
    "sound/misc/tele1.wav",
    "sound/player/land1.wav",
    "sound/player/male/",
    "sound/player/step1.wav",
    "sound/player/step2.wav",
    "sound/player/step3.wav",
    "sound/player/step4.wav",
    "sound/player/steps/",
    "sound/weapons/disrupthit.wav",
    "sound/weapons/grenlf1a.wav",
    "sound/weapons/grenlx1a.wav",
    "sound/weapons/hgrenb1a.wav",
    "sound/weapons/lashit.wav",
    "sound/weapons/marker.wav",
    "sound/weapons/railgf1a.wav",
    "sound/weapons/rocklx1a.wav",
    "sound/weapons/tesla.wav",
    "sound/weapons/xpld_wat.wav",
    "sound/world/land.wav",
    "sound/world/ric1.wav",
    "sound/world/ric2.wav",
    "sound/world/ric3.wav",
    "sound/world/spark5.wav",
    "sound/world/spark6.wav",
    "sound/world/spark7.wav",
};

constexpr std::string_view kFigures[] = {"players/"};
constexpr std::string_view kHeard[] = {"sound/ctf/", "sound/items/", "sound/misc/", "sound/player/",
                                       "sound/weapons/"};

// Its campaign's monsters and their voices, half of what it holds, are in no match.
constexpr std::string_view kMatch[] = {
    "models/items/", "models/weapons/", "models/objects/", "sprites/",
    "pics/",         "sound/items/",    "sound/weapons/",  "sound/misc/",
    "sound/player/", "sound/doors/",    "sound/plats/",    "sound/switches/",
};

void recorded(const DemoState& s, std::vector<std::string>& out) {
  for (const std::string& img : s.images)
    if (!img.empty()) out.push_back("pics/" + img + ".pcx");
  for (const std::string& look : s.looks) {  // his model, its skins and his own sounds (`*name`)
    const size_t slash = look.find('/');
    if (slash != std::string::npos && slash > 0)
      out.push_back("players/" + look.substr(0, slash + 1));
  }
}

}  // namespace

const PageFiles kQ2PageFiles{.basics = kBasics,
                             .model_folders = true,
                             .recorded = recorded,
                             .figures = kFigures,
                             .heard = kHeard,
                             .match = kMatch};

}  // namespace shooters_edge::client
