// A download in words (download_words.hpp).
//
// ge:summary A joined server's file coming down, told in words
// ge:keywords download download_words readable_size time_left_words copied estimating
// ge:skill ui net
// ge:test tests/shooters_edge_download_words_test.cpp
#include "shooters_edge/client/join/download_words.hpp"

#include <string>

namespace shooters_edge::client {
namespace {

constexpr int64_t kKilo = 1024, kMega = kKilo * kKilo, kGiga = kMega * kKilo;
constexpr int64_t kEstimateFrom = 4 * kKilo;  // bytes come before a pace is told

// `value` of `unit` with two decimals cut, not rounded: `1.20 MB`.
std::string hundredths(int64_t value, int64_t unit, const char* name) {
  const int64_t whole = value / unit, part = (value % unit) * 100 / unit;
  return std::to_string(whole) + (part < 10 ? ".0" : ".") + std::to_string(part) + " " + name;
}
}  // namespace

std::string readable_size(int64_t bytes) {
  if (bytes > kGiga) return hundredths(bytes, kGiga, "GB");
  if (bytes > kMega) return hundredths(bytes, kMega, "MB");
  if (bytes > kKilo) return std::to_string(bytes / kKilo) + " KB";
  return std::to_string(bytes) + " bytes";
}

std::string time_left_words(int64_t seconds) {
  constexpr int64_t kMinute = 60, kHour = 60 * kMinute;
  if (seconds > kHour)
    return std::to_string(seconds / kHour) + " hr " + std::to_string(seconds % kHour / kMinute) +
           " min";
  if (seconds > kMinute)
    return std::to_string(seconds / kMinute) + " min " + std::to_string(seconds % kMinute) + " sec";
  return std::to_string(seconds) + " sec";
}

DownloadWords download_words(const JoinShown& shown) {
  DownloadWords out{
      .file = shown.file, .left = "estimating", .copied = readable_size(shown.got), .rate = {}};
  const bool sized = shown.size > 0;
  if (sized) {
    out.file += " (" + std::to_string(shown.got * 100 / shown.size) + "%)";
    out.copied += " of " + readable_size(shown.size);
  }
  out.copied = "(" + out.copied + " copied)";
  const auto whole_s = static_cast<int64_t>(shown.for_s);
  const int64_t came = shown.got - shown.held;  // since it started
  const int64_t rate = whole_s > 0 ? came / whole_s : 0;
  if (came < kEstimateFrom || rate <= 0) return out;
  out.rate = readable_size(rate) + "/Sec";
  if (shown.size >= kKilo) {
    // The whole file's time at this pace, less the share of it that came, in whole KB.
    const int64_t all_s = shown.size / rate;
    out.left = time_left_words(all_s - shown.got / kKilo * all_s / (shown.size / kKilo));
  }
  return out;
}

}  // namespace shooters_edge::client
