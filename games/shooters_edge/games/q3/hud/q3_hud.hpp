// QUAKE III ARENA'S HUD AS A LIST: what the game draws over the view, worked out from a plain
// snapshot of the player and the match into pictures, lines of text, fills and figures at places
// on a 640 by 480 field. A pure function: no picture is read and no game is asked, so a test or a
// lab runs it with nothing loaded, and the window scales the field to its screen and looks the
// names up in the player's packs.
//
// The field's corners each stack their own rows:
//
// - **The bar** along the bottom: the ammunition of the weapon in hand, the health and the armour
//   as three-digit numbers 32 by 48 a digit, each with its figure beside it (the ammunition's box,
//   the player's own head, the armour) and a flag carried beside the head. Health above 100 is
//   white, at 25 or less it flashes, at 0 it is red; the ammunition greys while the weapon fires.
//   A team's colour lies behind the bar in a team game.
// - **The upper right**, downwards: the match clock, the frame rate, and for ten seconds the head
//   and name of whoever last hurt the player.
// - **The lower right**, upwards: the two scores (the leader's and the next, or the teams') and
//   the limit, then the powers running, the soonest to end lowest, each with its seconds left.
// - **The lower left**: the item just picked up, its icon fading over three seconds.
// - **The team overlay** in a corner the player picks (upper right, above the scores, or above the
//   pickup) while on a team: a row a team mate (at most eight) with his name, the place he is at,
//   his health and armour tinted as the crosshair would be, his weapon's icon and his powers'.
// - **The team chat box** over the bar, in a team game when the player has asked for it: the
//   team's last lines in small white letters on a band of the team's colour, each gone after its
//   time.
// - **The middle**: the crosshair (tinted by health when asked, swelling for a fifth of a second
//   on a pickup) with the name of the player it is on under it, held a second after the eye
//   leaves them, the weapon bar for 1.4 s after a change, the item held for use, the words low
//   ammunition calls, a vote under way, the warm-up's countdown, and the centred message. A
//   reward's medal shows for three seconds above the middle: one a medal the player has of that
//   kind, or one with the number under it from the tenth on.
//
// A figure is a model turned in a square of the field. With `icons_3d` off, or wherever the window
// has no model to turn, its `fallback` picture stands there.
//
// Each op names the edge it is held to (`Q3Anchor`): on a wide screen whose HUD keeps its shape
// (cg_widehud, q3_hud_draw.hpp) the field is drawn at its height's scale both ways, and a piece
// held to the left or the right sits against that edge of the screen while the middle's stay in
// the middle; on a 4:3 screen, or with the field stretched as the original drew it, every edge is
// the same. The bar stays whole in the middle; the upper and lower right, the holdable item and a
// right-hand team overlay go right; the pickup, the vote, the team chat's words and a lower-left
// team overlay go left.
//
// ge:summary Quake III Arena's HUD as pictures, text, fills and figures on a 640x480 field
// ge:keywords q3 hud status-bar number-field weapon-bar crosshair centre-print scores powerups
// ge:keywords pickup warm-up vote ammo-warning attacker figure icons-3d field-640 q3_hud_layout
// ge:keywords rewards medals crosshair-name aimed-at q3anchor widescreen hud-aspect
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::hud {

inline constexpr float kQ3FieldWidth = 640, kQ3FieldHeight = 480;
inline constexpr int kQ3HudSlots = 16;         // weapons, and powers
inline constexpr int kQ3NoScore = -9999;       // a score nobody holds yet
inline constexpr int kQ3SelectShownMs = 1400;  // the weapon bar after a change
inline constexpr int kQ3PickupShownMs = 3000;
inline constexpr int kQ3AttackerShownMs = 10000;
inline constexpr int kQ3RewardShownMs = 3000;
inline constexpr int kQ3AimedShownMs = 1000;  // a name under the crosshair after the eye left

struct Q3Tint {
  float r = 1, g = 1, b = 1, a = 1;
  bool operator==(const Q3Tint&) const = default;
};

// The screen's edge an op is held to on a wide screen (the file's header).
enum class Q3Anchor : uint8_t { centre, left, right };

// One thing drawn, its top left on the field.
struct Q3HudOp {
  enum class Kind : uint8_t { picture, text, fill, figure, muted };  // muted: hud/mute_sign.hpp
  Kind kind = Kind::picture;
  float x = 0, y = 0, w = 0, h = 0;  // text: `w` by `h` is one letter's cell
  Q3Tint tint;
  // A picture's material by name; a figure's model, with `fallback` the picture that stands for
  // it and `yaw`, `pitch` how it is turned (degrees) and `away` how far in front of the eye it
  // floats, `lift` how far above the eye line.
  std::string name, fallback;
  float yaw = 0, pitch = 0, away = 0, lift = 0;
  // A line of text. Colour marks in it (a caret and a digit) recolour the letters after them
  // unless `one_colour`; `shadow` draws it first in black two units down and right.
  std::string text;
  bool shadow = false, one_colour = false;
  // A picture that keeps its shape on any screen: drawn about its centre at the field's height
  // scale both ways, so a wide window does not stretch it (the crosshair stays round).
  bool square = false;
  // The edge it is held to on a wide screen. A picture or a fill across the whole field's width
  // (a team's band, a black board behind everything) is stretched across the screen whatever it
  // names.
  Q3Anchor anchor = Q3Anchor::centre;
};

// One player's line in what the HUD knows of the others.
struct Q3HudFace {
  std::string name;        // as the player wrote it, colour marks and all
  std::string head_model;  // the head a figure turns
  std::string head_icon;   // the picture that stands for it
  bool playing = false;    // in the match, on no team's bench
  int team = 0;            // 0 free, 1 red, 2 blue, 3 watching
};

// A team mate in the team overlay: his slot, the number of the place he is at, his health,
// armour, weapon and powers (a bit a power, by slot).
struct Q3HudMate {
  int client = 0, place = 0, health = 0, armour = 0, weapon = 0, powers = 0;
};

// A line of the team chat box: its words (colour marks and all, at most a line's width of
// letters) and when it came, ms.
struct Q3ChatLine {
  std::string text;
  int since = 0;
};
constexpr int kQ3TeamChatMost = 8;    // lines the box holds at most
constexpr int kQ3TeamChatWidth = 80;  // letters a line holds; a longer one runs onto the next

// The crosshair's picture while a style stands in its place (`crosshair_styled`): whoever draws
// the ops draws the style there (q3_hud_draw.hpp's `crosshair_style`).
inline constexpr std::string_view kQ3StyledCrosshair = "*crosshair";

// What the player turned on (the game's own switches, at its defaults).
struct Q3HudSwitches {
  bool draw_2d = true, status = true, icons = true, icons_3d = true;
  bool timer = false, attacker = true, ammo_warning = true, rewards = true;
  bool snapshot = false;  // the newest snapshot's time, number and the commands read
  int fps = 0;            // the frame rate to print, 0 for none
  int crosshair = 4;
  float crosshair_size = 24;
  int crosshair_x = 0, crosshair_y = 0;
  bool crosshair_health = true;
  bool crosshair_styled = false;  // r_crosshair: the engine's style in the picture's place
  bool crosshair_names = true;
  float centre_seconds = 3;
  int team_chat_lines = 0;  // the team chat box's lines (0: no box)
  int team_chat_ms = 3000;  // how long a line stays in it
  int team_overlay = 0;     // the team overlay: 0 none, 1 upper right, 2 lower right, 3 lower left
  bool wide = true;  // cg_widehud: the field keeps its shape on a wide screen (q3_hud_draw.hpp)
};

struct Q3HudInput {
  int time = 0;         // ms: the client's clock, the one every time below is on
  int level_start = 0;  // ms: when the match's clock read 0:00
  // The player.
  int client = 0;
  int health = 0, armour = 0;
  int weapon = 0;       // in hand, 0 none
  int weapon_bits = 0;  // one bit a weapon owned
  bool firing = false;  // the weapon is between shots with more than 100 ms to wait
  std::array<int, kQ3HudSlots> ammo{};
  std::array<int, kQ3HudSlots> power_until{};  // ms: when each power ends, 0 not running
  int team = 0;                                // 0 free, 1 red, 2 blue, 3 watching
  int score = 0;
  int flag = 0;  // the flag carried: 0 none, 1 red, 2 blue, 3 neutral
  bool watching = false, intermission = false, scores_up = false;
  // The names and pictures of things, by slot: a weapon's own icon and name, its ammunition's
  // box (whose flat picture is the weapon's icon), a power's icon ("" for a power no item
  // gives), the item held for use.
  std::array<std::string_view, kQ3HudSlots> weapon_icon{}, weapon_name{}, ammo_model{};
  std::array<std::string_view, kQ3HudSlots> power_icon{};
  std::string_view holdable_icon;
  std::string_view tech_icon;  // Quake II's tech carried (classic remix's cr_techs), or ""
  std::array<std::string_view, 4> flag_model{}, flag_icon{};  // by `flag`
  // The match.
  int game_type = 0;  // 0 free for all, 1 tournament, 3 team, 4 capture the flag
  int leader = kQ3NoScore, runner_up = kQ3NoScore;  // the two scores sent (red's and blue's)
  int frag_limit = 0, capture_limit = 0;
  int red_flag = -1, blue_flag = -1;  // a flag's state 0..2, else none shown
  int warm_up = 0;  // 0 playing, below 0 waiting for players, else ms: when the match starts
  int vote_since = 0, vote_yes = 0, vote_no = 0;  // ms: when a vote was called, 0 none
  // The newest snapshot: its server time, the message it came in, and the server commands read.
  int snapshot_time = 0, snapshot_message = 0, server_commands = 0;
  std::string_view vote_text;
  int team_vote_since = 0, team_vote_yes = 0, team_vote_no = 0;  // the player's team's, as above
  std::string_view team_vote_text;
  bool following = false;        // watching through `client`'s eyes
  std::vector<Q3HudFace> faces;  // by client number
  // What the client itself remembers (ms on the same clock, 0 for never).
  int select_since = 0, selected = 0;  // the weapon bar
  int pickup_since = 0;                // the item picked up, by its names below
  std::string_view pickup_icon, pickup_name;
  int pickup_swell_since = 0;            // the crosshair's swell
  int hurt_since = 0;                    // the head's jolt
  float hurt_side = 0;                   // -1 left .. 1 right: where the blow came from
  float hurt_up = 0;                     // -1 below .. 1 above
  float hurt_kick = 0;                   // how hard, 5 to 10 (0: no blood)
  float head_yaw = 180, head_pitch = 0;  // where the head looks now
  int attacker = -1, attacker_since = 0;
  int power_gained = 0, power_gained_since = 0;
  int aimed_at = -1, aimed_since = 0;  // the player last under the crosshair, and when
  int low_ammo = 0;                    // 1 low, 2 out
  // The reward on show: its medal's picture, how many of it the player now has, since when.
  std::string_view reward_icon;
  int reward_count = 0, reward_since = 0;
  std::string_view centre;
  int centre_since = 0, centre_y = 0, centre_cell = 16;
  std::span<const Q3ChatLine> team_chat;  // the team's last lines, oldest first
  std::span<const Q3HudMate> mates;       // the team mates as the server last told of them
  std::span<const std::string> places;    // the level's place names by number
  Q3HudSwitches on;
};

// `in` as the list of what is drawn, in drawing order (`out` cleared first).
void q3_hud_layout(const Q3HudInput& in, std::vector<Q3HudOp>& out);

// One letter of a text op: its cell on the field, the letter's byte (its place on the 16 by 16
// sheet of letters) and its colour.
struct Q3Letter {
  float x = 0, y = 0, w = 0, h = 0;
  uint8_t letter = 0;
  Q3Tint tint;
};
// A text op as its letters, the shadow's first; spaces draw nothing, colour marks take no room.
void q3_hud_letters(const Q3HudOp& text, std::vector<Q3Letter>& out);
// How many letters a line takes on the field (its colour marks left out).
int q3_hud_text_length(std::string_view text);

// A flag's figure sways: its yaw at `time` ms, 60 degrees each way over some twelve seconds.
float q3_flag_sway(int time);

// The colour health and armour together give the crosshair: white when well, through yellow to
// red as they fall, black when dead.
Q3Tint q3_health_tint(int health, int armour);

}  // namespace shooters_edge::hud
