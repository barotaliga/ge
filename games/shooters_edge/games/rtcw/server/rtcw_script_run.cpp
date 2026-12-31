// Return to Castle Wolfenstein's level scripts run: the counters (rtcw_script_run.hpp).
//
// ge:summary Return to Castle Wolfenstein's script run: the accum counters
// ge:keywords rtcw accum counters abort_if bitset random
// ge:skill shooter quakec
// ge:test tests/rtcw_script_run_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_script_run.hpp"

#include "gen3/text.hpp"

namespace shooters_edge::server {

namespace rtcw_script_detail {

int32_t read_whole(std::string_view word) { return ge::gen3::read_int(word); }

}  // namespace rtcw_script_detail

using rtcw_script_detail::read_whole;

bool rtcw_script_accum(RtcwScriptCounters& counters, std::span<const std::string> words,
                       ge::core::Rng& rng, std::string& fault) {
  if (words.empty()) {
    fault = "accum without a counter";
    return false;
  }
  const int32_t index = read_whole(words[0]);
  if (index < 0 || index >= kRtcwScriptCounters) {
    fault = "the counter is outside 0 to 7";
    return false;
  }
  if (words.size() < 2) {
    fault = "accum without an op";
    return false;
  }
  if (words.size() < 3) {
    fault = "accum " + words[1] + " needs a number";
    return false;
  }
  const std::string_view op = words[1];
  const int32_t m = read_whole(words[2]);
  int32_t& c = counters[static_cast<size_t>(index)];
  const uint32_t bit = 1u << (static_cast<uint32_t>(m) & 31u);
  using ge::gen3::same_text;
  if (same_text(op, "inc")) {
    c = static_cast<int32_t>(static_cast<uint32_t>(c) + static_cast<uint32_t>(m));
  } else if (same_text(op, "set")) {
    c = m;
  } else if (same_text(op, "random")) {
    if (m == 0) {
      fault = "accum random 0";
      return false;
    }
    const int32_t span = m < 0 ? -m : m;
    c = ge::core::int_in(rng, 0, span - 1);
  } else if (same_text(op, "bitset")) {
    c = static_cast<int32_t>(static_cast<uint32_t>(c) | bit);
  } else if (same_text(op, "bitreset")) {
    c = static_cast<int32_t>(static_cast<uint32_t>(c) & ~bit);
  } else if (same_text(op, "abort_if_less_than")) {
    return c < m;
  } else if (same_text(op, "abort_if_greater_than")) {
    return c > m;
  } else if (same_text(op, "abort_if_not_equal")) {
    return c != m;
  } else if (same_text(op, "abort_if_equal")) {
    return c == m;
  } else if (same_text(op, "abort_if_bitset")) {
    return (static_cast<uint32_t>(c) & bit) != 0;
  } else if (same_text(op, "abort_if_not_bitset")) {
    return (static_cast<uint32_t>(c) & bit) == 0;
  } else {
    fault = "unknown op '" + words[1] + "'";
  }
  return false;
}

}  // namespace shooters_edge::server
