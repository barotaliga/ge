// THE PLAYER'S OWN WEAPON AS THEY SEE IT IN RETURN TO CASTLE WOLFENSTEIN: the model with its hands
// and moving parts, what they play, where the whole hangs in the view, and the boot of a kick.
//
//   RtcwHeldModel held;                                       // for each weapon, once
//   load_rtcw_held(find, weapon, &held, &why);
//   RtcwHeldClock clock;                                      // once a level
//   const RtcwSpinSound sound = run_rtcw_held(held, now, clock);          // each frame
//   if (!rtcw_held_hidden(ps, eye)) {
//     rtcw_held_pieces(held, clock, rtcw_held_place(ps.weapon, sway), look, &pose);
//     for (piece : pose.pieces) ge::classic::add_rtcw_model(...);         // meshes to draw
//   }
//
// A weapon is a set of models: the hands, which draw nothing and carry the tags everything hangs
// on, the gun itself, up to six parts (magazine, bolt, the left hand and so on), the flash, and
// the rifle's scope, shown on it once the player owns the scope. `weapon.cfg` beside them lists
// twelve clips of the hands (RtcwHandsAnim) and, for each, which parts move in it and which are
// left out. A moving part holds its clips one after another in its own model, only the ones it
// moves in; in the others it stands on its first frame.
//
// A clip is blended into, except raising the weapon and changing its mode, which start at once: the
// weapon is out of sight then. Two weapons turn: the Venom's barrels while it fires, running down
// over two seconds, and the Tesla's coils always, slower while it fires.
//
// A match's packs have more to hold: the tools a class works with (RtcwHeldTool), a knife of their
// own, and sleeves in the Axis's grey for the weapons whose model holds the arm.
//
// ge:summary Return to Castle Wolfenstein's first-person weapon: models, clips, spin, place, flash
// ge:keywords rtcw rtcw_held first-person view-weapon clip-list hands moving-parts magazine
// ge:keywords class-tools syringe pliers med-pack ammo-pack axis-sleeves
// ge:keywords barrel-spin muzzle-flash tag_flash tag_brass weapon-sway weapon-bob boot kick
// ge:skill classic shooter
// ge:test tests/rtcw_held_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/figure.hpp"
#include "gen3/lod_model.hpp"
#include "morph/bone_model.hpp"
#include "morph/model.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

inline constexpr int kRtcwHeldClips = 12, kRtcwHeldParts = 6;

// What a match's classes hold that the campaign has no number for, counted on from its weapons.
enum RtcwHeldTool : uint8_t {
  kRtcwHeldSyringe = ge::classic::kRtcwWeaponCount,
  kRtcwHeldMedPack,
  kRtcwHeldAmmoPack,
  kRtcwHeldPliers,
  kRtcwHeldSmokeGrenade,
  kRtcwHeldCount,
};

struct RtcwHeldClip {
  ge::gen3::FigureClip clip;
  uint32_t moving = 0;  // a bit a part: it moves with the hands in this clip
  uint32_t hidden = 0;  // a bit a part: it is not drawn in this clip
};
using RtcwHeldClips = std::array<RtcwHeldClip, kRtcwHeldClips>;

// `weapon.cfg`'s text. False with `why` when it ends before the twelfth clip (those read are kept).
bool read_rtcw_held_clips(std::string_view text, RtcwHeldClips* out, std::string* why);

struct RtcwHeldModel {
  int32_t weapon = 0;
  ge::gen3::LodModel hands, gun, flash, scope;
  std::array<ge::gen3::LodModel, kRtcwHeldParts> parts;
  // The Axis's model, drawn for the gun or for its part `sleeve_part` (1 the first, 0 the gun).
  ge::gen3::LodModel sleeve;
  int sleeve_part = 0;
  RtcwHeldClips clips;
};

// The weapon `weapon` (the campaign's number, or a tool in a match) from the release's packs. False
// with `why` when it has no first-person model; a missing flash, part, scope or clip list is no
// fault (`why` says when the clips did not read).
bool load_rtcw_held(const ge::gen3::LodFind& find, int32_t weapon, RtcwHeldModel* out,
                    std::string* why,
                    ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle);

struct RtcwHeldNow {
  int32_t now_ms = 0;
  int32_t anim = 0;       // the player state's `weapon_anim`, its restart bit and all
  bool firing = false;    // the fire is held (the entity flag)
  bool shooting = false;  // and the weapon is in its firing state
};

struct RtcwHeldClock {
  ge::gen3::PartClock hands;
  int32_t clip = 0;  // which of the twelve
  float turned = 0;  // the spinning parts, degrees, as of `turned_at`
  int32_t turned_at = 0;
  bool turning = false;
  float shown_turn = 0;  // the same at this frame
};

enum class RtcwSpinSound : uint8_t { kNone, kUp, kDown };

// A frame of it; the sound is the Venom's barrels starting or stopping.
RtcwSpinSound run_rtcw_held(const RtcwHeldModel& held, const RtcwHeldNow& now,
                            RtcwHeldClock& clock);

// What moves the weapon in the view.
struct RtcwHeldSway {
  float eye[3] = {};
  float angles[3] = {};  // the view's: pitch down, yaw, roll, degrees
  float kick[3] = {};    // of those, what the recoil turned it by
  float offset[3] = {};  // the player's own: forward, left, up
  float lean = 0;
  float speed = 0;  // over the ground
  float bob = 0;    // the step's swing, 0 .. 1
  bool odd_step = false;
  float landing = 0;            // how far the view drops from a landing (below 0)
  int32_t landed_ms = 1 << 20;  // since it
  int32_t now_ms = 0;
  float fov = 90;  // the player's setting, not a zoom's; the weapon's own lens when it has one
  // The player's shares of the game's motion: the stride and a landing's dip, and the slow drift.
  float swing = 1, drift = 1;
  // The weapon's own lens in the view's picture: this many times as wide and as high about the
  // middle of the screen (view/hand.hpp's gun_lens_k; 1: the view's lens).
  float widen = 1;
};

// Where the hands stand.
ge::morph::TagPose rtcw_held_place(int32_t weapon, const RtcwHeldSway& sway);
// Where the kicking boot stands (its frame is the player state's count of the kick).
ge::morph::TagPose rtcw_boot_place(const RtcwHeldSway& sway);

struct RtcwHeldEye {
  int32_t chosen = 0;  // the weapon asked for (RtcwSelect)
  bool third_person = false;
  bool scene = false;  // a scripted camera shows the view
  bool drawn = true;   // the player's setting
};
// True when no weapon is seen: none in hand, a scope at the eye or on its way there, the binoculars
// up, a mounted gun held, a level over, or one of the view's own reasons.
bool rtcw_held_hidden(const ge::classic::RtcwPlayerState& ps, const RtcwHeldEye& eye);

// What a frame tells of the weapon in the watched player's hand (`RtcwScene::hand`), for whoever
// draws it (gpu_rtcw_held_things.hpp).
struct RtcwHeldTold {
  int32_t weapon = 0;      // the campaign's number or a tool, 0 none
  int32_t anim = 0;        // as RtcwHeldNow's three
  int32_t shot_at_ms = 0;  // the last shot, on the scene's clock; 0 none
  bool shown = false;      // `rtcw_held_hidden` says no
  bool firing = false, shooting = false;
  bool owns_scope = false, second_pistol = false;
  int32_t reload_ms = 0,
          reloaded_at_ms = 0;  // how long loading it takes and when it is done; 0: no
  bool axis = false;           // a match's Axis player
  float lit_at[3] = {};        // where its light is read
  // Being put away or taken out, on the scene's clock: since when and for how long; 0: neither.
  int32_t change_from_ms = 0, change_for_ms = 0;
  bool raising = false;
  float velocity[3] = {};  // the player's
  bool grounded = true;
  bool quad = false, suit = false, unseen = false;  // the powers another game shows on its own
  RtcwHeldSway sway;  // the eye and its angles are the drawn frame's own, not these
};

// How far out of view its change has it at `now_ms`: 0 up, 1 away.
float rtcw_held_lowered(const RtcwHeldTold& told, int32_t now_ms);

struct RtcwHeldLook {
  bool owns_scope = false;     // the rifle's
  int32_t shot_ms = 1 << 20;   // since the last shot
  bool second_pistol = false;  // of a pair, the right one shot (not kRtcwSpEventFireLeft)
  bool axis = false;           // their sleeves
  float flash_roll = 0;        // degrees, -10 .. 10, drawn anew each frame
};

struct RtcwHeldPiece {
  const ge::gen3::LodModel* model = nullptr;
  std::string_view part;  // "gun", "part", "scope", "flash"
  ge::morph::FramePair frames;
  ge::morph::TagPose at;
};

struct RtcwHeldPose {
  std::vector<RtcwHeldPiece> pieces;
  ge::morph::TagPose muzzle, brass;  // where shots, smoke and flame start, and where cases leave
};

// The models to draw, the hands standing at `at`; they point into `held`.
void rtcw_held_pieces(const RtcwHeldModel& held, const RtcwHeldClock& clock,
                      const ge::morph::TagPose& at, const RtcwHeldLook& look, RtcwHeldPose* out);

}  // namespace shooters_edge::client
