// THE HUB'S MOVIES (docs/hub.md § Movies): films in ONE folder, `hub_movies`, shown on pages of
// their own. A film is a movie maker's script or pack (`.ges`, `.gesz`; live_films.hpp), sent whole
// and drawn in the page by the game itself (film_page.hpp), or a finished video the browser plays.
// The folder is of no game and nor are its pages: no game switch is on them and no game's look.
//
// THE FOLDER is looked through again and again and read only. A film is its file, and what lies
// beside it under the same name:
//
//   night-watch.gesz        the film, drawn live (or night-watch.ges, with its files beside it)
//   night-watch.mp4         a video of it, or a film that is only a video (.mp4, .m4v, .mov, .webm)
//   night-watch-phone.mp4   the same video for what cannot play the first (any of the endings; also
//                           night-watch.webm beside night-watch.mp4)
//   night-watch.jpg         its poster (.jpg, .jpeg, .png); none: a moment of its video, or its
//   title night-watch.txt         its title on the first line, then words about it; none: the
//   film's own
//                           title, or its file name
//   night-watch.srt         its video's subtitles (.srt, .vtt), off until a viewer turns them on
//
// A file still being written is left for a later look: one changed in the last `settle_s` seconds,
// or an MP4 whose boxes do not end where the file does. What a browser cannot play (a film saved
// for a video editor) is left out and said once, with what to do; one that a phone cannot is shown
// and said once too.
//
// THE ANSWERS (`movies_answer`): /movies, /movie/<name>, /v1/movies, and the files under
// /movie-files/. Only names the last look found are answered, so no path reaches another file. A
// film is sent from the disk as it is read, and in the part asked for (`Range`), which is how a
// browser seeks and the only way a phone plays one at all.
//
// ge:summary The hub's movies: films in one folder, of no game, as pages, JSON and ranged files
// ge:keywords hub movies films hub_movies video poster subtitles srt vtt range-request 206 seek
// ge:keywords iphone mp4-probe movie-page machinima frag-movie byte-range
// ge:skill net
// ge:test tests/hub_movies_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "hub/api.hpp"
#include "hub/film_packs.hpp"
#include "hub/live_films.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

// What a film's file says of itself.
struct FilmProbe {
  bool whole = false;  // all of it is there (an MP4's boxes end with the file, its index read)
  std::string video, audio;   // "H.264", "HEVC", "AV1", "VP9", ...; "" not told
  bool plays = false;         // a browser of today plays it
  bool phone = false;         // ... and so does every phone: H.264 or HEVC, with AAC or silent
  int64_t duration_ms = -1;   // -1 not told
  int width = 0, height = 0;  // 0 not told
};
// The file at `path` (UTF-8) read by its ending: an MP4's index, a WebM's first bytes.
FilmProbe probe_film(const std::string& path);

struct MovieFile {
  std::string name;  // in the folder
  int64_t size = 0, time_s = 0;
  FilmProbe probe;
};

struct Movie {
  std::string name;  // the file's name without its ending: the page's address
  std::string title, about;
  int64_t time_s = 0;            // when its newest file was last written
  LiveFilm live;                 // drawn in the page (`live.file` "": it is only a video)
  std::vector<MovieFile> files;  // its videos, what every phone plays first
  std::string poster, words;     // the files' names ("" none)
};

struct Movies {
  std::string dir;  // "" none
  int64_t settle_s = 10;
  bool there = false;       // the folder exists (the pages' bar links Movies)
  std::vector<Movie> list;  // newest first
  // What a file was when it was last read, so it is read again only once it changes.
  struct Seen {
    int64_t size = -1, time_s = -1;
    FilmProbe probe;
    bool said = false;
  };
  std::map<std::string, Seen> seen;
  std::unique_ptr<FilmPacks> packs = std::make_unique<FilmPacks>();  // what its films draw from
  LiveFilms live;                 // `live.packs`: where a .ges film's pack is kept
  std::vector<std::string> said;  // lines for the operator, taken by the process
};

// A look through the folder; true when the list changed.
bool movies_scan(Movies& m, int64_t now_s);

// The part of a file a `Range` header asks for: the whole when it asks for none, for several or in
// words not known (200), `206` with the part, `416` when it starts past the end.
struct FilePart {
  int code = 200;
  int64_t at = 0, size = 0;
};
FilePart file_part(std::string_view range, int64_t size);

// What a request says beyond its path.
struct MovieAsk {
  std::string_view range, if_range;  // Range and If-Range
  std::string_view have;             // If-None-Match
};
// The answer to a path of the movies; false passes the path on. `site`: what a live film's page
// draws from.
bool movies_answer(const HubSpec& spec, const Movies* m, std::string_view target,
                   const MovieAsk& ask, const Site& site, Answer& out);

// SubRip subtitles as the WebVTT a browser reads; WebVTT is given back as it is.
std::string subtitles_vtt(std::string_view text);

}  // namespace ge::hub
