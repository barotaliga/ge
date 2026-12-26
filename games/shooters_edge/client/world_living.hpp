// THE MAP'S LIVING LIGHT IN THE WINDOW (r_living, brush/app/bsp_living.hpp): the map's lamps found
// as the map's own game lit it, their light worked out on a thread of its own beside the load (the
// map drawn by its painted light until it is ready), then handed to the world's renderer. On a
// map's first visit a rough light comes first, in about a tenth of the time.
//
// ge:summary The window's living light: a map's lamps read, their light worked out beside the load
// ge:keywords r_living r_living_mood living-light start_living step_living world-draw lamps
// ge:skill brush shooter
// ge:test tests/shooters_edge_living_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <span>

#include "bake/dome.hpp"
#include "brush/app/bsp_draw.hpp"
#include "brush/living.hpp"
#include "brush/living_lamps.hpp"
#include "brush/pictures.hpp"
#include "gpu/device.hpp"
#include "shooters_edge/client/files.hpp"

namespace ge::classic::look {
enum class Look : uint8_t;
struct Picture;
}  // namespace ge::classic::look

namespace shooters_edge::client {

// How a map is lit by the living light.
struct LivingLook {
  double learn = 0;     // relight::Spec::learn: how far its lamps learn from its painted light
  double mood = 0;      // r_living_mood
  double bright = 1.2;  // r_living_bright: a version 29 map halfway to how it was first shown
  double dark = 0;      // r_living_dark
  // The share of that light a fog in the air gives back (render::FlatFog::tint): as bright as the
  // walls it hides look by it, so a lit hall's fog glows and a dark one's stays dark.
  double fog = 0.24;
  // How much light our sky gives as the map's lamp (Options::living_sky), before `bright`: about
  // 120 over it in the later families. A version 29 map's yards dim with its rooms.
  double sky = 60;
};

// The sky a map is lit by. `ours`: one of our skies is drawn over it, so the whole of it is one
// broad lamp; else the lamps that stand in for the map's own. `dome`: ours as the map's light is
// worked out under it, at the map's own hour whatever the server's; asked for as the work begins.
struct LivingSky {
  bool ours = false;
  std::function<ge::bake::SkyDome()> dome;
};

// What suits `map`, by its family and version, with the player's own settings in their place where
// they are set
// (`living_mood` and `living_dark` 0 or more, `living_bright` more than 0). A version 29 map's
// lights say how bright they are. The later families leave that to the map's compile, so their
// lamps learn it from the painted light; and those maps are painted with more light in the dark
// than lamps leave there, so the eye opens for it. A version 47 map's open ground is painted far
// darker than the rest of its family's: the same sky over it would leave a night as white as noon.
LivingLook living_look(const ge::brush::Map& map, const ge::classic::look::Picture& picture);
// The share of the light in the air each colour of a fog gives back there (render::FlatFog::tint),
// leaning to the hue of the `colour` its map gave it: a green mist stays green under white lamps.
void fog_tint(const LivingLook& look, const double colour[3], double tint[3]);
// The `colour` of a fog whose light is not worked out yet: what it would give back of the `light`
// round the eye (whites), never more than the colour its map gave it.
void waiting_fog(const double light[3], const double tint[3], double colour[3]);
// Whether `map` is lit so where the world is drawn in `look` (the picture's may have changed under
// it): only in the modern look and never under r_raytrace (rays keep the light they were made
// for); there as r_living says, and where the player never set
// it (-1), in every map but a version 47 one, whose light has not been held to it yet.
bool living_wanted(ge::classic::look::Look look, const ge::brush::Map& map,
                   const ge::classic::look::Picture& picture);
// The version of a map's file by its four letters and the number after them; 0 for the first
// family's, whose files start with the version itself.
int32_t bsp_version(std::span<const uint8_t> map_file);
// The same from a map's file before it is read (its head says which version it is).
bool living_wanted(ge::classic::look::Look look, std::span<const uint8_t> map_file,
                   const ge::classic::look::Picture& picture);

struct Living {
  Living() = default;
  Living(const Living&) = delete;  // `job` reads this one where it stands
  Living& operator=(const Living&) = delete;
  // The map goes away: the work is told to stop, and ends within a few hundredths of a second.
  ~Living() { stop = true; }

  std::atomic<bool> stop{false};  // read by `job` (relight::Spec::stop): stands before it too
  // A 46 map's (living_materials), a 38 map's (living_skies). Read by `job`, so it stands before
  // it: it goes after it.
  std::optional<ge::brush::MaterialLights> lights;
  // The light a map met for the first time shows until the whole one is there (LivingDraft): left
  // here by `job`, taken once by the window.
  std::mutex draft_lock;
  std::shared_ptr<const ge::brush::LivingLight> draft;
  std::future<std::shared_ptr<const ge::brush::LivingLight>> job;  // reads the scene until it ends
  double mood = -1;    // the r_living_mood the light (or the job) was asked for at; -1 none
  bool domed = false;  // and whether under a sky of ours (LivingSky::ours)
  // The whole light under the sky asked for, null until it is worked out, and the one under the
  // other sky (ours, or the map's own): a sky turned off and on again has its light back at once.
  // Both of `mood`.
  std::shared_ptr<const ge::brush::LivingLight> shown, other;
  bool unlit = false;  // no lamp the light can be made from, or no making it here: said once
  bool asked = false;  // this frame wants it, ready or not: its pipelines are made (kLooksLiving)
};

// What lights `scene`'s map: every lamp with its light style, the textures' mean colours, its sky,
// or `dome` in its place. None for a map whose light no lamp of ours makes.
std::optional<ge::brush::LivingInput> living_input(
    const ge::brush::app::Scene& scene, const ge::brush::MaterialLights* lights,
    const std::optional<ge::bake::SkyDome>& dome = {});
// What a 46 map's materials say of its light, their lamps' colours read from `files`' pictures.
ge::brush::MaterialLights living_materials(const ge::brush::Map& map,
                                           const ge::brush::MaterialBook& book,
                                           const SearchPath& files);
// The colours of a 38 map's skies: the means of their `pictures` (one a texture) through `palette`.
ge::brush::MaterialLights living_skies(const ge::brush::Map& map,
                                       std::span<const ge::brush::MapPicture> pictures,
                                       std::span<const uint8_t> palette);

// The work begun, when the map can be lit so. `scene` stands still until it is taken. Work that
// fails (no thread, no memory) leaves the map its painted light.
void start_living(Living& living, const ge::brush::app::Scene& scene, const LivingLook& look,
                  const LivingSky& sky = {});
// A frame's part: the work begun when `options.living` asks for it and it was not (or for another
// mood, or with our sky now drawn or no longer), the light handed to `bsp` once it is ready (the
// rough one before it), and the old light's passes taken off `options` while it lights the map,
// which `look` says how brightly to show. Until it does `options.living` is put off, so the walls
// and the figures alike have the painted light with all its shadows.
void step_living(ge::gpu::Device& device, Living& living, ge::brush::app::BspDraw& bsp,
                 const ge::brush::app::Scene& scene, const LivingLook& look, const LivingSky& sky,
                 ge::brush::app::Options& options);
// Waits for the work (a picture that must not depend on when it ends).
void wait_living(const Living& living);

}  // namespace shooters_edge::client
