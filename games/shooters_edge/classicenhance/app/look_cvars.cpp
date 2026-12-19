// ge:summary Classic enhance's settings bound over the classic look's Picture
// ge:keywords classicenhance cvars settings switches r_enhance quality levels
// ge:skill classicenhance console
// ge:test tests/shooters_edge_classicenhance_look_cvars_test.cpp
#include "shooters_edge/classicenhance/app/look_cvars.hpp"

#include <string>

#include "shooters_edge/classic/enhance_switches.hpp"

namespace ge::classicenhance {

namespace look = ge::classic::look;

void add_look_cvars(ge::console::Console& con, look::Picture& picture) {
  auto& cv = con.cvars();
  ge::classic::bind_switches(cv, &picture.ce);
  look::bind_setting(
      cv,
      {.name = "r_enhance",
       .fallback = "1",
       .flags = ge::console::kArchive,
       .help =
           "Classic enhance as a whole: off, the game as its packs have it, whatever each switch "
           "switch says.",
       .kind = ge::console::CvarKind::boolean,
       .min = 0,
       .max = 1,
       .values = "0: none of it, every classic-enhance switch kept as set for when it is on "
                 "again; 1: each "
                 "classic-enhance switch as set (the default)",
       .related = "r_quality vid_classic"},
      &picture.enhance);
  look::bind_setting(
      cv,
      {.name = "r_virtual_textures",
       .fallback = "0",
       .flags = ge::console::kArchive,
       .help = "Stream the map's textures a page at a time, so the enhanced textures of a big map "
               "need only a small part of the graphics memory. Takes effect on the next map.",
       .kind = ge::console::CvarKind::boolean,
       .min = 0,
       .max = 1,
       .values = "0: every texture held whole (the default); 1: only the pages in view, sharpening "
                 "a moment after they come into sight",
       .related = "r_textures_upscale"},
      &picture.virtual_textures);
  // Each dear switch's level when it is on (Stops), beside its classic-enhance switch.
  const auto level = [&](const char* name, const char* help, const char* values,
                         std::string* field) {
    look::bind_setting(cv,
                       {.name = name,
                        .flags = ge::console::kArchive,
                        .help = help,
                        .kind = ge::console::CvarKind::text,
                        .values = values},
                       field);
  };
  level("r_shadows_live_quality", "The live lights' shadows with r_shadows_live on.",
        "low: the walls' alone, no figure's; medium: the figures' too, hard-edged; high: soft by "
        "each flame's size, from every light (the default)",
        &picture.shadows_quality);
  level("r_water_quality", "The water with r_water on.",
        "low: a still surface lit by the room, no reflection; medium: its chop and the room "
        "reflected off the screen; high: the room mirrored whole, the sun's caustics and shafts "
        "(the default)",
        &picture.water_quality);
  level("r_skies_quality", "How much of the sky is drawn when r_skies is on.",
        "low: our sky with its mean cloud, no cloud layer; medium: the cloud layer too; high: and "
        "the far land round the map seen from high up (the default)",
        &picture.skies_quality);
}

}  // namespace ge::classicenhance
