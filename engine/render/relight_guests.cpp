// The guests' bookkeeping: places for the lamps, pages for the tiles, and the frame's jobs.
//
// ge:summary Defines stage_relight_guests: guests' places, tiles' pages, the jobs that trace again
// ge:keywords relight guest-lamp kept-shadow tile-page stage_relight_guests blocks reach spot-beam
// ge:keywords flashlight in_beam
// ge:skill render
// ge:test tests/render_relight_test.cpp
#include "render/relight_guests.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace ge::render {

namespace {

constexpr float kFollowed = 1.5f;     // m: farther off than this from the last frame's, a new guest
constexpr double kUnseenStale = 0.1;  // `stale` for a tile only the bounce asks for
constexpr float kBeamRoom = 0.1f;  // rad past a beam's edge its tiles are kept ready for its turn
constexpr float kHalfTurn = std::numbers::pi_v<float>;

// How far a guest's light is worth anything, m: past it, it gives less than `faint`.
float worth_reach(const bake::Light& l, double faint) {
  if (l.kind == bake::LightKind::sun) return 1e6f;
  const double most = std::max({l.colour[0], l.colour[1], l.colour[2]});
  double lo = 0, hi = l.reach > 0 ? l.reach : std::sqrt(std::max(most / faint, 0.0));
  if (most * relight::lamp_fall(l, 0) < faint) return -1;
  for (int i = 0; i < 24; i++) {  // the light only falls with the distance
    const double mid = 0.5 * (lo + hi);
    (most * relight::lamp_fall(l, mid) < faint ? hi : lo) = mid;
  }
  return static_cast<float>(hi);
}

struct Asker {
  float pos[3], reach;
  float dir[3], side_sin, side_cos;  // a spot's beam and the room past its edge
  uint8_t place;
  bool beam;  // it lights one way only
  float bright, near2;
};

float apart2(const float a[3], const float b[3]) {
  const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
  return x * x + y * y + z * z;
}

// Whether any of the ball round `c` may lie in the lamp's beam: its distance from the cone's side.
// Behind the lamp that comes out short, so a ball there is at worst kept.
bool in_beam(const Asker& a, const float c[3], float r) {
  if (!a.beam) return true;
  const float x = c[0] - a.pos[0], y = c[1] - a.pos[1], z = c[2] - a.pos[2];
  const float along = x * a.dir[0] + y * a.dir[1] + z * a.dir[2];
  const float across = std::sqrt(std::max(x * x + y * y + z * z - along * along, 0.0f));
  return a.side_cos * across - a.side_sin * along <= r;
}

// Where the guest's beam points now, and how far that is from where it did.
void turn_beam(RelightGuest& at, const bake::Light& l, bool is_new) {
  const bool spot = l.kind == bake::LightKind::spot, was = at.half < kHalfTurn;
  const auto half_angle = [&](double c) {
    return spot ? static_cast<float>(std::acos(std::clamp(c, -1.0, 1.0))) : kHalfTurn;
  };
  const float full = half_angle(l.cone_cos[0]), half = half_angle(l.cone_cos[1]);
  float dir[3];
  for (size_t k = 0; k < 3; k++) dir[k] = static_cast<float>(l.dir[k]);
  if (is_new) {
    at.turned = 0;
  } else {
    at.turned += std::fabs(full - at.full) + std::fabs(half - at.half);
    if (spot && was) at.turned += std::sqrt(apart2(dir, at.dir));
  }
  std::copy_n(dir, 3, at.dir);
  at.full = full;
  at.half = half;
}

bool in_view(const Relight::Round& o, const FrameUniforms& seen) {
  const float x = o.c[0] - seen.eye[0], y = o.c[1] - seen.eye[1], z = o.c[2] - seen.eye[2];
  for (const auto& p : seen.planes)
    if (p[0] * x + p[1] * y + p[2] * z + p[3] < -o.r) return false;
  return true;
}

// Each guest in the place of the nearest one of the last frame, so a rocket is the same guest all
// the way. Any match will do: what counts is how far the place's lamp has gone.
void find_places(Relight& r, std::span<const bake::Light> guests, uint32_t place[kRelightGuests]) {
  bool taken[kRelightGuests] = {};
  for (size_t g = 0; g < guests.size(); g++) {
    float pos[3];
    for (size_t k = 0; k < 3; k++) pos[k] = static_cast<float>(guests[g].pos[k]);
    float best = kFollowed * kFollowed;
    place[g] = kRelightGuests;
    for (uint32_t i = 0; i < kRelightGuests; i++) {
      if (!r.guest[i].here || taken[i]) continue;
      const float d2 = apart2(pos, r.guest[i].pos);
      if (d2 >= best) continue;
      best = d2;
      place[g] = i;
    }
    if (place[g] < kRelightGuests) taken[place[g]] = true;
  }
  for (uint32_t i = 0; i < kRelightGuests; i++) r.guest[i].here = taken[i];
  for (size_t g = 0; g < guests.size(); g++) {
    const bool is_new = place[g] == kRelightGuests;
    if (is_new) {
      place[g] = 0;
      while (r.guest[place[g]].here) place[g]++;
    }
    RelightGuest& at = r.guest[place[g]];
    float pos[3];
    for (size_t k = 0; k < 3; k++) pos[k] = static_cast<float>(guests[g].pos[k]);
    const auto radius = static_cast<float>(guests[g].radius);
    at.lit = is_new;
    if (is_new) {
      at.here = true;
      at.of++;
      at.gone = 0;
    } else {
      at.gone += std::sqrt(apart2(pos, at.pos)) + std::fabs(radius - at.radius);
    }
    turn_beam(at, guests[g], is_new);
    std::copy_n(pos, 3, at.pos);
    at.radius = radius;
  }
}

// The guests that light a tile, the four that give it most, as a bit each. `had`: those that light
// it already, which give way only to one that gives clearly more, so a shadow doesn't come and go.
uint32_t lit_by(const Relight::Round& o, std::span<const Asker> askers, uint32_t near,
                uint32_t had) {
  uint32_t who = 0;
  int got = 0;
  float gives[kRelightGuests];
  for (; near != 0; near &= near - 1) {
    const Asker& a = askers[static_cast<size_t>(std::countr_zero(near))];
    if (a.pos[0] * o.n[0] + a.pos[1] * o.n[1] + a.pos[2] * o.n[2] <= o.d) continue;  // behind it
    const float reach = a.reach + o.r;
    const float d2 = apart2(a.pos, o.c);
    if (d2 >= reach * reach || !in_beam(a, o.c, o.r)) continue;
    const float q2 = a.reach > 0 ? d2 / (reach * reach) : 0;
    gives[a.place] =
        a.bright * (1 - q2) / (d2 + a.near2) * (((had >> a.place) & 1u) != 0 ? 1.3f : 1);
    who |= 1u << a.place;
    got++;
  }
  for (; got > 4; got--) {
    uint32_t least = 0;
    float gave = 1e30f;
    for (uint32_t left = who; left != 0; left &= left - 1) {
      const auto at = static_cast<uint32_t>(std::countr_zero(left));
      if (gives[at] >= gave) continue;
      gave = gives[at];
      least = at;
    }
    who &= ~(1u << least);
  }
  return who;
}

void add_job(Relight& r, uint32_t tile, uint32_t names, uint32_t page) {
  r.staged_jobs.insert(r.staged_jobs.end(), {tile, names, page, 0});
}

// The tile's guests put in its page's four channels, those it had where they were; a job when any
// of them must be traced, or when a beam has turned and its mean must be taken again.
void ask(Relight& r, uint32_t page, uint32_t who, bool shown) {
  RelightView& v = r.views[page];
  const Relight::Round& o = r.rounds[v.tile];
  uint32_t again = 0;
  bool changed = false;
  for (uint8_t& w : v.who) {
    if (w == RelightView::kNobody) continue;
    if (((who >> w) & 1u) != 0) {
      who &= ~(1u << w);
    } else {
      w = RelightView::kNobody;
      changed = true;
    }
  }
  const bool first_shown = shown && !v.shown;
  const double stale = shown ? r.settings.stale : std::max(r.settings.stale, kUnseenStale);
  for (uint32_t c = 0; c < 4; c++) {
    if (v.who[c] == RelightView::kNobody) {
      if (who == 0) continue;
      v.who[c] = static_cast<uint8_t>(std::countr_zero(who));
      who &= who - 1;
      v.of[c] = 0;  // no guest's number
    }
    const RelightGuest& g = r.guest[v.who[c]];
    const float off = std::max(std::sqrt(apart2(g.pos, o.c)) - o.r, 0.0f);
    if (v.of[c] != g.of || g.turned - v.turned[c] > static_cast<float>(r.settings.stale)) {
      v.turned[c] = g.turned;
      changed = true;
    }
    if (!first_shown && v.of[c] == g.of && g.gone - v.gone[c] <= static_cast<float>(stale) * off)
      continue;
    v.of[c] = g.of;
    v.gone[c] = g.gone;
    again |= 1u << c;
  }
  // Traced for the eye once, it stays so while nothing asks for less.
  v.shown = shown || (v.shown && again == 0);
  if (again == 0 && !changed) return;
  uint32_t names = again << 16;
  for (uint32_t c = 0; c < 4; c++) names |= uint32_t{v.who[c]} << (4 * c);
  add_job(r, v.tile | (v.shown ? 0 : kRelightUnseen), names, page);
}

}  // namespace

void reset_relight_guests(Relight& r) {
  r.guest.assign(kRelightGuests, {});
  r.views.assign(r.settings.max_guest_tiles, {});
  r.view_of.assign(r.tiles, ~0u);
  r.held_views.clear();
  r.free_views.resize(r.views.size());
  for (size_t i = 0; i < r.free_views.size(); i++)
    r.free_views[i] = static_cast<uint32_t>(r.free_views.size() - 1 - i);
  r.staged_jobs.clear();
  r.blocks.assign((r.rounds.size() + kRelightBlock - 1) / kRelightBlock, {});
  for (size_t b = 0; b < r.blocks.size(); b++) {
    Relight::Round& all = r.blocks[b];
    const size_t first = b * kRelightBlock, last = std::min(first + kRelightBlock, r.rounds.size());
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (size_t t = first; t < last; t++)
      for (size_t k = 0; k < 3; k++) {
        lo[k] = std::min(lo[k], r.rounds[t].c[k]);
        hi[k] = std::max(hi[k], r.rounds[t].c[k]);
      }
    for (size_t k = 0; k < 3; k++) all.c[k] = 0.5f * (lo[k] + hi[k]);
    for (size_t t = first; t < last; t++)
      all.r = std::max(all.r, std::sqrt(apart2(all.c, r.rounds[t].c)) + r.rounds[t].r);
  }
}

void stage_relight_guests(Relight& r, std::span<const bake::Light> guests,
                          const FrameUniforms* seen, uint32_t place[kRelightGuests]) {
  r.staged_jobs.clear();
  find_places(r, guests, place);
  Asker askers[kRelightGuests] = {};
  for (size_t g = 0; g < guests.size(); g++) {
    askers[g].place = static_cast<uint8_t>(place[g]);
    askers[g].reach = worth_reach(guests[g], r.settings.faint);
    RelightGuest& at = r.guest[place[g]];
    std::copy_n(at.pos, 3, askers[g].pos);
    at.reach = askers[g].reach;
    const float side = at.half + kBeamRoom;
    askers[g].beam = side < kHalfTurn;
    askers[g].bright = static_cast<float>(
        std::max({guests[g].colour[0], guests[g].colour[1], guests[g].colour[2]}));
    const double size = std::max({guests[g].radius, guests[g].core, 0.01});
    askers[g].near2 = static_cast<float>(size * size);
    std::copy_n(at.dir, 3, askers[g].dir);
    askers[g].side_sin = std::sin(side);
    askers[g].side_cos = std::cos(side);
  }
  // Those the frame shows take their pages first: the pages may run out.
  struct Asked {
    uint32_t tile, who;
  };
  std::vector<Asked> unseen;
  uint32_t tiles = 0;
  auto keep = [&](uint32_t tile, uint32_t who, bool shown) {
    uint32_t page = r.view_of[tile];
    if (page == ~0u) {
      if (r.free_views.empty()) return;
      page = r.free_views.back();
      r.free_views.pop_back();
      r.held_views.push_back(page);
      r.view_of[tile] = page;
      r.views[page] = {};
      r.views[page].tile = tile;
    }
    tiles++;
    r.views[page].asked = r.stamp;
    ask(r, page, who, shown);
  };
  const std::span<const Asker> all(askers, guests.size());
  for (uint32_t b = 0; b < r.blocks.size() && !guests.empty(); b++) {
    uint32_t near = 0;
    for (size_t g = 0; g < guests.size(); g++) {
      const float reach = askers[g].reach + r.blocks[b].r;
      if (askers[g].reach >= 0 && apart2(askers[g].pos, r.blocks[b].c) < reach * reach &&
          in_beam(askers[g], r.blocks[b].c, r.blocks[b].r))
        near |= 1u << g;
    }
    if (near == 0) continue;
    const uint32_t last = std::min((b + 1) * kRelightBlock, r.tiles);
    for (uint32_t t = b * kRelightBlock; t < last; t++) {
      uint32_t had = 0;
      if (r.view_of[t] != ~0u)
        for (const uint8_t w : r.views[r.view_of[t]].who)
          if (w != RelightView::kNobody) had |= 1u << w;
      const uint32_t who = lit_by(r.rounds[t], all, near, had);
      if (who == 0) continue;
      if (seen == nullptr || in_view(r.rounds[t], *seen)) {
        keep(t, who, true);
      } else {
        unseen.push_back({t, who});
      }
    }
  }
  for (const Asked& a : unseen) keep(a.tile, a.who, false);
  // The pages of tiles no guest lights any more, for the next frame's.
  std::erase_if(r.held_views, [&](uint32_t page) {
    const RelightView& v = r.views[page];
    if (v.asked == r.stamp) return false;
    add_job(r, v.tile, kRelightDrop, page);
    r.view_of[v.tile] = ~0u;
    r.free_views.push_back(page);
    return true;
  });
  r.stats.guest_tiles = tiles;
  r.stats.jobs = static_cast<uint32_t>(r.staged_jobs.size() / 4);
}

}  // namespace ge::render
