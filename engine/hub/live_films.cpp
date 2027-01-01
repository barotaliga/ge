// The hub's films found and packed (live_films.hpp).
//
// ge:summary The hub's .ges and .gesz films looked for, stamped, read and packed
// ge:keywords hub movies films ges gesz live_films stamp pack_film
// ge:skill net movie
// ge:test tests/hub_live_films_test.cpp
#include "hub/live_films.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "mod/sha256.hpp"
#include "movie/pack.hpp"
#include "movie/script.hpp"

namespace ge::hub {
namespace {

namespace fs = std::filesystem;

fs::path path_of(const std::string& s) { return {std::u8string(s.begin(), s.end())}; }
std::string utf8(const fs::path& p) {
  const auto s = p.u8string();
  return {s.begin(), s.end()};
}

struct Stamp {
  std::string words;
  int64_t newest_s = 0;
};
Stamp stamp_of(const fs::path& dir, const std::string& name,
               const std::vector<std::string>& beside) {
  Stamp out;
  const auto add = [&](const std::string& file) {
    std::error_code ec;
    const fs::path p = dir / path_of(file);
    const auto size = fs::file_size(p, ec);
    const auto time = ec ? fs::file_time_type{} : fs::last_write_time(p, ec);
    if (ec) {  // not there, or the game's own
      out.words += file + "\n";
      return;
    }
    const int64_t at =
        std::chrono::duration_cast<std::chrono::seconds>(
            (time - fs::file_time_type::clock::now() + std::chrono::system_clock::now())
                .time_since_epoch() +
            std::chrono::milliseconds(500))
            .count();
    out.words += file + " " + std::to_string(size) + " " +
                 std::to_string(static_cast<long long>(time.time_since_epoch().count())) + "\n";
    out.newest_s = std::max(out.newest_s, at);
  };
  add(name);
  for (const std::string& f : beside) add(f);
  return out;
}

// The film of `dir`/`name` read, and packed when it is a .ges. False with the reason.
bool read_film(const LiveFilms& l, const fs::path& dir, const std::string& name,
               const std::string& stem, LiveFilms::Seen& s, std::string& error) {
  const fs::path source = dir / path_of(name);
  movie::FilmFiles film;
  if (!film.open(source, error)) return false;
  movie::Script script;
  std::vector<movie::Problem> problems;
  if (!movie::read_script(film.text(), script, problems)) {
    for (const movie::Problem& p : problems) {
      if (p.warning) continue;
      error = "line " + std::to_string(p.line) + ": " + p.what;
      break;
    }
    return false;
  }
  fs::path pack = source;
  s.beside.clear();
  if (!film.packed()) {
    if (l.packs.empty()) {
      error =
          "a hub with no archive keeps no pack of it; pack it (ge movie pack), or give the "
          "hub --archive=<dir>";
      return false;
    }
    std::error_code ec;
    fs::create_directories(path_of(l.packs), ec);
    pack = path_of(l.packs) / path_of(stem + std::string(movie::kPackEnding));
    fs::path part = pack;
    part += ".part";  // a reader of the old pack keeps it whole
    movie::Packed packed;
    if (!movie::pack_film(source, part, packed, error)) return false;
    fs::rename(part, pack, ec);
    if (ec) {
      error = "its pack could not be written to " + l.packs;
      return false;
    }
    s.beside = std::move(packed.files);
    s.beside.insert(s.beside.end(), packed.own_files.begin(), packed.own_files.end());
    std::erase(s.beside, name);
  }
  std::error_code ec;
  LiveFilm f;
  f.file = utf8(pack);
  f.source = name;
  f.size = static_cast<int64_t>(fs::file_size(pack, ec));
  f.sha = mod::sha256_file(pack).value_or("");
  if (ec || f.sha.empty()) {
    error = "its pack could not be read";
    return false;
  }
  f.title = script.title;
  f.by = script.by;
  f.game = script.game;
  f.map = script.map;
  s.film = std::move(f);
  return true;
}

}  // namespace

std::map<std::string, LiveFilm> live_films(LiveFilms& l, const fs::path& dir,
                                           const std::vector<std::string>& names, int64_t settle_s,
                                           int64_t now_s, std::vector<std::string>& said) {
  std::map<std::string, LiveFilm> out;
  std::map<std::string, LiveFilms::Seen> seen;
  for (const std::string& name : names) {
    const std::string stem = name.substr(0, name.rfind('.'));
    LiveFilms::Seen s;
    if (const auto was = l.seen.find(name); was != l.seen.end()) s = was->second;
    Stamp now = stamp_of(dir, name, s.beside);
    if (s.stamp != now.words && now_s - now.newest_s >= settle_s) {
      s.film = {};
      std::string error;
      if (!read_film(l, dir, name, stem, s, error))
        said.push_back(std::string("movies: ").append(name).append(" is left out: ").append(error));
      now = stamp_of(dir, name, s.beside);  // of the files it names now
      s.stamp = now.words;
      s.film.time_s = now.newest_s;
    }
    if (!s.film.file.empty()) {
      LiveFilm& kept = out[stem];
      if (kept.file.empty() || s.film.time_s > kept.time_s) kept = s.film;
    }
    if (!s.stamp.empty()) seen[name] = std::move(s);
  }
  l.seen = std::move(seen);
  return out;
}

}  // namespace ge::hub
