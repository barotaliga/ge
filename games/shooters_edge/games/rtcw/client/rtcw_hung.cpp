// See rtcw_hung.hpp.
//
// ge:summary Things of a Wolfenstein level that hang on another's tag, placed where it stands now
// ge:keywords rtcw rtcw_hung tag attach hung wheel saw-blade train part client
// ge:skill shooter morph
// ge:test tests/rtcw_hung_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_hung.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "core/libm/libm.hpp"
#include "gen3/lod_model.hpp"
#include "gen3/text.hpp"
#include "morph/tags.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
namespace g3 = ge::gen3;

std::vector<RtcwHung> rtcw_hung_list(std::span<const std::string> texts, gc::RtcwRelease release) {
  const auto first = static_cast<size_t>(
      release == gc::RtcwRelease::kSingle ? kRtcwTextHung : gc::rtcw_mp_text(kRtcwTextHung));
  std::vector<RtcwHung> out;
  for (size_t n = first; n <= first + size_t{kRtcwMostHung} && n < texts.size(); ++n) {
    const std::vector<std::string_view> words = g3::split_words(texts[n]);
    if (words.size() < 3) continue;
    out.push_back({.entity = g3::read_int(words[0]),
                   .on = g3::read_int(words[1]),
                   .tag = std::string(words[2])});
  }
  return out;
}

bool RtcwTagModels::find(const std::string& model, const std::string& tag, const RtcwPosed& at,
                         ge::morph::TagPose* out) {
  const std::scoped_lock lock(one_at_a_time_);
  auto it = read_.find(model);
  if (it == read_.end()) {
    const g3::LodFind bytes = [this](const std::string& name,
                                     std::vector<uint8_t>& store) -> std::span<const uint8_t> {
      std::string text;
      if (!open_ || !open_(name, text)) return {};
      store.assign(text.begin(), text.end());
      return store;
    };
    g3::LodModel read;
    std::string why;
    it = read_.emplace(model, nullptr).first;
    if (g3::open_lod_model(bytes, model, read, why, {.compressed_first = true}))
      it->second = std::make_unique<ge::morph::Model>(std::move(read.levels.front()));
  }
  if (it->second == nullptr || it->second->frames.empty()) return false;
  const auto last = static_cast<int32_t>(it->second->frames.size()) - 1;
  return ge::morph::tag_between(*it->second, tag, std::clamp(at.frame, 0, last),
                                std::clamp(at.before, 0, last), at.part, out);
}

void rtcw_turn_of(const g3::FigureAxes& axes, float (&out)[3]) {
  constexpr double kDegrees = 57.29577951308232;
  namespace libm = ge::core::libm;
  const auto degrees = [](double y, double x) {
    return static_cast<float>(libm::atan2(y, x) * kDegrees);
  };
  const double fx = static_cast<double>(axes[0][0]), fy = static_cast<double>(axes[0][1]);
  out[0] = degrees(-static_cast<double>(axes[0][2]), std::sqrt(fx * fx + fy * fy));
  out[1] = degrees(fy, fx);
  out[2] = degrees(static_cast<double>(axes[1][2]), static_cast<double>(axes[2][2]));
}

void rtcw_hang_at(const ge::morph::TagPose& tag, const float (&own)[3], float (&origin)[3],
                  float (&angles)[3]) {
  const g3::FigureAxes turned = g3::figure_axes(angles);
  ge::morph::TagPose owner;
  for (size_t i = 0; i < 3; ++i) {
    owner.origin[i] = origin[i];
    for (size_t k = 0; k < 3; ++k) owner.axis[i][k] = turned[i][k];
  }
  const ge::morph::TagPose at = ge::morph::hung_on(owner, tag);
  g3::FigureAxes axes{};
  for (size_t i = 0; i < 3; ++i) {
    origin[i] = at.origin[i];
    for (size_t k = 0; k < 3; ++k) axes[i][k] = at.axis[i][k];
  }
  rtcw_turn_of(axes, angles);
  for (size_t i = 0; i < 3; ++i) angles[i] += own[i];
}

}  // namespace shooters_edge::client
