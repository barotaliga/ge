// The match's log, defined (match_log.hpp).
//
// ge:summary The match's log defined: lines kept in order, the page's change since last told
// ge:keywords match-log log-tab match_log seek side-panel
// ge:skill net
// ge:test tests/web_match_log_test.cpp
#include "web/match_log.hpp"

#include <algorithm>
#include <utility>

namespace ge::web {

bool MatchLog::add(LogLine line) {
  while (!line.text.empty() && (line.text.back() == '\n' || line.text.back() == '\r'))
    line.text.pop_back();
  if (line.text.empty()) return false;
  const auto after = std::upper_bound(lines_.begin(), lines_.end(), line.at_s,
                                      [](double at, const LogLine& l) { return at < l.at_s; });
  for (auto i = after; i != lines_.begin() && (i - 1)->at_s == line.at_s; --i)
    if ((i - 1)->text == line.text) return false;
  same_ = std::min(same_, static_cast<size_t>(after - lines_.begin()));
  lines_.insert(after, std::move(line));
  if (lines_.size() > kMost) {
    // A quarter at once, so a long match does not move every line at each new one.
    lines_.erase(lines_.begin(), lines_.begin() + kMost / 4);
    same_ = 0;
  }
  return true;
}

void MatchLog::now(double at_s) {
  now_s_ = at_s;
  began_ = true;
}

void MatchLog::clear() {
  lines_.clear();
  same_ = 0;
}

bool MatchLog::take(std::string& json) {
  if (!began_) return false;
  const size_t want = static_cast<size_t>(
      std::upper_bound(lines_.begin(), lines_.end(), now_s_,
                       [](double at, const LogLine& l) { return at < l.at_s; }) -
      lines_.begin());
  const size_t keep = std::min(same_, want);
  if (told_ && keep == shown_ && keep == want) return false;
  constexpr char kHex[] = "0123456789abcdef";
  json = "{\"keep\":" + std::to_string(keep) + ",\"lines\":[";
  for (size_t i = keep; i < want; i++) {
    const LogLine& l = lines_[i];
    json += i > keep ? ",[" : "[";
    json += std::to_string(l.clock_s < 0 ? -1 : static_cast<int>(l.clock_s)) + ",\"";
    for (const char c : l.text) {  // the bytes as they are: a game's line is no UTF-8
      json += kHex[static_cast<unsigned char>(c) >> 4];
      json += kHex[static_cast<unsigned char>(c) & 15];
    }
    json += "\"]";
  }
  json += "]}";
  shown_ = same_ = want;
  told_ = true;
  return true;
}

}  // namespace ge::web
