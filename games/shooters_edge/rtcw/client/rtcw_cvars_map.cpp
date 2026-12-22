// Return to Castle Wolfenstein's map light settings: rtcw_cvars_map.hpp.
//
// ge:summary Return to Castle Wolfenstein's map light settings registered and bound
// ge:keywords rtcw add_rtcw_map_cvars r_overbrightbits r_mapoverbrightbits r_ignorehwgamma
// ge:keywords r_gamma
// ge:skill console render
// ge:test tests/rtcw_cvars_map_test.cpp
#include "shooters_edge/rtcw/client/rtcw_cvars_map.hpp"

#include "console/cvar.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

void add_rtcw_map_cvars(con::Cvars& v, ge::classic::Q3FxSwitches& on) {
  on = {};
  v.bind({.name = "r_mapOverBrightBits",
          .fallback = "2",
          .flags = con::kArchive,
          .help = "How many times the map's light is doubled, from the next map on.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 4,
          .values = "0..4: that many doublings (2 the default)",
          .related = "r_overBrightBits r_ignorehwgamma"},
         &on.map_bright_bits);
  v.add({.name = "r_overBrightBits",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "How many of the map light's doublings the display makes, from the next map on.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 2,
         .values = "0..2: that many (1 the default); none while r_ignorehwgamma is 1",
         .related = "r_ignorehwgamma r_mapOverBrightBits"});
  v.add({.name = "r_ignorehwgamma",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "Leaves the display's own brightness alone, from the next map on.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 1,
         .values = "1: left alone, the picture drawn at its full light (the default); 0: the "
                   "display brightens the picture by r_overBrightBits",
         .related = "r_overBrightBits"});
  // The display's share of the light: none while its ramp is left alone.
  const auto share = [&v, &on](const con::Cvar&) {
    const con::Cvar* bits = v.find("r_overBrightBits");
    const con::Cvar* alone = v.find("r_ignorehwgamma");
    if (bits == nullptr || alone == nullptr) return;
    on.bright_bits = alone->number != 0 ? 0 : int32_t(bits->number);
  };
  v.on_change("r_overBrightBits", share);
  v.on_change("r_ignorehwgamma", share);
  if (const con::Cvar* bits = v.find("r_overBrightBits")) share(*bits);

  v.bind({.name = "r_gamma",
          .fallback = "1.3",
          .flags = con::kArchive,
          .help = "How bright the materials' pictures are made, from the next map on.",
          .min = 0.5,
          .max = 3,
          .values = "0.5..3: 1 as painted, more is brighter (1.3 the default); the classic look's",
          .related = "r_overBrightBits"},
         &on.picture_gamma);
  v.bind({.name = "r_ambientScale",
          .fallback = "0.5",
          .flags = con::kCheat,
          .help = "How strong the light from all round is on what moves.",
          .min = 0,
          .max = 10,
          .values = "0..10: times the map's own (0.5 the default)",
          .related = "r_directedScale"},
         &on.ambient_scale);
  v.bind({.name = "r_directedScale",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "How strong the light from one side is on what moves.",
          .min = 0,
          .max = 10,
          .values = "0..10: times the map's own (1 the default)",
          .related = "r_ambientScale"},
         &on.directed_scale);
}

}  // namespace shooters_edge::client
