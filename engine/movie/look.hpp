// THE SETTINGS A FILM IS SEEN WITH (docs/movies.md § Its look): config files and single settings,
// for the whole film and over that for a scene, in force while the film is up and no longer.
//
//   config night.cfg            above the scenes: the whole film
//   set r_quality 8
//   scene "Ten years before"
//     config old.cfg            this scene only
//
// A film may be someone else's, so its config is read as a list of settings, never run: a line is
// `name value`, `set name value` or `exec another.cfg` of the film's own. Only settings of the
// picture and the sound are taken (`allows`), none a server or the program holds; a command, a
// bind, an alias or any other setting is left out and named (`refused`), so a player's whole
// config can be given and does only what it should.
//
// THE PLAYER'S OWN come back when the film ends however it ends, and are never saved over while
// they are out (console/settings_loan.hpp): a game that dies in the middle has them as they were.
//
// ge:summary A film's config files: picture and sound settings per film and scene, then given back
// ge:keywords movie config cfg look settings scene film-look flashback refused allowlist untrusted
// ge:skill movie console
// ge:test tests/movie_look_test.cpp
#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "console/settings_loan.hpp"
#include "movie/script.hpp"
#include "movie/soundtrack.hpp"

namespace ge::movie {

using Allows = std::function<bool(const console::Cvar&)>;
// The engine's own answer: the renderer's settings, the view's, and how loud things are.
bool looks_only(const console::Cvar& v);

// The config files another one takes in with `exec`.
std::vector<std::string> configs_in(std::string_view text);

class FilmLook {
 public:
  explicit FilmLook(console::Console& console, Allows allows = {});

  // The film's files read. What cannot be used is in `refused`, a line a file.
  void prepare(const Script& script, const ReadFile& read);
  // The settings of the film and of its scene `scene` (from 0) in force; again for another scene.
  void wear(size_t scene);
  // The player's own back.
  void take_off();

  const std::vector<std::string>& refused() const { return refused_; }

 private:
  using Settings = std::map<std::string, std::string>;
  void add(const std::vector<LookLine>& lines, const ReadFile& read, Settings& to);
  void read_config(const std::string& file, int line, const ReadFile& read, int depth,
                   Settings& to);
  // "" when it is taken, else the name to be told.
  std::string take(std::string_view name, std::string_view value, Settings& to) const;

  console::Console& console_;
  Allows allows_;
  console::SettingsLoan loan_;
  std::vector<Settings> scenes_;  // each with the film's own under it
  Settings worn_, own_;           // what is set now; the player's value of all that ever was
  std::vector<std::string> refused_;
};

}  // namespace ge::movie
