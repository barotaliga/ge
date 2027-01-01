// A RECORDING'S OWN PICTURES: the small ones a `.ged` carries inside it
// (engine/replay/pictures.hpp) so DEMOS and a hub show a match with nothing drawn anew. Two kinds:
//
// - **The result**: the map's intermission view with the match's scores over it, one a match.
// - **Moments**: at most `kMomentsAMatch` of its best, by the shooter's own highlight rules
//   (demo_highlights.hpp), seen through the eyes of whoever's moment it was, at the instant its
//   victim can be seen (demo_moment_sight.hpp; a moment with none in view has no picture). A
//   recording of one player's view has that player's own moments alone.
//
// Both are DRAWN FROM THE FINISHED RECORDING (never off a screen somebody plays at), with no HUD,
// no chat and no words in the world's pictures: what is shown is what the recording holds.
//
// A SERIES (`.geds`) is not a file with pictures of its own: each recording in it gets its own, and
// the series is put together again around them, its words kept.
//
// The drawing comes in as `PictureHands`, so what is picked and where it goes is tried with no GPU.
//
// ge:summary The result and the best moments of a .ged or .geds picked, drawn and put inside it
// ge:keywords own-pictures embed pictures ged geds result-picture moments plan_pictures
// ge:keywords embed_pictures picture-hands thumbnail highlights
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_own_pictures_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "lab/raster.hpp"
#include "replay/highlights.hpp"
#include "replay/library_rows.hpp"
#include "replay/metadata.hpp"

namespace shooters_edge::client {

inline constexpr size_t kMomentsAMatch = 3;
inline constexpr double kMomentsApartS = 10;  // two nearer than this are one to look at

// A picture a recording is to have.
struct PlannedPicture {
  int match = 0;          // its place in the description's matches
  bool result = true;     // else a moment
  double at_s = 0;        // on the recording's timeline
  int slot = -1;          // a moment's: whose eyes
  std::string text = {};  // a moment's: "razor: 2 kills with one rocket"
};
// The pictures of a recording `told` describes, with `found` in it: each match's moments by their
// time, then its result.
std::vector<PlannedPicture> plan_pictures(const ge::replay::metadata::Demo& told,
                                          const ge::replay::Highlights& found);

struct PictureHands {
  // The moments worth a picture in the recording at `file`, each one's last beat the instant to
  // draw; none when it can't be drawn.
  std::function<ge::replay::Highlights(const std::filesystem::path& file,
                                       const ge::replay::RecordingFacts& facts)>
      find;
  // A match's scores over its map. False with the reason.
  std::function<bool(const ge::replay::RecordingFacts& facts, ge::lab::Picture& out,
                     std::string& error)>
      result;
  // A moment of the recording at `file`.
  std::function<bool(const std::filesystem::path& file, const ge::replay::RecordingFacts& facts,
                     const PlannedPicture& of, ge::lab::Picture& out, std::string& error)>
      moment;
};

struct EmbedResult {
  enum class State : uint8_t {
    made,     // `pictures` went in
    kept,     // it had some and `again` was not asked
    nothing,  // no match in it has anything to show
    other,    // no `.ged` or `.geds`: another program's format has no place for them
    failed,   // `why`
  } state = State::failed;
  size_t pictures = 0;
  std::string why;  // failed: the reason; else what was left out, "" nothing
};
// The pictures of the recording or series at `file` made and put inside it, the file changed in one
// step and its day left as it was. `again`: those it has made anew.
EmbedResult embed_pictures(const std::filesystem::path& file, bool again,
                           const PictureHands& hands);

}  // namespace shooters_edge::client
