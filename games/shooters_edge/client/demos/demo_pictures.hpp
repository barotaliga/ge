// PICTURES OF A DEMO'S INTERMISSIONS: the map from its intermission view with the match's scores
// over it, as DEMOS shows them (SPACE), one picture for every match a demo holds; for one demo, or
// for every demo in a folder and all below it. `-demopictures <demo|folder>` makes them with no
// window (`demo_pictures_main`), and the player's CLI's `demos pictures` runs that.
//
// - **The matches** are the demo's metadata's (demo_metadata.hpp): a demo that stops before its
//   match ends has the scores as they stood then.
// - **The view** is the map's still (content/map_still.hpp), drawn once a map.
// - **The board** is the game's own scoreboard (menu/recorded_board.hpp); of a match with more
//   players than that has lines for, the one it lays out for a server's record (hud/hub_board.hpp).
// - **The file** stands beside its demo under its whole name: `duel.mvd.jpg`, `night.mvd-1.jpg` and
//   on for several matches; in another folder (`--out=`) under the same sub-folders. A picture that
//   is there already is left alone unless asked for again.
//
// ge:summary Pictures of a demo's matches: the map's intermission view with the final scores
// ge:keywords demo-pictures demopictures intermission-picture scoreboard match-picture result
// ge:keywords pictures_asked picture_file read_pictured demo_pictures_main
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_pictures_test.cpp
#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "replay/library_rows.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/hud/board_draw.hpp"
#include "ui/image.hpp"

namespace ge::console {
class Console;
}
namespace ge::classic::look {
struct Picture;
}

namespace shooters_edge::client {

struct Args;
struct BaseGame;
struct GameAdapter;

// A demo pictures are asked of, and what their files are called before a number and the ending.
struct PicturedDemo {
  std::filesystem::path demo, stem;
};
// The demo `from`, or every demo in the folder `from` and below it, by name. `out`: the folder the
// pictures go in ("": beside each demo). False with the reason when there is no such file or
// folder.
bool pictures_asked(const std::filesystem::path& from, const std::filesystem::path& out,
                    std::vector<PicturedDemo>& asked, std::string& error);
// The picture of match `n` (from 0) of `of`; `ending`: ".jpg".
std::filesystem::path picture_file(const PicturedDemo& of, size_t n, size_t of_matches,
                                   std::string_view ending);

// Every match in the demo at `demo` with its scores, names as the game writes them. False with
// the reason when it is no recording of a game this build plays, or holds no match.
bool read_pictured(const std::filesystem::path& demo,
                   std::vector<ge::replay::RecordingFacts>& matches, std::string& error);

// What a game's boards are drawn with, read once from its files (which must outlive it).
class MatchBoards {
 public:
  MatchBoards(const GameAdapter& game, const SearchPath& files);
  // The scores of `f` over `picture`. False with nothing drawn: nobody played.
  bool draw(const ge::replay::RecordingFacts& f, ge::ui::Image& picture) const;

 private:
  ClassicPictures pictures_;
  std::shared_ptr<const void> look_;
  const menu::ClassicArt* art_ = nullptr;  // null: the game's menu lends no board
  BoardPack pack_;
};

// `-demopictures`: 0, or 2 when nothing could be made, with the reason on the error log. `base`
// names the installs of the other games whose demos are met.
// `-embed`: the pictures put inside the recordings instead, with their best moments
// (demo_own_pictures.hpp), in the look `console` and `look` give a video.
int demo_pictures_main(const Args& args, const SearchPath& files, const BaseGame& base,
                       ge::console::Console* console = nullptr,
                       const ge::classic::look::Picture* look = nullptr);

}  // namespace shooters_edge::client
