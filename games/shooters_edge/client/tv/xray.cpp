// The watchers' through-walls settings: their cvars and what they read as.
//
// ge:summary demo_xray's cvars and the look read from them
// ge:keywords demo_xray demo_xray_color demo_xray_range xray_read bind_xray_cvars
// ge:skill render shooter
// ge:test tests/shooters_edge_xray_test.cpp
#include "shooters_edge/client/tv/xray.hpp"

#include <algorithm>
#include <sstream>

#include "bsp/map.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"

namespace shooters_edge::client {

namespace gc = ge::console;

void bind_xray_cvars(gc::Console& console, XraySettings& s) {
  gc::CvarLayer classic(console.cvars(), kLayerClassic);
  console.cvars().bind({.name = "demo_xray",
                        .fallback = "0",
                        .flags = gc::kArchive,
                        .help = "Players hidden behind walls shown while you watch a demo, TV or "
                                "a match as a spectator; never while you play.",
                        .kind = gc::CvarKind::integer,
                        .min = 0,
                        .max = 3,
                        .values = "0: not shown (the default); 1: outlined; 2: as wireframes; 3: "
                                  "both",
                        .related = "demo_xray_color demo_xray_range"},
                       &s.mode);
  console.cvars().bind({.name = "demo_xray_color",
                        .fallback = "255 255 255",
                        .flags = gc::kArchive,
                        .help = "The colour of the players shown through walls (demo_xray).",
                        .kind = gc::CvarKind::text,
                        .values = "red, green and blue, each 0 to 255 (one number: a grey); white "
                                  "by default",
                        .related = "demo_xray"},
                       &s.colour);
  console.cvars().bind({.name = "demo_xray_range",
                        .fallback = "2000",
                        .flags = gc::kArchive,
                        .help = "How far away players are still shown through walls (demo_xray).",
                        .kind = gc::CvarKind::number,
                        .min = 0,
                        .max = 100000,
                        .values = "map units (2000 the default); 0: every player, however far",
                        .related = "demo_xray"},
                       &s.range);
}

XrayRead xray_read(const XraySettings& s) {
  XrayRead look;
  look.mode = uint32_t(std::clamp(s.mode, 0, 3));
  std::istringstream in(s.colour);
  double c[3] = {255, 255, 255};
  int n = 0;
  while (n < 3 && in >> c[n]) ++n;
  if (n == 1) c[1] = c[2] = c[0];
  if (n == 2) n = 0;  // half a colour: white
  for (int k = 0; k < 3; ++k)
    look.colour[k] = float(std::clamp(n == 0 ? 255.0 : c[k], 0.0, 255.0) / 255);
  look.colour[3] = 1;
  look.range_m = std::max(s.range, 0.0) * ge::bsp::kUnitM;
  return look;
}

}  // namespace shooters_edge::client
