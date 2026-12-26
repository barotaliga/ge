// The sample level's rules and its bot.
//
// ge:summary The sample level's definitions: the vents, the guards, the walk, the reach list
// ge:keywords sample level grid ways guard vent bot
// ge:skill agent-interface labs
// ge:test tests/play_level_run_test.cpp
#include "play/sample_level.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <queue>
#include <utility>

#include "core/num.hpp"

namespace ge::play {

namespace {

constexpr int kStride = 3;      // beats from one square to the next
constexpr int kVentRound = 40;  // beats from one burst to the next
constexpr int kVentBurns = 14;
constexpr double kBurn = 0.12;  // of health, a beat
constexpr double kSight = 7;    // squares
constexpr double kHurt = 0.5;   // looks for a medkit below this
constexpr double kMend = 0.5;

bool is_switch(char c) { return c >= 'a' && c <= 'd'; }
bool is_door(char c) { return c >= 'A' && c <= 'D'; }
unsigned bit(char door) { return 1u << static_cast<unsigned>(door - 'A'); }
char door_of(char lever) { return static_cast<char>(lever - 'a' + 'A'); }

}  // namespace

const std::vector<std::string>& sample_level_map() {
  static const std::vector<std::string> kMap = {
      "##############################", "#S.....#.......#.....g......a#",
      "#......#..g....#.............#", "#..............f......#......#",
      "#......#.......#..m...#...g..#", "#..m...#....m..#......#......#",
      "####A#########################", "#......#.g.....#.............#",
      "#..g...#.......#..g......g...#", "#......f.......B.............#",
      "#......#...g...#......m......#", "#..m...#b...m..#............E#",
      "##############################",
  };
  return kMap;
}

SampleLevel::SampleLevel(const std::vector<std::string>& map, std::string plan, int skill,
                         uint32_t seed)
    : width_(static_cast<int>(map.front().size())), plan_(std::move(plan)), skill_(skill) {
  for (const std::string& row : map) cells_ += row;
  for (int i = 0; i < static_cast<int>(cells_.size()); i++) {
    if (letter(i) == 'g') now_.guards.push_back({i, 1});
    if (letter(i) == 'm') now_.medkits.push_back(i);
  }
  now_.square = now_.towards = find('S');
  now_.dice = core::make_rng(seed);
}

int SampleLevel::find(char c) const {
  const size_t at = cells_.find(c);
  return at == std::string::npos ? -1 : static_cast<int>(at);
}

bool SampleLevel::shut(int square) const {
  const char c = letter(square);
  return is_door(c) && (now_.open & bit(c)) == 0;
}

bool SampleLevel::burning(int square) const {
  return letter(square) == 'f' && (now_.beats + square) % kVentRound < kVentBurns;
}

bool SampleLevel::sees(int from, int to) const {
  const int dx = to % width_ - from % width_, dy = to / width_ - from / width_;
  if (dx * dx + dy * dy > kSight * kSight) return false;
  const int n = std::max(std::abs(dx), std::abs(dy)) * 2;
  for (int i = 1; i < n; i++) {
    const int x = (2 * (from % width_) * n + 2 * dx * i + n) / (2 * n);
    const int y = (2 * (from / width_) * n + 2 * dy * i + n) / (2 * n);
    const int square = y * width_ + x;
    if (letter(square) == '#' || shut(square)) return false;
  }
  return true;
}

int SampleLevel::guard_in_sight() const {
  for (size_t i = 0; i < now_.guards.size(); i++) {
    if (now_.guards[i].health > 0 && sees(now_.guards[i].square, now_.square))
      return static_cast<int>(i);
  }
  return -1;
}

SampleLevel::Ways SampleLevel::ways(int from, bool doors) const {
  constexpr int kDoor = 10000;  // dearer than any walk
  Ways out{std::vector<int>(cells_.size(), -1), std::vector<int>(cells_.size(), -1)};
  using Entry = std::pair<int, int>;  // steps, square
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
  open.push({0, from});
  out.steps[static_cast<size_t>(from)] = 0;
  while (!open.empty()) {
    const auto [steps, square] = open.top();
    open.pop();
    if (steps > out.steps[static_cast<size_t>(square)]) continue;
    for (const int next : {square + 1, square - 1, square + width_, square - width_}) {
      if (letter(next) == '#' || (shut(next) && !doors)) continue;
      const int cost = steps + 1 + (shut(next) ? kDoor : 0);
      int& known = out.steps[static_cast<size_t>(next)];
      if (known >= 0 && known <= cost) continue;
      known = cost;
      out.before[static_cast<size_t>(next)] = square;
      open.push({cost, next});
    }
  }
  return out;
}

void SampleLevel::walk() {
  if (now_.stride > 0) {
    if (++now_.stride < kStride) return;
    now_.stride = 0;
    now_.square = now_.towards;
    return;
  }
  if (now_.goal >= static_cast<int>(plan_.size())) return;
  const Ways all = ways(now_.square, false);
  int to = find(plan_[static_cast<size_t>(now_.goal)]);
  if (now_.health < kHurt) {
    int nearest = -1;
    for (const int m : now_.medkits) {
      const int steps = all.steps[static_cast<size_t>(m)];
      if (steps >= 0 && (nearest < 0 || steps < all.steps[static_cast<size_t>(nearest)]))
        nearest = m;
    }
    if (nearest >= 0) to = nearest;
  }
  if (to < 0 || to == now_.square || all.steps[static_cast<size_t>(to)] < 0) return;
  while (all.before[static_cast<size_t>(to)] != now_.square)
    to = all.before[static_cast<size_t>(to)];
  // Three times in ten he does not look before a vent.
  if (burning(to) && now_.beats % 10 >= 3) return;
  now_.towards = to;
  now_.stride = 1;
}

void SampleLevel::beat() {
  if (now_.health <= 0) return;
  now_.beats++;
  const double dice = core::next(now_.dice);
  const int guard = guard_in_sight();
  if (now_.idle > 0) {
    now_.idle--;
  } else if (guard >= 0 && now_.stride == 0) {
    if (dice > 0.8) now_.guards[static_cast<size_t>(guard)].health -= 0.25;
  } else {
    walk();
  }
  // The low end of the same throw is the guard's shot, so the two never hit in one beat.
  if (guard >= 0 && dice < 0.05 + 0.03 * skill_) now_.health -= 0.1 + 0.04 * skill_;
  if (burning(now_.square)) now_.health -= kBurn;
  if (now_.health <= 0) return;

  const auto kit = std::find(now_.medkits.begin(), now_.medkits.end(), now_.square);
  if (kit != now_.medkits.end() && now_.health < 1) {
    now_.health = std::min(1.0, now_.health + kMend);
    now_.medkits.erase(kit);
  }
  const char here = letter(now_.square);
  if (is_switch(here)) now_.open |= bit(door_of(here));
  if (now_.goal < static_cast<int>(plan_.size()) && here == plan_[static_cast<size_t>(now_.goal)])
    now_.goal++;
}

std::array<double, 3> SampleLevel::place(int square) const {
  const double x = square % width_, y = std::div(square, width_).quot;
  return {(x + 0.5) * kSquare, (y + 0.5) * kSquare, 0};
}

Standing SampleLevel::standing() const {
  Standing s;
  s.level_s = now_.beats * kBeat;
  s.alive = now_.health > 0;
  s.left = letter(now_.square) == 'E';
  s.threatened = guard_in_sight() >= 0;
  s.safe = letter(now_.square) != 'f' && letter(now_.towards) != 'f';
  s.health = std::max(now_.health, 0.0);
  s.goal = now_.goal;
  s.goals = static_cast<int>(plan_.size());
  const std::array<double, 3> from = place(now_.square), to = place(now_.towards);
  const double t = static_cast<double>(now_.stride) / kStride;
  for (size_t k = 0; k < 3; k++) s.at[k] = from[k] + (to[k] - from[k]) * t;
  if (now_.goal < s.goals && find(plan_[static_cast<size_t>(now_.goal)]) < 0)
    s.fault = "the level has no \"" + goal_name(now_.goal) + "\"";
  return s;
}

void SampleLevel::trail(Trail& trail) const {
  const std::array<double, 3> at = standing().at;
  trail.add(at[0]);
  trail.add(at[1]);
}

std::shared_ptr<const Kept> SampleLevel::keep() const {
  if (now_.stride > 0) return nullptr;  // only on a square, as a game that waits for firm ground
  return std::make_shared<const State>(now_);
}

bool SampleLevel::go_back(const Kept& kept, double wait_s) {
  const auto* state = dynamic_cast<const State*>(&kept);
  if (state == nullptr) return false;
  now_ = *state;
  now_.idle = static_cast<int>(core::num::round(wait_s / kBeat));
  return true;
}

std::string SampleLevel::goal_name(int goal) const {
  if (goal < 0 || goal >= static_cast<int>(plan_.size())) return "";
  const char c = plan_[static_cast<size_t>(goal)];
  return c == 'E' ? "exit" : std::string("switch ") + c;
}

bool SampleLevel::start_at(const LevelStart& start, std::string& error) {
  const int x = static_cast<int>(start.at[0] / kSquare),
            y = static_cast<int>(start.at[1] / kSquare);
  const int height = static_cast<int>(cells_.size()) / width_;
  if (start.at[0] < 0 || start.at[1] < 0 || x >= width_ || y >= height ||
      letter(y * width_ + x) == '#') {
    error = "the place is in a wall or off the map; next: give the middle of a floor square";
    return false;
  }
  if (start.goal < 0 || start.goal >= static_cast<int>(plan_.size())) {
    error = "the plan has goals 0 to " + std::to_string(plan_.size() - 1);
    return false;
  }
  now_.square = now_.towards = y * width_ + x;
  now_.goal = start.goal;
  return true;
}

Reach SampleLevel::reach() const {
  Reach out;
  const Ways open = ways(now_.square, false), all = ways(now_.square, true);
  for (int i = 0; i < static_cast<int>(cells_.size()); i++) {
    const char c = letter(i);
    ReachPlace p;
    if (is_switch(c)) {
      p = {std::string("switch ") + c,
           "switch",
           std::string("door ") + door_of(c),
           place(i),
           -1,
           {}};
    } else if (c == 'E') {
      p = {"exit", "exit", "", place(i), -1, {}};
    } else {
      continue;
    }
    const auto at = static_cast<size_t>(i);
    if (open.steps[at] >= 0) {
      p.way_s = open.steps[at] * kStride * kBeat;
    } else {
      for (int s = i; s >= 0; s = all.before[static_cast<size_t>(s)])
        if (shut(s)) p.shut_by.push_back(std::string("door ") + letter(s));
      std::reverse(p.shut_by.begin(), p.shut_by.end());
    }
    out.places.push_back(std::move(p));
  }
  return out;
}

}  // namespace ge::play
