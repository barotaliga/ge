// The movie group's rows and bodies (movie.hpp).
//
// ge:summary The movie guide, check, show and pack rows over engine/movie's reader and packer
// ge:keywords toolkit movie movie_rows guide check show pack problems
// ge:skill agent-interface movie
// ge:test tests/toolkit_movie_test.cpp
#include "cli/toolkit/movie.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "movie/pack.hpp"
#include "movie/script.hpp"

namespace ge::toolkit {
namespace {

namespace fs = std::filesystem;

fs::path path_of(const std::string& s) { return {std::u8string(s.begin(), s.end())}; }

// The film at `path`, its bad lines as findings; false when it does not open or read.
bool read(const Call& call, movie::FilmFiles& film, movie::Script& script, Outcome& o) {
  const std::string& path = call.words[0];
  std::string error;
  if (!film.open(path_of(path), error)) {
    o.findings.push_back({Severity::error, error, path, "name a .ges or a .gesz"});
    return false;
  }
  std::vector<movie::Problem> problems;
  bool ok = movie::read_script(film.text(), script, problems);
  if (ok && script.shaped) {
    movie::Script upright;
    ok = movie::read_script(film.text(), upright, problems, true);
  }
  for (const movie::Problem& p : problems)
    o.findings.push_back({p.warning ? Severity::warn : Severity::error, p.what,
                          path + ":" + std::to_string(p.line),
                          "every line a film may have: " + call.program + " movie guide"});
  return ok;
}

void own_files(const std::vector<std::string>& files, const std::string& path, Outcome& o) {
  for (const std::string& f : files)
    o.findings.push_back({Severity::note, f + " is not beside the film: the game must have it",
                          path, "put it in the film's folder if it is the film's own"});
}

Outcome run_check(const Call& call) {
  Outcome o;
  movie::FilmFiles film;
  movie::Script s;
  if (!read(call, film, s, o)) return o;
  std::vector<std::string> missing = movie::files_of(s);
  std::erase_if(missing, [&](const std::string& f) { return film.has(f); });
  own_files(missing, call.words[0], o);
  const movie::PackCheck pack = film.check();
  for (const std::string& f : pack.damaged)
    o.findings.push_back({Severity::error, f + " in the pack is damaged", call.words[0],
                          "pack the film again from its folder, or get the pack again"});
  for (const std::string& f : pack.missing)
    o.findings.push_back({Severity::error, f + " is missing from the pack", call.words[0],
                          "pack the film again from its folder, or get the pack again"});
  o.summary = "it reads: " + std::to_string(s.scenes.size()) + " scenes, " +
              std::to_string(s.cameras.size()) + " cameras, " + std::to_string(s.actors.size()) +
              " actors and props";
  o.next = "play it in the game: movie_play " + film.name();
  return o;
}

Outcome run_show(const Call& call) {
  Outcome o;
  movie::FilmFiles film;
  movie::Script s;
  if (!read(call, film, s, o)) return o;
  const auto line = [&](const std::string& head, const std::string& text) {
    if (!text.empty()) o.text += head + ": " + text + "\n";
  };
  line("film", s.title);
  line("by", s.by);
  line("game", s.game);
  line("map", s.map);
  for (const movie::DemoLine& d : s.demos) line("demo " + d.name, d.file);
  for (const movie::FontLine& f : s.fonts) line("font " + f.name, f.file);
  for (const movie::CameraLine& c : s.cameras) line("camera", c.name);
  for (const movie::ActorLine& a : s.actors)
    line(a.prop ? "prop" : "actor", a.name + " (" + a.figure + a.model + a.player + ")");
  for (const movie::SceneLines& c : s.scenes)
    line(std::string(c.page ? "page" : "scene") + ", line " + std::to_string(c.line),
         c.name + (c.demo.empty() ? "" : " from " + c.demo) + ", " +
             std::to_string(c.directions.size()) + " directions");
  for (const std::string& f : movie::files_of(s))
    line(film.has(f) ? "file" : "file of the game's", f);
  o.summary = film.name() + (film.packed() ? ", packed" : "");
  return o;
}

Outcome run_pack(const Call& call) {
  Outcome o;
  const fs::path from = path_of(call.words[0]);
  fs::path to = from;
  if (call.words.size() > 1)
    to = path_of(call.words[1]);
  else
    to.replace_extension(path_of(std::string(movie::kPackEnding)));
  movie::Packed p;
  std::string error;
  if (!movie::pack_film(from, to, p, error)) {
    o.findings.push_back(
        {Severity::error, error, call.words[0], call.program + " movie check " + call.words[0]});
    return o;
  }
  own_files(p.own_files, call.words[0], o);
  const auto u8 = to.u8string();
  o.written.emplace_back(u8.begin(), u8.end());
  for (const std::string& f : p.files) o.text += f + "\n";
  o.summary = std::to_string(p.files.size()) + " files, " + std::to_string(p.bytes) + " bytes";
  return o;
}

// The guide for whoever writes films: the skill a game repository gets, for a player's agent.
Outcome run_guide(const Call&) {
  Outcome o;
  o.text = movie::film_guide();
  o.summary = "how a film is made, from nothing to the video: every word of a .ges file";
  return o;
}

constexpr Row kRows[] = {
    {"movie guide",
     "",
     0,
     0,
     "see",
     "how to make a film in the game, and every word its file may have: a skill for a player's "
     "agent",
     {},
     "movie guide",
     "ge",
     run_guide},
    {"movie check",
     "<film>",
     1,
     1,
     "build",
     "read a film's text file and name every line that does not read, the files it wants that are "
     "not beside it, and a pack's files that are damaged or missing",
     {},
     "movie check night.ges",
     "ge",
     run_check},
    {"movie show",
     "<film>",
     1,
     1,
     "see",
     "a film's scenes, cameras, actors and files",
     {},
     "movie show night.gesz",
     "ge",
     run_show},
    {"movie pack",
     "<film> [<out>]",
     1,
     2,
     "build",
     "the film with its voices, music, models, recordings and configs as one .gesz to pass on",
     {},
     "movie pack night.ges",
     "ge",
     run_pack},
};

}  // namespace

std::span<const Row> movie_rows() { return kRows; }

}  // namespace ge::toolkit
