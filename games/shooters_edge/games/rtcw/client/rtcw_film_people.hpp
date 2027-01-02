// WHO A RETURN TO CASTLE WOLFENSTEIN FILM CAN SHOW, read from the packs: each figure's folder and
// dress, its clips and the script that plays them, and the weapons by the names a film says. Used
// by the game's own films (rtcw_film.cpp) and where its people are lent to another game's
// (rtcw_film_guests.cpp).
//
//   std::vector<FilmFigure> figures;
//   std::vector<std::vector<FilmClip>> clips;
//   read_rtcw_film_people(files, figures, clips);
//   const std::shared_ptr<const RtcwFilmPerson> p = rtcw_film_person("infantryss");
//
// - **Two programs**: the campaign's people by their folder's name, a match's by side and class.
//   `read_rtcw_film_people` reads both, the ones of the program not played from its own packs;
//   `each_rtcw_film_person` reads those one search path holds.
// - **Once**: what `read_rtcw_film_people` read is kept by name, since a film's scenes are put into
//   frames later without the packs.
//
// ge:summary Wolfenstein's people and weapons for films: folders, skins, clips, scripts, guns held
// ge:keywords rtcw film rtcw_film_person read_rtcw_film_people rtcw_film_weapon wolfanim
// ge:keywords skins movie cast
// ge:skill shooter replay
// ge:test tests/rtcw_film_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_table.hpp"

namespace shooters_edge::client {

struct RtcwFilmWeapon {
  const char* name;
  int32_t single, multi;  // 0: the release has none
  const char* sound;
  const char* lands = nullptr;
  float speed = 0;
  bool streams = false;    // it burns for as long as it is fired
  const char* flies = "";  // the model in the air, for another game's window
};
std::span<const RtcwFilmWeapon> rtcw_film_weapons();
const RtcwFilmWeapon* rtcw_film_weapon(std::string_view name);
int32_t rtcw_weapon_number(const RtcwFilmWeapon* w, ge::classic::RtcwRelease release);
// Whether `w` is a pistol: on guard it is held out at whatever is ahead, so who has not fired
// keeps it down.
bool rtcw_film_pistol(const RtcwFilmWeapon& w);

// What a film's figure is made of: its folder and dress, and how its body moves.
struct RtcwFilmPerson {
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;
  std::string model, skin, head;  // one nobody dresses wears these
  ge::classic::RtcwAnimTable table;
  ge::classic::RtcwAnimScript script;
  int32_t character = 0;               // the campaign's cast; 0: a player
  int idle = -1, walk = -1, run = -1;  // the clips the film's stage has it stand and go in
};

// What a body tells its script: what it holds and how it moves.
ge::classic::RtcwAnimNow rtcw_film_holding(ge::classic::RtcwRelease release, int32_t weapon,
                                           int movetype);

// What a figure holds when the film does not say, by its film name: what the campaign gives its
// kind, or what its side carries. "": its game shows it with empty hands (a creature, a villager).
std::string rtcw_film_holds(const RtcwFilmPerson& p);

// The paces of `p`, units a second.
struct RtcwFilmPace {
  float walk, run;
};
RtcwFilmPace rtcw_film_pace(const RtcwFilmPerson& p);
// What is heard as `p` is torn apart.
const char* rtcw_film_torn(const RtcwFilmPerson& p);
inline constexpr float kRtcwFilmEyes = 40;  // over a body's middle, units

// A name from a film's `skin` split: a body's, and a head's after a '/'; "": the figure's own.
struct RtcwFilmDress {
  std::string skin, head;
};
RtcwFilmDress rtcw_film_dress(const RtcwFilmPerson& p, const std::string& asked);

// Every figure `files` holds of the campaign's, or of a match's (`match`), by its film name.
using RtcwEachPerson =
    std::function<void(const std::string& name, std::shared_ptr<RtcwFilmPerson> p)>;
void each_rtcw_film_person(const ge::classic::content::SearchPath& files, bool match,
                           const RtcwEachPerson& each);

// The whole cast of the game's own films, kept by name for `rtcw_film_person`.
void read_rtcw_film_people(const ge::classic::content::SearchPath& files,
                           std::vector<FilmFigure>& figures,
                           std::vector<std::vector<FilmClip>>& clips);
// By the figure's name; null: none was read.
std::shared_ptr<const RtcwFilmPerson> rtcw_film_person(std::string_view name);

}  // namespace shooters_edge::client
