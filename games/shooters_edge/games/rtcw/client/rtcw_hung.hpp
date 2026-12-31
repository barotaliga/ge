// RtCW's things that hang on another's tag: a truck's wheels, a saw's blade, the fire of an
// engine. The game tells an entity by its flag, and once a level, in a text of its own, which
// thing it hangs on and by which tag of that thing's model.
//
// A hung thing stands where the tag is in the frame its owner is drawn at, turned by the tag's
// turn with its own added to it; one whose owner is not in the frame is not drawn. An owner may
// hang on another in its turn. A tag the model lacks leaves the thing at its owner's middle.
//
// ge:summary RtCW's hung things: which hangs on what, a model's tags read when first asked for
// ge:keywords hung attached tag wheel saw-blade truck train turret attach-to-tag tag-connect rtcw
// ge:skill shooter morph
// ge:test tests/rtcw_hung_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#include "gen3/figure.hpp"
#include "morph/model.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_sound_scripts.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

struct RtcwHung {
  int32_t entity = 0, on = 0;
  std::string tag;
};

// The texts that say it, by the campaign's numbers; the first is empty.
inline constexpr int32_t kRtcwTextHung = 1136, kRtcwMostHung = 32;

// A level's, from its texts as the release numbers them.
std::vector<RtcwHung> rtcw_hung_list(std::span<const std::string> texts,
                                     ge::classic::RtcwRelease release);

// A model between two of its frames: `part` of the way from `frame` back to `before`.
struct RtcwPosed {
  int32_t frame = 0, before = 0;
  float part = 0;
};

// The tags of the models things hang on, each file read once. Any thread may ask.
class RtcwTagModels {
 public:
  explicit RtcwTagModels(RtcwTextOpen open) : open_(std::move(open)) {}
  bool find(const std::string& model, const std::string& tag, const RtcwPosed& at,
            ge::morph::TagPose* out);

 private:
  RtcwTextOpen open_;
  std::mutex one_at_a_time_;
  std::map<std::string, std::unique_ptr<ge::morph::Model>> read_;  // null: none that reads
};

// The turn of `axes` about up, then left, then forward, in degrees.
void rtcw_turn_of(const ge::gen3::FigureAxes& axes, float (&out)[3]);

// Where what hangs on `tag` stands, its owner at `origin` turned by `angles`: both are written
// over; `own` is the hung thing's own turn.
void rtcw_hang_at(const ge::morph::TagPose& tag, const float (&own)[3], float (&origin)[3],
                  float (&angles)[3]);

}  // namespace shooters_edge::client
