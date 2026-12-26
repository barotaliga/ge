// The settings a world is read with compared, and the wait until they stand still
// (reload_watch.hpp).
//
// ge:summary The settings a world is read with compared, and the wait until they stand still
// ge:keywords reload-watch world_reads_differ settle stale-world
// ge:skill render classicenhance
// ge:test tests/shooters_edge_reload_watch_test.cpp
#include "shooters_edge/client/reload_watch.hpp"

namespace shooters_edge::client {

namespace look = ge::classic::look;

bool world_reads_differ(const look::Picture& a, const look::Picture& b, bool by_materials) {
  return a.ce.textures != b.ce.textures || a.ce.models != b.ce.models ||
         // The classic look's skins, sprites and wall mips are read as the 3D card held them.
         (look::look_of(b) == look::Look::classic &&
          look::read_for_gl(a) != look::read_for_gl(b)) ||
         a.ce.rebake != b.ce.rebake || a.load_lit != b.load_lit || a.ce.bloom != b.ce.bloom ||
         // The lights sorted by their sources as the map is read (r_light_sources and accents).
         a.light_sources != b.light_sources || a.light_accents != b.light_accents ||
         ((b.light_sources > 0 || b.light_accents > 0) &&
          (look::look_of(a) == look::Look::classic) != (look::look_of(b) == look::Look::classic)) ||
         // Lamps are hung, and the lights without one softened, as the map is read (r_lamps); both
         // are the living light's.
         a.lamps != b.lamps || a.living != b.living || a.bloom != b.bloom ||
         a.far_land != b.far_land || a.player_model != b.player_model ||
         a.own_things != b.own_things ||
         // A 46 map's light is made grey as its materials are read (r_colored_lights).
         (by_materials && look::lights_coloured(a, ge::brush::Family::v46) !=
                              look::lights_coloured(b, ge::brush::Family::v46)) ||
         // Its lamps' colours are read with its materials (r_living).
         (by_materials && a.living != b.living) ||
         // The rebaked light is read only for a world without the living light.
         (b.ce.rebake && look::look_of(b) != look::Look::classic && a.living != b.living) ||
         // A 46 map's flames are paced when its materials are read (r_fire_speed).
         (by_materials && a.q3fx.flame_pace != b.q3fx.flame_pace) ||
         // And its teleporters' fields marked as the map is read (r_teleports).
         (by_materials && a.ce.teleports != b.ce.teleports) ||
         // And its fire faces swapped for fires as the map is read (r_flames).
         (by_materials && a.ce.flames != b.ce.flames) ||
         // A 46 map is read for one look: the other look asks for it again.
         (by_materials &&
          (look::look_of(a) == look::Look::classic) != (look::look_of(b) == look::Look::classic));
}

bool ReloadWatch::due(const look::Picture& made, const look::Picture& now, bool by_materials,
                      bool typing, double t) {
  if (!world_reads_differ(made, now, by_materials)) {
    seen_.reset();
    return false;
  }
  if (!seen_ || world_reads_differ(*seen_, now, by_materials)) {
    seen_ = now;
    since_ = t;
    asked_ = false;
  }
  if (typing) since_ = t;
  if (asked_ || t - since_ < kReloadSettle) return false;
  return asked_ = true;
}

}  // namespace shooters_edge::client
