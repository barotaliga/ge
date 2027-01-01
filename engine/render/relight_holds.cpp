// ge:summary Defines pick_relight_pairs: figures matched by place, lamps ranked, shares moved
// ge:keywords relight figure shadow pair hold fade match rank newcomer pick_relight_pairs
// ge:skill render
// ge:test tests/render_relight_holds_test.cpp
#include "render/relight_holds.hpp"

#include <algorithm>
#include <cmath>

namespace ge::render {

namespace {

constexpr double kFirmer = 1.3;    // a lamp cast from counts this much more than it gives
constexpr float kSooner = 4;       // a moving lamp's shadow comes and goes this much faster
constexpr float kFollowed = 0.6f;  // m: a figure farther off than this, and than its round, is new
constexpr double kAtHand = 4;      // m: nearer the eye than this a shadow counts no more
constexpr float kLike = 1.7f;      // how much a figure's round may grow or shrink in a frame

// For each figure the hold it had, or none.
std::vector<const RelightHold*> known(const std::vector<RelightHold>& holds,
                                      std::span<const RelightRound> figures) {
  std::vector<const RelightHold*> was(figures.size(), nullptr);
  std::vector<uint8_t> taken(holds.size(), 0);
  for (size_t f = 0; f < figures.size(); f++) {
    const RelightRound& now = figures[f];
    if (now.radius <= 0) continue;
    float best = std::max(kFollowed, now.radius);
    best *= best;
    size_t at = holds.size();
    for (size_t h = 0; h < holds.size(); h++) {
      const RelightHold& old = holds[h];
      if (taken[h] != 0 || old.radius > now.radius * kLike || now.radius > old.radius * kLike)
        continue;
      float d2 = 0;
      for (int k = 0; k < 3; k++)
        d2 += (now.centre[k] - old.centre[k]) * (now.centre[k] - old.centre[k]);
      if (d2 >= best) continue;
      best = d2;
      at = h;
    }
    if (at == holds.size()) continue;
    taken[at] = 1;
    was[f] = &holds[at];
  }
  return was;
}

float share_of(const RelightHold* hold, uint32_t lamp) {
  if (hold != nullptr)
    for (uint32_t i = 0; i < hold->count; i++)
      if (hold->lamps[i].lamp == lamp) return hold->lamps[i].share;
  return 0;
}

}  // namespace

std::vector<RelightPick> pick_relight_pairs(std::vector<RelightHold>& holds,
                                            std::span<const RelightRound> figures,
                                            std::vector<RelightWish> wishes,
                                            std::span<const uint8_t> here, uint32_t each,
                                            uint32_t most, float step, const float* eye,
                                            uint32_t moving) {
  // A lamp that is gone, or whose name another has now, was cast from by nobody.
  for (RelightHold& h : holds) {
    const auto end = std::remove_if(h.lamps, h.lamps + h.count, [&](const RelightHold::Lamp& l) {
      return l.lamp >= here.size() || here[l.lamp] == 0;
    });
    h.count = static_cast<uint32_t>(end - h.lamps);
  }
  const std::vector<const RelightHold*> was = known(holds, figures);
  // The wanted ones: each figure's few, then the frame's.
  for (RelightWish& w : wishes)
    if (share_of(was[w.figure], w.lamp) > 0) w.worth *= kFirmer;
  std::stable_sort(wishes.begin(), wishes.end(),
                   [](const RelightWish& a, const RelightWish& b) { return a.worth > b.worth; });
  std::vector<uint32_t> got(figures.size(), 0), got_moving(figures.size(), 0);
  std::erase_if(wishes, [&](const RelightWish& w) {
    return w.moving && moving > 0 ? got_moving[w.figure]++ >= moving : got[w.figure]++ >= each;
  });
  if (wishes.size() > most) {
    if (eye != nullptr) {
      for (RelightWish& w : wishes) {
        const float* c = figures[w.figure].centre;
        w.worth /= std::max(kAtHand, std::hypot(double{c[0]} - eye[0], double{c[1]} - eye[1],
                                                double{c[2]} - eye[2]));
      }
      std::stable_sort(
          wishes.begin(), wishes.end(),
          [](const RelightWish& a, const RelightWish& b) { return a.worth > b.worth; });
    }
    wishes.resize(most);
  }

  std::vector<RelightHold> now(figures.size());
  std::vector<RelightPick> picks;
  auto add = [&](uint32_t f, uint32_t lamp, float share, bool moves) {
    RelightHold& hold = now[f];
    if (share <= 0 || hold.count >= kRelightHeld || picks.size() >= most) return;
    hold.lamps[hold.count++] = {lamp, share, moves};
    picks.push_back({f, lamp, share});
  };
  // Those of the last frame first, so none goes for want of room.
  for (uint32_t f = 0; f < figures.size(); f++) {
    std::copy_n(figures[f].centre, 3, now[f].centre);
    now[f].radius = figures[f].radius;
    for (uint32_t i = 0; was[f] != nullptr && i < was[f]->count; i++) {
      const RelightHold::Lamp& l = was[f]->lamps[i];
      const bool wanted = std::any_of(wishes.begin(), wishes.end(), [&](const RelightWish& w) {
        return w.figure == f && w.lamp == l.lamp;
      });
      const float by = l.moving ? step * kSooner : step;
      add(f, l.lamp, wanted ? std::min(l.share + by, 1.0f) : l.share - by * 0.5f, l.moving);
    }
  }
  for (const RelightWish& w : wishes) {
    if (share_of(was[w.figure], w.lamp) > 0) continue;
    const bool at_once = w.sudden || was[w.figure] == nullptr;
    add(w.figure, w.lamp, at_once ? 1.0f : std::min(w.moving ? step * kSooner : step, 1.0f),
        w.moving);
  }
  std::erase_if(now, [](const RelightHold& h) { return h.radius <= 0; });
  holds = std::move(now);
  return picks;
}

}  // namespace ge::render
