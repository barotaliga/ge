// Where a character goes in a fight (bot_spots.hpp).
//
// ge:summary The searches for an area to hide in from an enemy and one to attack it from
// ge:keywords bot hide hiding-area attack-spot breadth-first bot_hiding_area bot_attack_spot
// ge:skill gen3 bots
// ge:test tests/gen3_bot_spots_test.cpp
#include "gen3/bot_spots.hpp"

#include <span>

namespace ge::gen3 {

namespace {

// The enemy rules of the hiding search: they hold with the enemy farther than this ...
constexpr float kEnemyFar = 32;
// ... and a way is passed over only when it comes within this of the enemy.
constexpr float kEnemyNear = 256;
constexpr float kNearerCost = 10;     // hundredths of a second a unit nearer
constexpr int32_t kTakenCost = 1000;  // an area with someone in it
constexpr int32_t kAskCost = 10;      // what asking the game counts in the attack search

std::span<const AasWay> ways_of(const Aas& aas, int32_t area) {
  const AasAreaSettings& s = aas.settings[static_cast<size_t>(area)];
  const std::span<const AasWay> all = aas.ways;
  if (s.first_way < 0 || s.way_count <= 0 ||
      static_cast<size_t>(s.first_way) + static_cast<size_t>(s.way_count) > all.size())
    return {};
  return all.subspan(static_cast<size_t>(s.first_way), static_cast<size_t>(s.way_count));
}

// Whether either search takes `way`.
bool takes(const BotLib& lib, const AasWay& way, int32_t allowed, int32_t enemy_area) {
  const Aas& aas = *lib.aas;
  if (way.area <= 0 || static_cast<size_t>(way.area) >= aas.settings.size()) return false;
  const auto a = static_cast<size_t>(way.area);
  if (((tfl_of(travel_of(way)) | lib.routes.area_tfl[a]) & ~allowed) != 0) return false;
  return (aas.settings[a].flags & kAasLadder) == 0 && !lib.routes.disabled[a] &&
         way.area != enemy_area;
}

bool has_row(const AasCache& cache, int32_t area) {
  const auto a = static_cast<size_t>(area);
  return a < cache.sight.size() && a < cache.floor.size() && !cache.sight[a].empty();
}

// The nearest `at` comes to the run from `from` to `to`; to its end where the nearest point of
// the line lies outside it.
float nearest(sh::Vec3f from, sh::Vec3f to, sh::Vec3f at) {
  const sh::Vec3f run = to - from;
  const float whole = sh::dot(run, run);
  const float along = whole > 0 ? sh::dot(at - from, run) / whole : 1.0f;
  return sh::length(at - (along >= 0 && along <= 1 ? from + run * along : to));
}

}  // namespace

int32_t bot_hiding_area(const BotLib& lib, const AasCache& cache, const BotHide& hide,
                        BotHideWork& work, sh::Vec3f& floor) {
  if (lib.aas == nullptr || work.capped) return 0;
  const Aas& aas = *lib.aas;
  const int32_t start = bot_way_area(lib, hide.self), enemy = bot_way_area(lib, hide.enemy);
  if (start == 0) return 0;
  work.areas.assign(aas.settings.size(), {});
  work.queue.clear();

  const sh::Vec3f apart = hide.enemy - hide.self;
  const float distance = sh::length(apart);
  const bool away = distance > kEnemyFar;
  int32_t best = 0, best_time = 0, count = 0;
  const auto too_slow = [&](int32_t time) { return best != 0 && time >= best_time; };

  work.areas[static_cast<size_t>(start)].kept = 0;
  work.areas[static_cast<size_t>(start)].entry = hide.self;
  work.queue.push_back(start);
  for (size_t next = 0; next < work.queue.size(); ++next) {
    const int32_t from = work.queue[next];
    work.areas[static_cast<size_t>(from)].queued = false;
    const int32_t so_far = work.areas[static_cast<size_t>(from)].time;
    const sh::Vec3f entry = work.areas[static_cast<size_t>(from)].entry;
    for (const AasWay& way : ways_of(aas, from)) {
      if (!takes(lib, way, hide.allowed, enemy)) continue;
      ++count;
      BotHideWork::Area& to = work.areas[static_cast<size_t>(way.area)];
      int32_t time = so_far + aas_area_time(aas, from, entry, way.start) + way.time;
      if (to.kept >= 0 && time > to.kept) continue;
      to.kept = time;
      if (way.area == best) best = 0;  // reached again no slower: judged afresh
      if (too_slow(time)) continue;
      if (away) {
        const float closest = nearest(entry, way.end, hide.enemy);
        if (closest < kEnemyNear && closest < distance) continue;
        if (sh::dot(way.end - hide.self, apart) > 0.5f * distance * distance) continue;
        const float nearer = sh::length(hide.enemy - entry) - closest;
        if (nearer > 0) time += static_cast<int32_t>(nearer * kNearerCost);
        if (too_slow(time)) continue;
      }
      const bool row = has_row(cache, way.area);
      const sh::Vec3f at = row ? cache.floor[static_cast<size_t>(way.area)] : sh::Vec3f{};
      if (hide.taken(way.area, at, false)) time += kTakenCost;
      const bool seen = enemy != 0 && aas_cache_sees(cache, enemy, way.area);
      if (hide.unseen && seen) continue;
      if (too_slow(time)) continue;
      if (row && !seen) {
        if (to.hidden < 0) to.hidden = hide.hidden(way.area, at, true) ? 1 : 0;
        if (to.hidden == 1) {
          best = way.area;
          best_time = time;
        }
      }
      ++count;
      if (count >= hide.most_ways) {
        work.capped = true;
        continue;
      }
      to.time = time;
      to.entry = way.end;
      if (!to.queued) work.queue.push_back(way.area);
      to.queued = true;
    }
  }
  if (best != 0) floor = cache.floor[static_cast<size_t>(best)];
  return best;
}

int32_t bot_attack_spot(BotLib& lib, const AasCache& cache, const BotAttack& attack,
                        BotAttackWork& work, sh::Vec3f& floor) {
  if (lib.aas == nullptr) return 0;
  const Aas& aas = *lib.aas;
  const int32_t self = bot_way_area(lib, attack.self), centre = bot_way_area(lib, attack.centre),
                enemy = bot_way_area(lib, attack.enemy);
  if (self == 0 || centre == 0 || enemy == 0) return 0;
  work.walked.assign(aas.settings.size(), 0);
  work.queue.assign(1, centre);

  int32_t best = 0, best_time = 0, count = 0;
  for (size_t next = 0; next < work.queue.size() && count < attack.most_ways; ++next) {
    for (const AasWay& way : ways_of(aas, work.queue[next])) {
      if (!takes(lib, way, attack.allowed, enemy)) continue;
      const auto a = static_cast<size_t>(way.area);
      if (work.walked[a] != 0) continue;
      if (++count >= attack.most_ways) break;
      const sh::Vec3f at = a < cache.floor.size() ? cache.floor[a] : sh::Vec3f{};
      if (sh::length(at - attack.centre) > attack.range) continue;
      // An area the character has no route to counts as no time at all, and a best of no time
      // never keeps a later one out.
      int32_t time = 0, first = 0;
      if (!aas_route(lib.routes, self, &attack.self, way.area, attack.allowed, time, first))
        time = 0;
      if (best_time != 0 && time >= best_time) continue;
      work.walked[a] = 1;
      work.queue.push_back(way.area);
      if (!has_row(cache, way.area) || !aas_cache_sees(cache, enemy, way.area)) continue;
      count += kAskCost;
      if (!attack.can_attack(way.area, at, true)) continue;
      best = way.area;
      best_time = time;
    }
  }
  if (best != 0) floor = cache.floor[static_cast<size_t>(best)];
  return best;
}

}  // namespace ge::gen3
