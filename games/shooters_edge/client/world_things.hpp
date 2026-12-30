// A GAME'S THINGS IN A MAP DRAWN BY ITS MATERIALS: what a game module stands in a 46 map
// (world_materials.hpp) beyond the map itself: its figures, the items lying about, the shots in
// flight and the lights they carry. In the classic picture they are part of the picture; in the
// modern look they are played over the frame with the map's own stages, and their lights join
// the frame's. The world's read asks the module of the game loaded for one
// (ClientModule::make_things, the module whose adapter the world is read with); a game with none
// draws the map alone.
//
//   at the read (any thread), after the map's scene is built and before its draw is created:
//     things = module.make_things(ThingsRead{files, scene, book, pictures, map, figures, models});
//     ... create the draw with things->room() ...
//   each frame:
//     ThingsDrawn drawn = things->frame(ThingsFrame{fx, map, look, eye, through});
//     view.meshes = drawn.meshes;  view.lights = drawn.lights;   (the classic picture)
//     the modern frame: world_materials.hpp's begin_materials_over
//
// Every material a thing is drawn with joins the scene at the read (a draw takes none later),
// so the read is told the figures the match shows; one that turns up later is drawn with a
// figure that was read, and `stood_in` says so for the window to make the world again when the
// moment suits.
//
// ge:summary The seam for a game module's things in a 46 map, in either look: meshes and lights
// ge:keywords world-things make_things things-read things-frame things-drawn stood-in figures
// ge:keywords classic-picture modern-look placed-mesh moving-light client-module mesh-room
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_light.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "shooter/powers.hpp"
#include "shooters_edge/client/acid_things.hpp"
#include "shooters_edge/client/figure_box.hpp"
#include "shooters_edge/client/files.hpp"
#include "viewmodel/place.hpp"
#include "water/contacts.hpp"

namespace ge::classic {
struct OwnItems;    // classic/own_items.hpp
struct OwnWeapons;  // classic/own_weapons.hpp
}  // namespace ge::classic
namespace ge::classic::look {
struct Picture;
}

namespace shooters_edge::client {

struct FxFrame;
struct Burning;
struct FallenBodies;
struct FallenMover;

// What the read hands a game: where its things' materials join, and what the match shows.
struct ThingsRead {
  const SearchPath* files = nullptr;
  // The look's: the classic picture's, or what is played over the modern frame.
  ge::brush::app::MaterialScene* scene = nullptr;
  const ge::brush::MaterialBook* book = nullptr;
  const ge::brush::app::PictureSource* pictures = nullptr;
  // The enhanced caches the things' pictures are looked for in (r_models_upscale), or null.
  ge::classic::GameCaches* caches = nullptr;
  // Good for the read alone (the read's own copy goes with it): what asks the map later asks the
  // frame's.
  const ge::brush::Map* map = nullptr;
  // The figures the match shows as the world is read, "model/skin" each ("": a slot no one
  // is in).
  std::span<const std::string> figures;
  // The models the match's frames name by number (entry N is number N; "": none), for what a
  // frame stands by its model alone: a prop, a platform's second model.
  std::span<const std::string> models;
  // Our own armour and health drawn in the game's places (`cr_items se`,
  // shooters_edge/classic/own_items.hpp); null: the game's own.
  const ge::classic::OwnItems* own_items = nullptr;
  // Our own weapons and ammunition (`cr_items se`, shooters_edge/classic/own_weapons.hpp).
  const ge::classic::OwnWeapons* own_weapons = nullptr;
  // The things are read for another game's rules, which list this game's models (`cr_items`,
  // FxModule::lend_things): only what those rules lay about, throw and hold, off `models`.
  bool lent = false;
};

// The muzzle of the weapon a game draws in the viewer's own hands, as its last frame drew it
// (map units), for the shared muzzle fire (world_fx.hpp's own_muzzle_fx) to burn on in place of
// the game's own flash. `held` false: no gun drawn, or the game's own flash drawn instead.
struct ThingsMuzzle {
  bool held = false;
  int weapon = -1;  // the game's weapon number
  // The shot it is drawn after: its moment on the game's clock (0: none yet), and its age then in
  // ms; a new shot is a new moment seen young.
  int32_t shot = 0;
  int32_t fired_ms = -1;
  float at[3] = {0, 0, 0};
  float dir[3] = {1, 0, 0};  // along the barrel
  float up[3] = {0, 0, 1};
  // The end of whatever weapon he was drawn holding (map units), any weapon and whether or not the
  // shared fire burns on it: where his grapple's cable leaves (FxState::gun_end).
  bool end_drawn = false;
  float end[3] = {0, 0, 0};
};

// The gun a game draws in the viewer's own hands, left out of its last frame for the glass drawn in
// its place (FxFrame::glass_guns): which of the world's held set, on which of its frames, and where
// in the view. `held` false: none left out.
struct ThingsGun {
  bool held = false;
  int weapon = 0;
  int frame_a = 0, frame_b = 0;
  double frame_t = 0;
  ge::viewmodel::Placement place;
};

// v_deathcam (death_view.hpp): where the viewer's head is as a frame drew it, a game that draws its
// own figures writing it into `FxFrame::own_head`: his fallen body's head bone (`body`: the eye on
// it out of the face, its turn since death and the body's centre of mass, world m), or the head his
// burst threw (`piece`: where, world m, and how it lies, the map's angles in degrees).
struct ThingsHead {
  bool body = false, piece = false;
  double eye[3] = {0, 0, 0}, centre[3] = {0, 0, 0};
  double turn[4] = {0, 0, 0, 1};  // x y z w
  float at[3] = {0, 0, 0}, angles[3] = {0, 0, 0};
};

// One frame's view of them.
struct ThingsFrame {
  const FxFrame* fx = nullptr;  // the frame's own scene is read off it
  const ge::brush::Map* map = nullptr;
  const ge::brush::app::MaterialLook* look = nullptr;
  const ge::brush::app::MaterialView* eye = nullptr;
  // The eye of the view through a portal or a mirror the frame draws first; null: none.
  const ge::brush::app::SceneEye* through = nullptr;
  // The player's picture settings, a game's own effect switches among them; null: as made.
  const ge::classic::look::Picture* picture = nullptr;
  // Who is burning (r_burning, burning.hpp) as the last frame left them; null: no one.
  const Burning* burning = nullptr;
  // The map's brushes that move, as they stand this frame: who dies on one rides it (fallen.hpp).
  std::span<const FallenMover> movers;
  // The world was read for the classic picture: it draws that until it is read again, whatever
  // look `picture` names now (reload_watch.hpp), and so do the things.
  bool classic = false;
};

// A thing that throws a shadow under the moving lights (a figure, alive or limp): meshes
// [first, first + count) of the frame's.
struct ThingsCaster {
  uint32_t first = 0, count = 0;
  int32_t entity = -1;  // a figure's entity (the water's rings track it); -1 an item or a shot
  int32_t thing = -1;   // an item's or a shot's entity (a slime knows it by it), of `matter`
  ge::water::Matter matter = ge::water::Matter::metal;
  // The powers it wears (classic/power_looks.hpp's WornPower) or, an item, the power it is.
  uint32_t powers = 0;
  const ge::shooter::PowerTint* power = nullptr;
  // A figure's feet in the pose drawn and the height it stands at (FigureBox's), world m.
  int foot_count = 0;
  std::array<ge::shooter::BodyFoot, ge::shooter::kMostBodyFeet> foot{};
  float stands_at = 0;
};

// What a frame came to; good until the things' next frame.
struct ThingsDrawn {
  std::span<const ge::brush::app::PlacedMesh> meshes;
  std::span<const ge::brush::app::MovingLight> lights;
  std::span<const ThingsCaster> casters;  // in the modern look, they join the moving casters
  // What a slime meets that casts nothing: a body's pieces, a bolt in flight (world m, each its
  // own number: an entity's, or one under 0 for what the game's client threw itself).
  std::span<const FigureBox> touches;
  // The shots and blasts a slime meets that the game keeps out of the frame's effects
  // (acid_strikes.hpp reads those).
  std::span<const LiquidStrike> strikes;
  // The game asks for the shadows its bodies cast (brush/app/cast_shadows.hpp): in the classic
  // picture alone.
  bool casts = false;
  // The game's limit on a casting body's vertices (brush::app::CastRules::batch).
  uint32_t cast_batch = 1000;
  // The gun before the viewer's own eyes: `held_count` meshes from `held_first` (0: none drawn).
  uint32_t held_first = 0, held_count = 0;
  // The powers he wears (WornPower), that show on the first `held_solid` of them: not on its flash.
  uint32_t held_powers = 0, held_solid = 0;
};

// One row of what the things read (`WorldThings::list_models`): its name, its size in bytes (0
// unknown) and a note.
struct ThingRow {
  std::string name;
  uint64_t bytes = 0;
  std::string detail;
};

class WorldThings {
 public:
  WorldThings() = default;
  WorldThings(const WorldThings&) = delete;
  WorldThings& operator=(const WorldThings&) = delete;
  virtual ~WorldThings() = default;
  // The most a frame's meshes and lights come to, for the draw made at load.
  virtual ge::brush::app::MeshRoom room() const = 0;
  virtual ThingsDrawn frame(const ThingsFrame& frame) = 0;
  // Whether the last frame drew a figure with a look that is not its own.
  virtual bool stood_in() const = 0;
  // What the game read for its things, for `modellist` and `skinlist`: a row each, its name, its
  // size in bytes (0 unknown) and a note. A game with none lists nothing.
  virtual void list_models(std::vector<ThingRow>& out) const { (void)out; }
  virtual void list_skins(std::vector<ThingRow>& out) const { (void)out; }
  // The viewer's own gun's muzzle as the last frame drew it; a game that draws no gun of its own
  // has none.
  virtual ThingsMuzzle own_muzzle() const { return {}; }
  // The viewer's own gun the last frame left out for the glass.
  virtual ThingsGun glass_gun() const { return {}; }
  // Where the gun of the player whose beam is held as `entity` (Effect::entity) has its muzzle, as
  // the last frame drew it (map units): the shared bolt (r_beams) leaves it. False: not known, the
  // bolt leaves the point the game shot from.
  virtual bool beam_muzzle(int entity, float at[3]) const {
    (void)entity, (void)at;
    return false;
  }
  // The dead lying in its frames as bodies (fallen.hpp), for their blood and their sounds; null
  // where it draws none.
  virtual const FallenBodies* fallen() const { return nullptr; }
  // Things lent to another game's rules (`ThingsRead::lent`): whether they draw what the rules
  // stand as model `modelindex` of their list, and the held weapon whose model is `model`
  // (FxFrame::lent_hand), so the frame draws neither again.
  virtual bool draws_model(int modelindex) const {
    (void)modelindex;
    return false;
  }
  virtual bool draws_hand(std::string_view model) const {
    (void)model;
    return false;
  }
  // Whether they are lent and draw what their weapons' shots leave (FxFrame::lent_hits), and
  // whether model `modelindex` of the list is a missile of theirs.
  virtual bool draws_hits() const { return false; }
  virtual bool draws_missile(int modelindex) const {
    (void)modelindex;
    return false;
  }
};

}  // namespace shooters_edge::client
