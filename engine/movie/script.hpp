// A FILM AS A TEXT FILE (`.ges`, docs/movies.md): everything needed to stage it, read by people and
// written by them. First who and what is there, then what happens, a line at a time:
//
//   movie "Night watch"
//   game quake
//   map e1m1
//   only wide picture 2.39             its shape, bars above and below; `only upright`: for a phone
//   config night.cfg                   the picture's and the sound's settings; also in a scene,
//   set r_quality 8                    for that scene (movie/look.hpp)
//   mark hall 500 200 88 facing 270    a named place; x y z as the game counts them
//   actor rook figure player holds shotgun at hall
//   prop crate model progs/crate.mdl at 520 180 88 facing 45
//   camera wide at 480 -300 152 looks at rook lens 35 aperture 2.8
//   camera chase behind rook 90 up 40  a mark or a camera may also stand in the scene that uses it
//
//   scene "The lift"
//     cut to wide
//     wide pushes in 60 over 4         and pulls back, slides, rises, pans, tilts, rolls, orbits
//     wide lens to 85 over 3           the focal length, mm; or `zooms to 2`, or `fov to 40`
//     wide dolly zooms to 0.4 over 2   to 0.4 of the way off, the one it looks at kept as large
//     wide focuses on knox over 1
//     wide moves to loft via stairs over 6     its place and its aim are two things: it travels
//     wide looks at knox over 1                its own way at its own pace, still aimed at someone
//     wide follows rook behind 90 up 30 side 20
//     rook walks to corner via door
//     rook says "Did you hear that?" voice rook-01.wav
//     together
//       knox runs to hall
//       music night.flac volume 0.6 over 2
//     end
//     rook acts lava.motion at door     a player's own run, done again
//     rook fires at knox
//     effect explosion at 500 200 60     anything the game can show: at a place, or on its way
//     effect rocket from hall to corner at speed 900
//     trigger door1                      a thing of the map's own, by its name there
//
// A PAGE is a scene with no world: words, pictures and figures over a colour or a picture. A scene
// or a page may follow the one before `with` a transition:
//
//   font big fonts/poster.ttf          a TrueType file, a game's sheet of 16 x 16 letters as a
//   titles font big colour gold        picture, `game` for the game's own, or one of the engine's
//   page "Opening" over 101820
//     rook shown at 0.75 0.5 size 0.9 turned 40
//     rook plays run for 5 meanwhile
//     title "Agilator" "presents" at 0.3 0.45 size 0.1 comes sliding right 0.6 goes fading for 4
//   scene "At home" from first 1:10 to 1:32 with dissolve 1
//   page "The end" with black 1
//     credits over 12
//       "Directed by" "Someone"        a part and a name, or one row in the middle
//     end
//
// WHEN THINGS HAPPEN: one line after another. A walk, a spoken line, an animation, a title, a fade
// and `wait` hold up the next line until they are done; everything else (a cut, a camera move, a
// look, a sound) does not. `meanwhile` at a line's end lets the next begin with it. `together` ...
// `end` begins every line in it at once and goes on when the last is done; `in order` ... `end`
// inside it is a run of lines. `at 1:02.5 <line>` begins a line that far into its scene.
//
// It is a list of directions, not a programming language: no variables, no conditions. A line that
// does not read is named by its number with what may stand there: every one of them at once.
//
// ge:summary A film's text file (.ges) read: marks, actors, props, cameras, scenes, directions
// ge:keywords movie film machinima script ges directions scene mark actor prop camera shot
// ge:keywords read_script dialogue subtitle cutscene storyboard text-format parser together
// ge:skill movie
// ge:test tests/movie_script_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/quat.hpp"
#include "face/expression.hpp"
#include "ragdoll/posture.hpp"

namespace ge::movie {

using core::Vec3;

// A line of the film something is wrong with. `warning`: the film plays, not as was meant.
struct Problem {
  int line = 0;
  std::string what;
  bool warning = false;
};
// "line 12: ..." a line each.
std::string problem_text(const std::vector<Problem>& problems);

// A place: a name (a mark, an actor, a prop or a camera) or three numbers.
struct Place {
  std::string name;
  Vec3 at{0, 0, 0};
  bool given = false;
};

// A recording the film cuts from.
struct DemoLine {
  int line = 0;
  std::string name, file;
};

struct Facing {
  enum class Kind : uint8_t { none, degrees, toward } kind = Kind::none;
  double degrees = 0;
  Place toward;
};

struct MarkLine {
  int line = 0;
  std::string name;
  Vec3 at{0, 0, 0};
  Facing facing;
};

// An actor, or a prop (a model that only stands and is moved).
struct ActorLine {
  int line = 0;
  std::string name;
  bool prop = false;
  bool flies = false;  // something shot, named by the line that shoots it (`as shell`)
  std::string player;  // someone in the recordings, by name: neither placed nor directed
  std::string figure;  // one of the game's, or
  std::string model;   // a model file, the game's or the film's own
  std::string skin, colours, holds;
  double scale = 1;
  bool hidden = false;  // not there until it `appears`
  Place at;
  Facing facing;
};

// What a lens is set to. Unset: negative.
struct LensWords {
  double mm = -1;        // the focal length, over the film's sensor
  double fov = -1;       // degrees across a 4:3 picture
  double zoom = -1;      // over the film's own field of view
  double aperture = -1;  // the f-number; 0: everything sharp
};

struct CameraLine {
  int line = 0;
  std::string name;
  Place at;
  std::string follows;  // it keeps its place by this actor: `behind` (negative: ahead), up, side
  double behind = 0, up = 0, side = 0;
  std::vector<Place> looks_at;  // the middle of them
  Facing facing;                // when it looks at nothing
  double tilt = 0, roll = 0;    // degrees; up, right side down
  LensWords lens;
  std::vector<Place> focus_on;  // empty: what it looks at
  double focus_at = -1;         // a distance, the game's units
  double handheld = 0;          // 0 on a stand .. 1 in a hand
  double lively = 0;            // 0: keeps its place behind .. 1: swings about there
};

enum class Verb : uint8_t {
  together,
  in_order,
  wait,
  cut,
  fade_out,
  fade_in,
  block,  // a title, a picture, credits
  music,
  music_stop,
  sound,
  effect,
  trigger,
  shot,   // one in the recording, given a name
  speed,  // of the recording a scene plays, or of everyone in a staged one
  // An actor's.
  walk,
  run,
  move,  // a prop, or an actor carried: at a speed or over a time, not on its feet
  jump,  // through the air: thrown, falling as things fall
  act,   // a player's recorded movement (motion.hpp), `text` its file; `given`: from here
  stand,
  appear,
  shown,  // on a page: places[0] is across and down, amount its share of the height
  leave,
  look,
  turn,
  say,
  play,
  hold,
  face,  // smiles, blinks, eyes at, relaxes (faces.hpp)
  bend,  // a joint, or a part of another size
  fire,
  die,
  // A camera's.
  push,
  slide,
  rise,
  pan,
  tilt,
  roll,
  zoom,
  fov,
  lens,
  orbit,
  dolly_zoom,
  go,
  follow,
  aim,
  focus,
  aperture,
  handheld,
  lively,
  shake,
};

// 0 to 1 each.
struct Tint {
  float r = 1, g = 1, b = 1;
};
struct TextStyle {
  std::string font;          // "": as the film's titles have it
  std::optional<Tint> tint;  // the same
  double size = -1;          // a share of the picture's height; negative: the same
};
struct TextRow {
  std::string text, right;  // `right`: a second column's
};
// How something flat comes onto the picture, or goes.
enum class Way : uint8_t {
  fading,
  sliding_left,
  sliding_right,
  sliding_up,
  sliding_down,
  growing,
  typing,
  at_once
};
enum class Align : uint8_t { middle, left, right };

// What lies flat on the picture: a title's rows, a picture, credits that roll.
struct BlockLine {
  std::vector<TextRow> rows;
  std::string picture;  // a file instead
  TextStyle style;
  double x = 0.5, y = 0.5;  // its middle, over the picture's width and height
  Align align = Align::middle;
  Way comes = Way::fading, goes = Way::fading;
  double in_s = -1, out_s = -1;  // negative: the way's own
  bool rolls = false;
};

// How a scene follows the one before.
enum class Turn : uint8_t {
  cut,
  black,
  white,
  flash,
  dissolve,
  wipe_left,
  wipe_right,
  wipe_up,
  wipe_down,
  melt
};
struct Transition {
  Turn turn = Turn::cut;
  double seconds = 0;
};

// What a page is over.
struct PageLine {
  Tint tint{0, 0, 0};
  std::string picture;  // a file, covering it
};

struct FontLine {
  int line = 0;
  std::string name, file;  // `game`: the game's own letters
};

// How a camera's move begins and ends.
enum class Ease : uint8_t { gentle, even, sudden };

// What a line sets on a face: one layer of it, to lie under or over the others (faces.hpp).
struct FaceWord {
  enum class Kind : uint8_t { set, eyes_at, blink, wink, stare, relax } kind = Kind::set;
  std::string layer;
  face::Expression goal;
};

struct Direction {
  int line = 0;
  Verb verb = Verb::wait;
  std::string who;            // the actor or the camera
  std::string text;           // the words, the clip, the file, the thing held
  std::string voice;          // a spoken line's file
  std::vector<Place> places;  // where to, who is looked at, what a shot turns about; an effect's
                              // places, one or from and to
  std::vector<Place> via;
  Facing facing;
  double amount = 0;
  double seconds = -1;  // `over` or `for`; negative: the line's own
  double speed = -1;
  double volume = 1;
  double at = -1;                       // into its scene
  double on = -1;                       // when the recording is there
  std::string lands;                    // when this, shot before, is there, and
  double after = 0;                     // so long after it; negative: before
  bool eyes = false;                    // `cut to eyes of`: `who` is an actor
  double behind = 0, up = 0, side = 0;  // `follows`
  double high = -1;    // `jumps`, `effect`: over the higher of its ends; negative: its own
  double lively = -1;  // `follows`
  std::string as;      // what is shot, by this name from here on
  bool homing = false;
  Ease ease = Ease::gentle;
  BlockLine block;
  bool turning = false;  // `shown`: at `speed` degrees a second
  bool ahead = false;    // `looks ahead`, `turns ahead`
  bool angled = false;   // `looks up 20`, `looks left 30`: by `up` and `side`, degrees
  bool given = false;    // `looks as recorded`, `acts ... here`
  // `dies`: how; `text` the animation, `speed` the force, `up` the lift in degrees, `facing` which
  // way it is thrown, or where from (`away`).
  enum class Dying : uint8_t { own, clip, limp, gibbed } dying = Dying::own;
  bool away = false;
  bool stays = false;                // an animation's last picture kept
  std::vector<FaceWord> face;        // `face`: and with `for`, back after
  std::vector<ragdoll::Bent> limbs;  // `bend`: what is bent, or (`sized`) how big it is
  double lasts = -1;                 // so long; negative: until another line
  bool sized = false;
  bool meanwhile = false;
  std::vector<Direction> inside;
};

// A config file, or one setting (movie/look.hpp).
struct LookLine {
  int line = 0;
  std::string config;
  std::string name, value;
};

struct SceneLines {
  int line = 0;
  std::string name;
  // A stretch of a recording: which, from when to when (negative: as long as the lines take).
  std::string demo;
  double from = 0, to = -1, speed = 1;
  std::optional<PageLine> page;  // a page: no world
  Transition with;
  std::vector<LookLine> looks;  // over the film's, while the scene lasts
  std::vector<Direction> directions;
};

struct Script {
  std::string title, by, game, map;
  double picture = 0;  // width over height; 0: the window's own
  double fov = 75;     // the film's own field of view, degrees across a 4:3 picture
  double sensor = 24;  // the camera's sensor, mm high (24: a full frame, 36 x 24)
  // For a phone (capture/phone.hpp): the camera on its side, so `sensor` is its width.
  bool upright = false;
  bool shaped = false;  // it has lines for one shape only
  std::vector<LookLine> looks;
  std::vector<FontLine> fonts;
  TextStyle titles, subtitles;
  std::vector<MarkLine> marks;
  std::vector<DemoLine> demos;
  std::vector<ActorLine> actors;
  std::vector<CameraLine> cameras;
  std::vector<SceneLines> scenes;

  const FontLine* font(std::string_view name) const;
  const MarkLine* mark(std::string_view name) const;
  int demo(std::string_view name) const;    // -1: none
  int actor(std::string_view name) const;   // -1: none
  int camera(std::string_view name) const;  // -1: none
};

// Every line read; false when a line has an error (all of them are in `problems`). `upright`: as
// the film is for a phone, without its `only wide` lines.
bool read_script(std::string_view text, Script& script, std::vector<Problem>& problems,
                 bool upright = false);

// The guide to making films (consumer-skills/movie/SKILL.md), as text.
std::string film_guide();

// Seconds, or minutes and seconds (1:02.5); negative when `word` is no time.
double read_time(std::string_view word);

}  // namespace ge::movie
