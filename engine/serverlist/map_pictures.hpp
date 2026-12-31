// PICTURES OF MAPS FOR A MENU, made beside the game and kept on disk: a server's or a recording's
// map behind its scores. A menu asks for one by name in every frame it wants it and gets it or
// nothing; asking never waits.
//
//   pictures.open(setup);
//   each frame:  pictures.frame(now_us, a_match_is_played);
//   drawing:     if (const ui::Image* p = pictures.want(map)) ui::draw_covering(out, window, *p);
//   closing:     pictures.close();
//
// ONE IS MADE at a time, by a program of the game's own (`start`) at the lowest priority, once its
// map was wanted for a short moment, and never while a match is played: one being made then is
// stopped, and made later.
//
// ON DISK FOR GOOD: `<map>-<bytes of its file>-v<version>.png`, so a changed map and a better way
// of drawing get new ones. It is written as `.part` and named once it is whole and reads. A damaged
// one is thrown away and made again.
//
// A MAP'S NAME COMES FROM A STRANGER: a file's name takes its letters and figures only.
//
// ge:summary Maps' pictures for menus: made one at a time beside the game, kept on disk and held
// ge:keywords map-pictures levelshot preview thumbnail map-picture-cache low-priority side-process
// ge:keywords lru stand-in server-look scores-backdrop
// ge:skill net ui
// ge:test tests/serverlist_map_pictures_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "ui/image.hpp"

namespace ge::serverlist {

struct MapPicturesSetup {
  std::string folder;  // made when the first is
  int version = 1;     // raised when they are drawn a better way
  // The map's file in bytes, -1 when the player lacks it. Asked once a map.
  std::function<int64_t(const std::string& map)> map_bytes;
  // The small picture the game's own files hold, till the real one is there. May be null.
  std::function<std::optional<ui::Image>(const std::string& map)> stand_in;
  std::function<std::optional<ui::Image>(std::span<const uint8_t> file)> read;  // damaged: none
  // Starts the program that draws `map` into the file `out`, at a low priority: its number, 0 when
  // it could not. `server::spawn_detached` with `idle`, `process_alive` and `process_stop` do.
  std::function<long(const std::string& map, const std::string& out)> start;
  std::function<bool(long job)> running;
  std::function<void(long job)> stop;
  size_t held = 6;                // in memory; the least recently wanted leaves first
  int64_t moment_us = 350'000;    // wanted this long before one is made
  int64_t most_us = 120'000'000;  // one that takes longer is given up
};

class MapPictures {
 public:
  MapPictures() = default;
  ~MapPictures() { close(); }
  MapPictures(const MapPictures&) = delete;
  MapPictures& operator=(const MapPictures&) = delete;

  void open(MapPicturesSetup setup);  // another game: what was being made is ended
  void close();
  // `map`'s picture, or its stand-in, or null. Good until the next `frame`.
  const ui::Image* want(std::string_view map);
  void frame(int64_t now_us, bool playing);
  bool making() const { return job_ != 0; }
  // Its file's name, without the folder; "" for a map with no name a file can take.
  static std::string file_name(std::string_view map, int64_t bytes, int version);

 private:
  struct Known {
    int64_t bytes = -2;   // -2: not asked yet
    bool none = false;    // can't be made
    bool looked = false;  // for its file
  };
  struct Held {
    std::string map;
    ui::Image image;
    bool real = false;
  };
  Held* held(std::string_view map);
  void hold(const std::string& map, ui::Image image, bool real);
  bool load(const std::string& map, Known& k);
  void end_job();
  void finish_job();
  std::string path(const std::string& map, const Known& k) const;

  MapPicturesSetup setup_;
  std::map<std::string, Known, std::less<>> known_;
  std::list<Held> held_;  // the last wanted first
  std::string wanted_;    // this frame's last asked for
  std::string lingers_;   // wanted since `since_us_`
  int64_t since_us_ = 0;
  long job_ = 0;
  std::string making_;
  int64_t started_us_ = 0;
};

}  // namespace ge::serverlist
