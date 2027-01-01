// THE MAPS' PICTURES for the menus (the picture behind a match's scores in DEMOS, behind a server's
// in JOIN A GAME): one the game's own program draws (`-mapstill`, map_still.hpp), started beside
// the window at the lowest priority the first time a map is looked at, and kept for good in
// `map-pictures` in the player's data folder. Until it is there, and where it can not be drawn, the
// small picture the game's packs keep of a map stands in (Quake III Arena's `levelshots`).
//
//   pictures.show_game(place, files);        // after every game switch
//   const ge::ui::Image* p = pictures.of("dm3");   // each frame it is wanted; null: not yet, none
//   pictures.frame(now, playing);            // once a frame
//
// Nothing is begun for a map only passed over (`kRestS`), nor while a match is played, and one map
// is drawn at a time. A map the game's files do not hold is asked for once. The file is named by
// the map and its size, so a changed map gets its own.
//
// A game with two programs (load_order.hpp's `two_programs`) plays with one's packs open; a map
// only the other's packs hold is found in those, opened the first time they are needed, so a list
// of servers shows the matches' maps while the campaign's packs are open.
//
// ge:summary A map's picture for the menus: drawn beside the window and kept, else the packs' own
// ge:keywords map-pictures map_pictures levelshot map-still menu-background picture-cache mapstill
// ge:keywords two-programs match-files has-map
// ge:skill shooter ui
// ge:test tests/shooters_edge_map_pictures_test.cpp
#pragma once

#include <filesystem>
#include <list>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/video_save.hpp"
#include "ui/image.hpp"

namespace shooters_edge::profiles {
struct GameProfile;
}

namespace shooters_edge::client {

// Whether `files` hold the game's `map`.
bool holds_map(const SearchPath& files, const profiles::GameProfile& game, const std::string& map);

class MapPictures {
 public:
  static constexpr double kRestS = 0.25;  // a map wanted this long is looked for, s
  static constexpr size_t kKept = 24;     // pictures held in memory
  static constexpr int kWidth = 960, kHeight = 540;

  MapPictures() = default;
  ~MapPictures() { stop(); }
  MapPictures(const MapPictures&) = delete;
  MapPictures& operator=(const MapPictures&) = delete;

  // The game whose maps are asked for: its files (they must outlive this), and what its program is
  // started with; `place.home` empty: nothing is drawn or kept.
  void show_game(VideoPlace place, const SearchPath& files);
  const ge::ui::Image* of(const std::string& map);
  void frame(double now, bool playing);
  bool idle() const { return pid_ == 0; }  // none is being drawn
  void stop();                             // the program drawing one, ended

  // Whether the packs a match is played with hold `map`: of a game with two programs the
  // multiplayer one's, whichever are open.
  bool match_holds(const std::string& map);
  // The packs' own small picture of a map only the other program's packs hold; null: there is none,
  // or the open packs hold the map.
  const ge::ui::Image* apart(const std::string& map);

  // Where a map's picture is kept; empty: the game's files hold no such map, or nothing is kept.
  std::filesystem::path file_of(const std::string& map);

 private:
  struct Known {
    std::string map;
    ge::ui::Image image;  // empty: there is none
    bool settled = true;  // false: the packs' own, until one is drawn
  };
  const Known* known(const std::string& map);
  // The other program's files, opened once; null: the game has one program, or they do not open.
  const SearchPath* other();
  // The files that hold `map`, the open ones first; null: none.
  const SearchPath* holder(const std::string& map);
  void keep(const std::string& map, ge::ui::Image image, bool settled = true);
  void settle(const std::string& map);  // no better one is coming
  bool read(const std::filesystem::path& file, const std::string& map);

  VideoPlace place_;
  const SearchPath* files_ = nullptr;
  std::optional<SearchPath> other_;  // the other program's; a folder of "": they did not open
  std::map<std::string, ge::ui::Image> apart_;  // `apart`'s, by map; empty: there is none
  std::list<Known> known_;                      // the last used first
  std::string wanted_;                          // since the last frame
  std::string resting_;                         // wanted since `since_`
  double since_ = 0, look_ = 0;
  long pid_ = 0;  // drawing `drawing_` into `file_`
  std::string drawing_;
  std::filesystem::path file_;
};

}  // namespace shooters_edge::client
