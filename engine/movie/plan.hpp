// A FILM'S TIMELINE: every line of its file (movie/script.hpp) given its time and what it needs to
// be drawn, once, from what the game answers (movie/stage.hpp). It holds no state of a playing
// film: any moment is a PURE FUNCTION of it and the time (movie/moment.hpp), so a film can be
// jumped about in, played backwards and saved at any rate, and is the same every time.
//
//   - An actor's PLACE is a list of moves, each a rounded way over the ground with a gentle start
//     and stop. The way is found and set on its feet here, so a moment only measures along it.
//   - What the actor FACES and LOOKS AT are lists of goals (a yaw, another actor, the way walked),
//     each turned to from the one before.
//   - The CAMERAS are what their line says plus their moves in time order; the SHOTS are the cuts.
//   - The CUES are what begins at a time and is not drawn from the timeline: voices, sounds,
//     music, what the game shows of itself (an explosion, a rocket's flight, a shot), and the
//     subtitles with when each is up.
//   - The PAGES are the scenes with no world, and what lies flat on the picture (titles, credits,
//     pictures) are blocks; the JOINS are the scenes that follow with a transition.
//
// A film whose file reads but asks for what is not there (an animation the figure lacks, a voice
// file that is missing) still plays: the plan says so as warnings, by line.
//
// ge:summary A film's timeline: moves, gazes, clips, camera moves, cuts, subtitles, sound cues
// ge:keywords movie film timeline plan make_plan tracks cues shots subtitles walk path compile
// ge:skill movie
// ge:test tests/movie_plan_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "movie/footage.hpp"
#include "movie/motion.hpp"
#include "movie/script.hpp"
#include "movie/stage.hpp"

namespace ge::movie {

// Who or what a gaze, a lens or a sharp plane is on: the middle of these.
struct Aim {
  struct At {
    int actor = -1;     // followed as it moves, at its eyes
    int camera = -1;    // the lens itself: an actor looks into it
    Vec3 pos{0, 0, 0};  // when it is neither
  };
  std::vector<At> at;
  bool any() const { return !at.empty(); }
};

struct Move {
  double from_s = 0, to_s = 0;
  double seconds = 0;      // what it takes by the world's clock (Plan::clock)
  std::vector<Vec3> way;   // evenly spaced but the last; one point: simply there
  std::vector<double> at;  // how far along each stands
  double length = 0;       // over the ground
  enum class On : uint8_t { feet_walk, feet_run, carried, air, acted } on = On::carried;
  Ease ease = Ease::gentle;
  // `air`: the way is the straight line, and halfway it is a quarter of this over it.
  double arc = 0;
  // `acted`: what they do at each moment, by the world's seconds since it began.
  std::vector<Step> steps;
  bool feet() const { return on == On::feet_walk || on == On::feet_run; }
};

// Turned to at `from_s`, until the next.
struct Gaze {
  double from_s = 0;
  // `angles`: a head's, `yaw` off its body and `pitch` up. `recorded`: a player's, as it was.
  // `acted`: as the movement `move` has it.
  enum class To : uint8_t { yaw, aim, way, angles, recorded, acted } to = To::yaw;
  double yaw = 0, pitch = 0;
  Aim aim;
  int move = -1;  // `way`, of a body; -1: the way it then goes
};

struct ClipCue {
  double from_s = 0, to_s = 0;
  int clip = 0;
  bool loops = false, stays = false;
};

struct Held {
  double from_s = 0;
  std::string thing;
};
struct Seen {
  double from_s = 0;
  bool there = true;
};

struct Speech {
  double from_s = 0, to_s = 0;
  std::string voice;  // "" when the line has no file
  Loudness loudness;  // empty: made up
};

// Somewhere else at once: put there, through a teleporter, or back from the dead.
struct Leap {
  double at_s = 0;
  bool reborn = false;
};

// On a page: standing in the picture itself.
struct Posed {
  double from_s = 0, to_s = 0;
  double x = 0.5, y = 0.5, size = 0.8;  // the picture's shares: its middle, how tall
  double turned = 0, turning = 0;       // from facing us, toward the right; radians, a second
};

// Dead from `from_s` until it appears again. The game draws a limp body or the pieces, from the
// pose it died in, thrown at `push`; an animation is a clip as any other, and the body flies as it
// plays.
struct Death {
  double from_s = 0, to_s = 1e9;
  enum class How : uint8_t { clip, limp, gibbed } how = How::clip;
  Vec3 pos{0, 0, 0};   // where it died
  Vec3 push{0, 0, 0};  // what the blow gave it, units a second
  Vec3 vel{0, 0, 0};   // that, and what it went at before
  int by = -1;         // the actor it dies `from`
  int line = 0;
};

// The way of something shot (flights.hpp), by the world's seconds since it left.
struct Flight {
  std::vector<Vec3> way;
  std::vector<double> when;  // it is at each
  double seconds = 0;
  double from_s = 0;  // the film's time it leaves at, or
  int stretch = -1;   // it is one in a recording, off at `start` of that
  double start = 0;
  Vec3 at(double s) const;       // at an end before and after it
  Vec3 heading(double s) const;  // the way its nose points, one long
  Vec3 vel(double s) const;      // units a second; none before and after
  double length() const;
};

// A face or a limb set to something (faces.hpp) from `from_s`, over `seconds` of the world's clock.
struct FaceCue {
  double from_s = 0, seconds = 0;
  FaceWord word;
  Aim aim;  // `eyes at`
  Ease ease = Ease::gentle;
  bool back = false;  // where `for` ends: gone when another line comes before it
};
struct LimbCue {
  double from_s = 0, seconds = 0;
  ragdoll::Bent to;
  bool sized = false;  // `to.size`, else the bend
  bool all = false;    // everything back (`relaxes`)
  Ease ease = Ease::gentle;
  bool back = false;
};

struct ActorTrack {
  std::string name;
  int line = 0;
  bool prop = false;
  const ActorLine* who = nullptr;
  const Figure* figure = nullptr;  // none: a model of its own, which only stands
  // Someone in the recordings: who, in each of them (-1: not in it). It has no tracks.
  bool player = false;
  // Something shot, by the name the film gave it: cameras follow it as anyone; the game draws it.
  bool flies = false;
  Flight flight;  // no way: not shot yet
  std::vector<int> in;
  std::vector<Move> moves;  // the first puts it at its place, at 0
  std::vector<Gaze> body, head;
  std::vector<ClipCue> clips;
  std::vector<Held> held;
  std::vector<Seen> seen;
  std::vector<Speech> speech;
  std::vector<Leap> leaps;  // in their order: no camera glides over one
  std::vector<Posed> posed;
  std::vector<Death> deaths;
  std::vector<FaceCue> face;
  std::vector<LimbCue> limbs;
  // Null while it lives.
  const Death* dead(double t) const;
};

// A camera's move: `amount` reached at `to_s`, kept after it.
struct LensMove {
  double from_s = 0, to_s = 0;
  Verb verb = Verb::push;
  double amount = 0;
  Aim aim;
  double behind = 0, up = 0, side = 0;  // `follow`: its actor is aim.at[0]
  double lively = -1;                   // `follow`: the swing from then on; negative: as it was
  std::vector<Vec3> way;                // `go`
  std::vector<double> at;
  Ease ease = Ease::gentle;
};

struct CameraTrack {
  std::string name;
  const CameraLine* line = nullptr;
  Vec3 eye{0, 0, 0};
  int follows = -1;
  Aim aim, focus;
  double yaw = 0;         // when it looks at nothing
  double tan_half = 0.5;  // of its vertical field of view
  double aperture = 0;
  std::vector<LensMove> moves;
};

struct Shot {
  double from_s = 0;
  int camera = 0;  // -1: through an actor's eyes, or a page as it lies (`eyes` -1 too)
  int eyes = -1;
  double blend_s = 0;  // from the shot before; 0: a cut
  int line = 0;
};

struct Fade {
  double from_s = 0, to_s = 0;
  bool out = false;
};

struct Subtitle {
  double from_s = 0, to_s = 0;
  std::string who;   // the actor's name
  std::string text;  // at most `kSubtitleLetters`
};
inline constexpr size_t kSubtitleLetters = 84;

// Flat on the picture, from when it begins to come until it is gone.
struct Block {
  double from_s = 0, to_s = 0;
  double in_s = 0, out_s = 0;
  const BlockLine* what = nullptr;
};

struct Page {
  double from_s = 0, to_s = 0;
  const PageLine* over = nullptr;
};

// The scene that begins at `at_s` follows with a transition of `seconds`.
struct Join {
  double at_s = 0;
  Turn turn = Turn::cut;
  double seconds = 0;
};

struct SoundCue {
  double from_s = 0, to_s = 0;  // music: until it has faded out
  enum class Kind : uint8_t { voice, sound, music } kind = Kind::sound;
  std::string file;
  double volume = 1;
  double fade_in_s = 0, fade_out_s = 0;
  int actor = -1;       // where it is heard from, or
  bool placed = false;  // `at`; neither: everywhere
  Vec3 at{0, 0, 0};
  int line = 0;
};

// Something the game shows of itself, for as long as it lasts: a moment gives its age.
struct Happening {
  double from_s = 0, to_s = 0;
  enum class Kind : uint8_t { effect, fire, trigger } kind = Kind::effect;
  std::string name;  // the effect, the thing held as it is fired, the map's own thing
  int actor = -1;    // who fires
  Vec3 from{0, 0, 0}, to{0, 0, 0};  // the same but for one on its way, or aimed
  bool flies = false, aimed = false;
  Flight flight;  // of one that flies: where it is, and was, at any age
  int line = 0;
};

struct SceneMark {
  double from_s = 0;
  std::string name;
};

struct Plan {
  Script script;
  Stage stage;
  double seconds = 0;
  std::vector<ActorTrack> actors;
  std::vector<CameraTrack> cameras;
  std::vector<Shot> shots;  // the first at 0
  std::vector<Fade> fades;
  std::vector<Subtitle> subtitles;
  std::vector<SoundCue> sounds;
  std::vector<Happening> happenings;
  std::vector<Footage> footage;    // the script's demos, in their order
  std::vector<Stretch> stretches;  // the scenes that play one
  // The staged world's clock: slower than the film where a staged scene says `speed to`. Every
  // time in the plan is the film's; what someone DOES (a walk, an animation, an effect) is as far
  // on as `since` says, and words, titles, sounds and cameras go by the film.
  Stretch clock{0, 0, 1e9, 0, {Stretch::Pace{}}};
  std::vector<SceneMark> scenes;
  std::vector<Block> blocks;
  std::vector<Page> pages;
  std::vector<Join> joins;

  const Page* page(double t) const;        // the one up; null: a scene
  const Stretch* stretch(double t) const;  // the one playing; null: none
  // The world's seconds from `from` to `t`; the film's time `lasts` of the world's after `t`.
  double since(double from, double t) const { return clock.at(t) - clock.at(from); }
  double after(double t, double lasts) const {
    return clock.paces.size() < 2 ? t + lasts : clock.film(clock.at(t) + lasts);
  }

  Plan() = default;
  Plan(const Plan&) = delete;  // the tracks point into the script and the stage
  Plan& operator=(const Plan&) = delete;
};

// `script` worked out on `stage` into `plan`. False when it cannot play (a figure the game lacks);
// `problems` also gets the warnings.
bool make_plan(Script script, Stage stage, Plan& plan, std::vector<Problem>& problems);

// How long a line of words stays up with no voice: a reader's time.
double reading_time(std::string_view text);
// Works out `ActorTrack::leaps` once everything else is laid.
void find_leaps(const Plan& plan, ActorTrack& actor);
// Words cut into what fits on a subtitle, at a sentence's end or a comma where there is one.
std::vector<std::string> subtitle_lines(std::string text);

inline constexpr double kMoveStart = 0.35;  // the longest start and stop of a move, s
// Where along a move of `length` that takes `seconds` a body is `t` into it: a gentle start and
// stop; `even`, one pace from its first moment to its last; `sudden`, only the stop is gentle.
double travelled(double length, double seconds, double t, Ease ease = Ease::gentle);
// Where a move is, `t` of the world's seconds into it.
Vec3 moved(const Move& m, double t);
// And how fast it goes, units a second.
Vec3 speed_of(const Move& m, double t);
// The point `s` along a way.
Vec3 along(const std::vector<Vec3>& way, const std::vector<double>& at, double s);
// Which way a move is going, `t` into it: over a stretch of it, so corners are leant into.
double heading_along(const Move& m, double t);

}  // namespace ge::movie
