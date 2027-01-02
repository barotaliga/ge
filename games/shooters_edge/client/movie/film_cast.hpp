// WHO AND WHAT A FILM MADE IN A GAME CAN SHOW (docs/movies.md § What a game hands in): the game's
// own table, filled by its client module (`ClientModule::film_cast`): its players and monsters
// with how fast each walks and runs, what they can hold and fire, and what the game shows at a
// place. Their animations are not in it: they are read off the models' own frame names
// (`film_clips`).
//
// ge:summary A game's table of figures, weapons and effects for films, and clips off frame names
// ge:keywords film cast movie figures monsters weapons effects film_cast film_clips frame-names
// ge:keywords animation machinima
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "morph/model.hpp"
#include "movie/stage.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

inline constexpr double kFilmFrameS = 0.1;  // both classic families show a pose this long

struct FilmFigure {
  std::string name{};   // as a film says it
  std::string home{};   // another game's: its id (film_guests.hpp); "": the played one's
  std::string model{};  // its file
  bool player = false;
  float walk = 90, run = 220;             // units a second
  float walk_frame = -1, run_frame = -1;  // a frame of that clip; -1: the clip of that name
  float attack_frame = -1;                // the same of what it does as it fires
  float eyes = 22;                        // over its place as it stands, units: its face
  int skin = 0;
  std::string idle{};  // the clip it stands in; "": the first `stand`
  // A player's: what he holds when the film does not say (his game's first weapon). With `nothing`
  // the clips he stands and runs in with his arms down ("": as armed), or that they are let
  // down whatever the clip (figures/moved_face.hpp, with_arms_hung).
  std::string holds{};
  std::string empty_stands{}, empty_runs{};
  bool arms_hang = false;
  bool upper_free = false;  // its body does one thing while its legs do another
  // How it can die (read_cast fills both, or the game's own `read`): as a limp body, its bones
  // known (corpse marks); blown to pieces.
  bool limp = false, gibs = false;
  bool face = false;  // its face is marked (client/figures/front_face.hpp): it can move
  ge::shooter::Vec3f lo{-16, -16, -24}, hi{16, 16, 32};  // its box: where its pieces start
  const char* torn = nullptr;                            // heard as it is blown to pieces
};

// One of the pieces a figure comes apart into, as its game throws it.
struct FilmPiece {
  std::string model{};
  int bits = 0;                                     // its effect bits
  ge::shooter::Vec3f offset{}, velocity{}, spin{};  // from its place; degrees a second
  bool bounces = false;                             // else it lies where it lands
};

// Where a figure's face is over its place, units. Measured on the model as it stands: a body's box
// says nothing of one that stoops, lies or goes on four legs.
struct FilmFace {
  std::string_view figure;
  float eyes;
};
// Its face in `faces`, else `other`.
float film_eyes(std::span<const FilmFace> faces, std::string_view figure, float other);

// One thrown by hand: how long after the thrower begins it leaves him, and from where (ahead, to
// his left and up from his place, units).
struct FilmThrow {
  double at_s = 0;
  ge::shooter::Vec3f from{};
};

// Something fired from the hand.
struct FilmShot {
  std::string name{};     // as `holds` says it
  std::string home{};     // as a figure's
  std::string carried{};  // the model of it in a figure's hand, as the server lists it; "": none
  // In the first family's hands the weapon's place on the visible weapons' list (`kFixedVweps`); 0:
  // none of them.
  int vwep = 0;
  std::string clip{};  // what a player does as it fires; "": the first of those it has
  // The clips he stands and runs in with it, by their first letters; "": his figure's.
  std::string stands{}, runs{};
  std::string missile{};  // the model that flies; "": it lands at once
  float speed = 1000;
  int bits = 0;  // the missile's effect bits
  DemoEffect lands{};
  bool beam = false;            // `lands` is drawn from the hand to where it lands
  const char* sound = nullptr;  // files under the sounds' folder
  const char* lands_sound = nullptr;
  std::vector<FilmThrow> thrown{};  // by hand, each in its turn; none: from a gun at the chest
  // Seen from behind it, for a held model whose frames its rules play: a shot's first and last, and
  // the last of the idle run after them. -1: the model has a clip of its own for a shot.
  int hand_first = -1, hand_last = -1, hand_idle = -1;
};

// Something shown at a place, or (with a `missile`) flying from one to another.
struct FilmEffect {
  std::string name{};
  std::string home{};  // as a figure's
  double seconds = 1;
  float speed = 0;
  std::string missile{};
  int bits = 0;
  DemoEffect shows{};
  const char* sound = nullptr;
};

// A run of a model's frames.
struct FilmClip {
  std::string name{};
  int first = 0, count = 1;
  double seconds = -1;  // -1: `kFilmFrameS` a frame
  bool loops = false;
};

// A figure of the film's at a moment, in the map's axes and degrees.
struct FilmBody {
  int id = 0;    // its own number, the same all through the film
  int slot = 0;  // its place among the players shown
  const FilmFigure* figure = nullptr;
  int model = 0;  // with no figure: its place among the level's models
  std::string name{}, skin{}, colours{};
  ge::shooter::Vec3f origin{}, velocity{};
  float yaw = 0, look_yaw = 0, look_pitch = 0;  // the look's pitch up from level
  int legs = -1, upper = -1;                    // its clips
  double upper_s = 0;                           // into the upper's
  ToldDeath death{};                            // dead as a limp body or in pieces
  std::shared_ptr<const MovedBody> moved{};     // its face and limbs where the film moves them
  bool moving = false;
  const FilmShot* held = nullptr;
  double fired_s = -1;  // since its last shot; -1: none
  int fires = 0;        // shots so far
};

// A shot or an effect of the film's that has begun.
struct FilmShown {
  const FilmShot* shot = nullptr;
  const FilmEffect* effect = nullptr;
  int id = 0, by = -1;  // its own number; the figure whose shot it is
  ge::shooter::Vec3f from{}, to{};
  double age_s = 0, flight_s = 0;  // since it began; until it lands
  bool landed_new = false;         // it landed since the picture before
  // While it flies: where it is on its way, however that bends, and its speed there.
  ge::shooter::Vec3f at{}, vel{};
};

struct FilmScene {
  double t = 0;
  bool bare = false;  // nothing of the level's own is there: a page of the film
  int eyes = -1;      // the body whose eyes the picture is seen through
  std::vector<FilmBody> bodies;
  std::vector<FilmShown> shown;
};

// A part of a figure as a game's own scene draws it, told as numbers (movie_trace.hpp).
struct FilmPart {
  // A missile begins with its entity ("#12 shot"), by which the trace knows where it trails.
  std::string name{}, model{}, animation{};
  ge::shooter::Vec3f origin{}, angles{};  // units; pitch down, yaw, roll, degrees
  int frame = 0, last_frame = 0;
  double mix = 0;        // how much of `last_frame` is still in it
  bool carried = false;  // it stands on another part, which does the walking
  bool moved = false;    // the game put it somewhere at once since the picture before
};

// Another game's half of a film's cast.
struct FilmGuest {
  std::string home{};
  std::vector<FilmPiece> (*pieces)(const FilmFigure& figure, uint32_t seed) = nullptr;
};

struct FilmCast {
  std::vector<FilmGuest> guests;
  std::vector<FilmFigure> figures;
  std::vector<FilmShot> shots;
  std::vector<FilmEffect> effects;
  // A game whose figures are more than one model with a frame each hands in all of it: the
  // figures its files hold with their clips, and the film's scene put into a frame of its own.
  void (*read)(const ge::classic::content::SearchPath& files, std::vector<FilmFigure>& figures,
               std::vector<std::vector<FilmClip>>& clips) = nullptr;
  void (*put)(const FilmScene& scene, DemoState& frame) = nullptr;
  // And the same figures as another game's window shows them: each one model with its clips
  // (ClientModule::open_guest makes it). Null: none of them leaves home.
  void (*lend)(const ge::classic::content::SearchPath& files, std::vector<FilmFigure>& figures,
               std::vector<std::vector<FilmClip>>& clips) = nullptr;
  // What `figure` is blown into, the chances drawn from `seed`; none: it never is.
  std::vector<FilmPiece> (*pieces)(const FilmFigure& figure, uint32_t seed) = nullptr;
  // Whether `model` lies about for a player to take: the map's own is gone once one of the film's
  // has walked over it.
  bool (*taken)(std::string_view model) = nullptr;
  // Whoever recorded the match shown as everyone else is: the camera is nobody's eyes.
  void (*outside)(DemoState& frame) = nullptr;
  // The player in `slot` turned to look so (degrees, the pitch down), in its own scene of the
  // frame.
  void (*face)(DemoState& frame, int slot, const ge::shooter::Vec3f& look) = nullptr;
  // The player in `slot` with his face and limbs as the film has them, in its own scene.
  void (*moved)(DemoState& frame, int slot,
                const std::shared_ptr<const MovedBody>& moved) = nullptr;
  // The figures and shots of `frame` its own scene draws, for a trace; asked in rising time.
  // `memory`: what it keeps from one to the next, empty after a cut.
  void (*tell)(const DemoState& frame, const ge::classic::content::SearchPath& files,
               std::shared_ptr<void>& memory, std::vector<FilmPart>& out) = nullptr;

  // By the whole name, else the first game's that has it after its own word ("chthon" is
  // "quake:chthon"). `home`: whose hand holds it, whose things are looked through first.
  const FilmFigure* figure(std::string_view name) const;
  const FilmShot* shot(std::string_view name, std::string_view home = {}) const;
  const FilmEffect* effect(std::string_view name) const;
  // What `figure` is blown into, by its own game; empty: nothing.
  std::vector<FilmPiece> blown(const FilmFigure& figure, uint32_t seed) const;
};

// The model's animations: frames in a row named alike and counted up ("run1".."run8" is `run`;
// "pain101".."pain104" is `pain1`). A name met again gets a number: `attack_2`.
std::vector<FilmClip> film_clips(const ge::morph::Model& model);
// The place in `clips` of the one `frame` is in, or of the first whose name begins with `named`;
// -1: none.
int film_clip(const std::vector<FilmClip>& clips, float frame, std::string_view named);
// Whether a clip so named is a death.
bool death_clip(std::string_view name);
// The figure as the film's stage has it.
ge::movie::Figure film_figure(const FilmFigure& f, const std::vector<FilmClip>& clips);

}  // namespace shooters_edge::client
