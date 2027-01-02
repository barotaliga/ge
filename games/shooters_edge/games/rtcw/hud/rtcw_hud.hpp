// WHAT RETURN TO CASTLE WOLFENSTEIN DRAWS OVER THE CAMPAIGN'S VIEW, as a list of pictures, fills
// and lines of text on a 640 by 480 field, worked out from the player's state. Pure functions: no
// picture is read and no font is opened (a line's width is asked of the caller), so a test runs
// them with nothing loaded.
//
// THE HUD IS THE PLAYER'S PACKS' TO LAY OUT. `ui/hud.menu` says where each thing stands, how big
// its letters are and what colour it takes at what value, and names the thing by number. So what
// is here is what a number shows, not where:
//
//  - `rtcw_hud_item` draws the item a number names in the rectangle it is given: health, armour,
//    what is carried and what is in the clip, the weapon's icon (swelling each second while a
//    grenade is held), the stamina, heat and steadiness bars, the hint for what is looked at
//    (at an exit the level's board too: rtcw_hud_exit.hpp), the held item and the notebook's note.
//  - `rtcw_hud_value` is the value a colour range is picked by, whole or as a share of the most.
//  - `rtcw_hud_shown` answers an item's conditions.
//
// AROUND THE ITEMS the game draws the rest itself, in this order: `rtcw_hud_under` (the flash of
// raising or lowering a scope, then the crosshair, or a scope's or the binoculars' board), the
// items, `rtcw_hud_over` (the dynamite's timer, the thing picked up, the centred message, the
// objective's message, then what covers everything: lightning, fire, a wound's red and a script's
// fade). While a scene's camera is watched only that last cover is drawn.
//
// What lasts longer than one state is in `RtcwHudMemory`: `rtcw_hud_watch` brings it up to a new
// state, and the caller writes what the server's words bring (a message, a fade, a thing taken).
//
// ge:summary Return to Castle Wolfenstein's HUD: what each item shows, the crosshair, scopes, fades
// ge:keywords rtcw hud status-bar stamina ammo clip weapon-icon cursor-hint crosshair scope
// ge:keywords binoculars reticle centre-print pickup dynamite-timer fade fire damage-flash
// ge:keywords rtcw_hud_item rtcw_hud_value rtcw_hud_shown rtcw_hud_under rtcw_hud_over
// ge:keywords rtcw_hud_watch owner-item field-640
// ge:skill ui shooter
// ge:test tests/rtcw_hud_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_sp_hints.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::hud {

struct RtcwTint {
  float r = 1, g = 1, b = 1, a = 1;
  bool operator==(const RtcwTint&) const = default;
};

struct RtcwRect {
  float x = 0, y = 0, w = 0, h = 0;
  bool operator==(const RtcwRect&) const = default;
};

// One thing drawn, its top left on the field.
struct RtcwHudOp {
  enum class Kind : uint8_t {
    picture,  // the material `name` over `at`
    fill,
    line,     // `text` in the menu font `font` at `scale`, from `at.x` with its foot on `at.y`
    letters,  // `text` in the console's letters, each `at.w` by `at.h`
    muted,    // the sign of a muted player (hud/mute_sign.hpp) in `at`
  };
  // The edge of a screen wider than the field it stands against.
  enum class Side : uint8_t { middle, left, right };
  Kind kind = Kind::picture;
  Side side = Side::middle;
  uint8_t shadow = 0;  // how far down and right a black copy lies under the text, 0 none
  bool flip_x = false, flip_y = false;  // a picture mirrored
  bool square = false;                  // keeps its shape about its centre on a wide screen
  int32_t font = 0;                     // the menu's font number
  float scale = 0;
  float turn = 0;  // a picture turned about its middle, degrees clockwise
  RtcwRect at;
  RtcwTint tint;
  std::string name, text;  // letters: `name` is their sheet, empty the console's
};

// The items a HUD file names by number (the ones this game's own file uses, and their kin).
enum class RtcwHudItemKind : uint8_t {
  kArmour = 2,
  kHealth = 4,
  kAmmoIcon = 5,
  kAmmo = 6,
  kAmmoIconFlat = 52,
  kClip = 70,
  kWeaponIcon = 71,
  kHint = 72,
  kStamina = 73,
  kHeat = 74,
  kHeld = 76,
  kSteadiness = 81,
  kNote = 82,
};

// An item's conditions, as bits.
inline constexpr uint32_t kRtcwShowTeamGame = 0x4, kRtcwShowHurt = 0x80, kRtcwShowAlone = 0x100,
                          kRtcwShowDuel = 0x200, kRtcwShowWell = 0x4000,
                          kRtcwShowNoTeamGame = 0x80000, kRtcwShowChosen = 0x100000,
                          kRtcwHideBinoculars = 0x200000, kRtcwHideSniper = 0x400000,
                          kRtcwHideSnooper = 0x800000, kRtcwHideFgScope = 0x1000000,
                          kRtcwHideClear = 0x2000000;

// One item as the HUD's file lays it out.
struct RtcwHudItem {
  int32_t number = 0;
  uint32_t conditions = 0;
  int32_t align = 0;  // 0 left (a bar: standing), 1 middle (a bar: lying), 2 right
  int32_t font = 0;
  float scale = 0;
  uint8_t shadow = 0;
  RtcwRect at;
  RtcwTint tint;
};

// The player's switches, at the game's defaults.
struct RtcwHudSwitches {
  bool draw_2d = true, status = true, icons = true;
  float alpha = 0.8F;  // how solid the bars and the menu fonts' letters are
  int32_t hints = 1;   // 0 none, 1 swelling, 2 growing, 3 fading in and out, 4 still
  int32_t hint_fade_ms = 500;
  int32_t steadiness = 1;  // the bar: 0 never, 1 through a scope, 2 always
  int32_t crosshair = 4;   // 0 none, else the mark, counted round ten
  float crosshair_size = 24, crosshair_alpha = 0.5F;
  float crosshair_x = 0, crosshair_y = 0;
  bool crosshair_health = true;
  bool crosshair_styled = false;  // `r_crosshair`: one of the shared styles in the mark's place
  float night_sight = 0.7F;       // how bright the night scope's picture is
  float centre_seconds = 3;
  bool snapshot = false, frame_rate = false, timer = false;  // the corner's lines
  // A multiplayer match's alone:
  bool names = true, compass = true, watcher_help = true;
  bool connection = false;    // the connection's graph
  bool named = false;         // whose eyes these are is told though he is not followed
  bool notices = true;        // what happened is told at the top too, not on the console alone
  bool side_page = true;      // the page of the sides opens by itself
  bool say_by_number = true;  // what to say is picked by its number
  int32_t side_list = 2;      // the side's players: 0 none, 1 with no place, 2 and where each is
  int32_t chat_ms = 8000, chat_rows = 8;
};

// One weapon of the bar down the right edge (client/rtcw_select.hpp lays it out).
struct RtcwBarIcon {
  RtcwRect at;
  int32_t weapon = 0;
  bool lit = false;      // the one chosen
  bool crossed = false;  // no round left for it
};

// What the client remembers between states, ms on the client's clock (0: never).
struct RtcwHudMemory {
  ge::classic::RtcwHint hint = ge::classic::RtcwHint::kNone;  // the last thing looked at
  int32_t hint_since = 0, hint_value = 0;
  int32_t exit_since = 0;        // when the exit now looked at was first seen
  std::string exit_numbers;      // the level's, as the server tells them (rtcw_hud_exit.hpp)
  int32_t chosen = 0;            // the weapon chosen (the one in hand may still be the last one)
  int32_t held = 0;              // the held item chosen for use (a RtcwHoldable)
  std::vector<RtcwBarIcon> bar;  // the weapons beside the one chosen
  int32_t bar_since = 0, held_bar_since = 0;  // the last key for a weapon, for a held item
  bool binoculars = false;                    // held to the eyes
  int32_t zoom_since = 0, zoom_ms = 0;  // the last change of zoom and its flash (0 ms: the usual)
  int32_t unburnt_since = 0;            // the last moment not on fire
  int32_t shocked_since = 0;
  int32_t hurt_until = 0;
  float hurt_pitch = 0;  // degrees the wound kicked the view up or down
  std::string taken;     // the thing picked up, as it is named to the player
  int32_t taken_since = 0;
  int32_t note = 0;  // the notebook's note: 0 none, 1 a page, 2 an objective
  std::string centre;
  int32_t centre_since = 0;
  float centre_y = 0, centre_cell = 16;
  std::string objective;
  int32_t objective_since = 0;
  float objective_cell = 8;
  // A script's fade to black: from `fade_from` at `fade_since` toward `fade_to`, at the rate that
  // would go all the way from clear to black in `fade_ms`.
  float fade_from = 0, fade_to = 0;
  int32_t fade_since = 0, fade_ms = 0;
  // A ghost that reached the player: all goes black at `dark_since`, from the `dark_from` that was
  // left of the one before it (rtcw_hud_dark).
  int32_t dark_since = 0;
  float dark_from = 0;
};

// What the corner's lines tell (rtcw_hud_corner).
struct RtcwCorner {
  int32_t told_ms = 0, message = 0, command = 0;  // the newest snapshot's time and number, the
                                                  // server's newest command
  int32_t begun = 0;                              // when the level's clock started, ms
  int32_t frames = 0;                             // drawn a second
};

struct RtcwWords;     // rtcw_words.hpp
struct RtcwMatchNow;  // rtcw_match_hud.hpp

// Another game's weapon worn over the one in the hand (rtcw_worn_arms.hpp): one count, no clip.
struct RtcwHudWorn {
  int32_t rounds = -1;  // what it may still fire; -1: it takes none
  std::string icon;     // the picture beside it; "": the held weapon's own
};

// The mark's name while a shared style stands in its place (`crosshair_styled`): whoever draws the
// list draws the style in the middle of that box (rtcw_hud_draw.hpp's `crosshair_style`).
inline constexpr std::string_view kRtcwStyledMark = "*crosshair";

// Another game's crosshair in place of the game's own mark (classic remix's `cr_crosshair`): its
// picture's name, and its size on the field as its own game draws it.
struct RtcwLentMark {
  std::string name;
  float w = 0, h = 0;
};

// Another game's bar takes the foot of the screen: what a match shows there stands this much
// higher.
inline constexpr float kRtcwOverLift = 76;

struct RtcwHudInput {
  const ge::classic::RtcwPlayerState* player = nullptr;
  const RtcwHudMemory* memory = nullptr;
  // Another game's bar shows the player's health, armour, weapon and rounds: not here too.
  bool over = false;
  bool over_corners = false;            // and it fills both lower corners, as Quake's does
  bool tires = true;                    // the rules tire who runs: his breath is shown
  const RtcwWords* words = nullptr;     // the packs' texts; none: their names are shown
  const RtcwMatchNow* match = nullptr;  // a multiplayer match's; none: the campaign's HUD
  const RtcwHudWorn* worn = nullptr;    // none: the hand holds its own
  const RtcwLentMark* mark = nullptr;   // none: the game's own
  int32_t time = 0;                     // ms: the client's clock
  int32_t game_type = 2;                // 2 one player alone, 3 and up teams, 1 a duel
  bool camera = false;                  // a scene's camera is watched
  bool paused = false;                  // a menu is up
  bool outside = false;                 // the player is seen from outside
  RtcwHudSwitches on;
  RtcwCorner corner;
  // How wide `text` is in the menu font `font` at `scale`, in the field's units.
  std::function<float(std::string_view text, int32_t font, float scale)> width;
};

using RtcwHudOps = std::vector<RtcwHudOp>;

// Brings `m` up to the state `ps` at `time`.
void rtcw_hud_watch(const ge::classic::RtcwPlayerState& ps, int32_t time, RtcwHudMemory& m);

// The items' share of the HUD (the file's header). A number not listed above draws nothing and
// its value is -1.
void rtcw_hud_item(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out);
float rtcw_hud_value(const RtcwHudInput& in, int32_t number, bool share);
bool rtcw_hud_shown(const RtcwHudInput& in, uint32_t conditions);
// Whether the items are drawn at all: alive, no camera, the HUD on.
bool rtcw_hud_items_up(const RtcwHudInput& in);

// What is drawn before the items and after them, added to `out`.
void rtcw_hud_under(const RtcwHudInput& in, RtcwHudOps& out);
void rtcw_hud_over(const RtcwHudInput& in, RtcwHudOps& out);

// The corner's lines that are on, from `top` down (rtcw_hud_corner.cpp).
void rtcw_hud_corner(const RtcwHudInput& in, float top, RtcwHudOps& out);

// The weapons and the held items to choose among, each for a while after a key for one.
void rtcw_hud_bars(const RtcwHudInput& in, RtcwHudOps& out);
// The held items' bar stands: what was picked up is not named under it.
bool rtcw_hud_choosing_held(const RtcwHudInput& in);
// The picture of a held item with that many uses left; "" for none.
std::string rtcw_held_picture(int32_t held, int32_t uses);

// The worn weapon's icon in the middle of `at`, square; false when nothing worn has one.
bool rtcw_hud_worn_icon(const RtcwHudInput& in, const RtcwRect& at, RtcwHudOps& out);

// The icon under the crosshair for a hint; "" for one with none.
std::string_view rtcw_hint_picture(ge::classic::RtcwHint hint);

// How far a fade has come at `time`: 0 clear, 1 black.
float rtcw_hud_fade(const RtcwHudMemory& m, int32_t time);
// How dark a ghost's touch makes it, 0 .. 1: black within a tenth of a second, for nearly half a
// second, then clearing for two.
float rtcw_hud_dark(const RtcwHudMemory& m, int32_t time);

// 1 while `since` is fresh, falling to 0 over the last fifth of a second of `shown` ms; 0 when it
// never happened or is over.
float rtcw_hud_fresh(int32_t time, int32_t since, int32_t shown);

}  // namespace shooters_edge::hud
