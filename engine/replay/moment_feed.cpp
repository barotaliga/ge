// The moments of a match still being played (moment_feed.hpp): when one has settled, and which
// have been handed out.
//
// ge:summary When a live match's moment has settled, and the ones handed out
// ge:keywords replay live highlights moment-feed settled ledger
// ge:skill replay
// ge:test tests/replay_moment_feed_test.cpp
#include "replay/moment_feed.hpp"

#include <algorithm>
#include <limits>

namespace ge::replay {

namespace {

// When nothing more can change `h`: its window over, and no kind of it still growing.
double settles_at(const Highlight& h, std::span<const HighlightKind> kinds, double merge_s) {
  double grow = merge_s;
  for (const std::string& name : h.kinds) {
    if (const HighlightKind* k = kind_of(kinds, name)) grow = std::max(grow, k->grow_s);
  }
  return std::max(h.to_s, h.at_s + grow);
}

}  // namespace

bool MomentLedger::handed_out(const Highlight& h) const {
  return std::any_of(given_.begin(), given_.end(), [&](const Highlight& g) {
    return g.subject == h.subject && h.at_s >= g.from_s && h.at_s <= g.to_s && h.score <= g.score;
  });
}

void MomentLedger::take(std::vector<Highlight> found, std::span<const HighlightKind> kinds,
                        const HighlightPolicy& policy, double edge_s, bool ended) {
  // Until the match is over a window may reach past what has been received.
  const double length = ended ? edge_s : std::numeric_limits<double>::infinity();
  list_ = finish_highlights(std::move(found), kinds, length, policy).list;
  waiting_ = false;
  for (const Highlight& h : list_) {
    if (handed_out(h)) continue;
    if (ended || edge_s >= settles_at(h, kinds, policy.merge_s)) {
      given_.push_back(h);
    } else {
      waiting_ = true;
    }
  }
}

std::vector<Highlight> MomentLedger::take_settled() {
  std::vector<Highlight> out(given_.begin() + static_cast<std::ptrdiff_t>(taken_), given_.end());
  taken_ = given_.size();
  return out;
}

}  // namespace ge::replay
