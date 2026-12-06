// A map's hot spots (hotspots.hpp).
//
// ge:summary The hot spot file's writer and reader, the layers, the merge into spots, the rates
// ge:keywords hotspots write_hotspots read_hotspots merge_hotspots cluster_points layer_points
// ge:keywords stay_seconds rate_spots add_stay hot-file
// ge:skill shooterbots bots
// ge:test tests/shooterbots_hotspots_test.cpp
#include "shooterbots/hotspots.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <tuple>

#include "core/num.hpp"
#include "core/num_text.hpp"

namespace ge::shooterbots {

namespace {

using shooter::Vec3f;

constexpr std::array<const char*, 5> kKindWords = {"hit", "kill", "hurt", "death", "jump"};

std::string whole(float v) {
  return std::to_string(static_cast<long long>(core::num::round(static_cast<double>(v))));
}

std::string place(Vec3f p) { return whole(p.x) + " " + whole(p.y) + " " + whole(p.z); }

std::string word_or_dash(const std::string& w) {
  if (w.empty()) return "-";
  std::string out;
  for (const char c : w) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    out += ok ? c : '_';
  }
  return out;
}

using Cube = std::tuple<int32_t, int32_t, int32_t>;

int32_t cell_of(float v, float size) {
  return static_cast<int32_t>(std::floor(static_cast<double>(v) / static_cast<double>(size)));
}

Cube cube_of(Vec3f p, float size) {
  return {cell_of(p.x, size), cell_of(p.y, size), cell_of(p.z, size)};
}

Vec3f cube_centre(const Cube& c, float size) {
  return {(static_cast<float>(std::get<0>(c)) + 0.5f) * size,
          (static_cast<float>(std::get<1>(c)) + 0.5f) * size,
          (static_cast<float>(std::get<2>(c)) + 0.5f) * size};
}

float dist2(Vec3f a, Vec3f b) {
  const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
  return dx * dx + dy * dy + dz * dz;
}

// A line's words (split at spaces and tabs).
std::vector<std::string> words_of(std::string_view line) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i < line.size()) {
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) i++;
    size_t j = i;
    while (j < line.size() && line[j] != ' ' && line[j] != '\t' && line[j] != '\r') j++;
    if (j > i) out.emplace_back(line.substr(i, j - i));
    i = j;
  }
  return out;
}

bool number(const std::string& w, double& out) {
  char* end = nullptr;
  out = std::strtod(w.c_str(), &end);
  return end != w.c_str() && *end == '\0' && std::isfinite(out);
}

bool place_at(const std::vector<std::string>& w, size_t i, Vec3f& out) {
  double x = 0, y = 0, z = 0;
  if (i + 2 >= w.size() || !number(w[i], x) || !number(w[i + 1], y) || !number(w[i + 2], z))
    return false;
  out = {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
  return true;
}

}  // namespace

const char* hot_kind_word(HotKind k) { return kKindWords[static_cast<size_t>(k)]; }

void add_stay(HotSpots& h, Vec3f at, float seconds, float speed) {
  if (seconds <= 0) return;
  const Cube c = cube_of(at, kStayCell);
  const auto less = [](const HotStay& s, const Cube& k) { return cube_of(s.at, kStayCell) < k; };
  auto it = std::lower_bound(h.stays.begin(), h.stays.end(), c, less);
  if (it == h.stays.end() || cube_of(it->at, kStayCell) != c)
    it = h.stays.insert(it, HotStay{cube_centre(c, kStayCell), 0, 0});
  const float total = it->seconds + seconds;
  it->speed = (it->speed * it->seconds + speed * seconds) / total;
  it->seconds = total;
}

std::string write_hotspots(const HotSpots& h) {
  using core::num::to_fixed;
  std::string out = "ge-hotspots " + std::to_string(kHotVersion) + "\n";
  out += "map " + word_or_dash(h.map) + "\n";
  out += "game " + word_or_dash(h.game) + "\n";
  for (const HotSource& s : h.sources) {
    std::string name = s.name;
    for (char& c : name)
      if (c == '\n' || c == '\r') c = ' ';
    out += "source " + to_fixed(s.seconds, 1) + " " + std::to_string(s.events) + " " + name + "\n";
  }
  for (const HotEvent& e : h.events) {
    out += hot_kind_word(e.kind);
    switch (e.kind) {
      case HotKind::hit:
        out += " " + place(e.from) + " " + place(e.at) + " " + std::to_string(e.damage) + " " +
               word_or_dash(e.what) + " " + whole(e.speed);
        break;
      case HotKind::kill:
        out += " " + place(e.from) + " " + place(e.at) + " " + word_or_dash(e.what) + " " +
               whole(e.speed);
        break;
      case HotKind::hurt:
        out += " " + place(e.at) + " " + std::to_string(e.damage) + " " + word_or_dash(e.what);
        break;
      case HotKind::death:
        out += " " + place(e.at) + " " + word_or_dash(e.what);
        break;
      case HotKind::jump:
        out += " " + place(e.from) + " " + place(e.at) + " " + word_or_dash(e.what);
        break;
    }
    out += "\n";
  }
  for (const HotStay& s : h.stays)
    out += "stay " + place(s.at) + " " + to_fixed(static_cast<double>(s.seconds), 1) + " " +
           whole(s.speed) + "\n";
  return out;
}

bool read_hotspots(std::string_view text, HotSpots& out, std::string& error) {
  out = HotSpots{};
  int line_no = 0;
  bool headed = false;
  const auto bad = [&](const std::string& what) {
    error = "hot spots line " + std::to_string(line_no) + ": " + what +
            "; next: write the file again with the game's `hotspots build`";
    return false;
  };
  for (size_t at = 0; at < text.size();) {
    size_t end = text.find('\n', at);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view line = text.substr(at, end - at);
    at = end + 1;
    line_no++;
    const std::vector<std::string> w = words_of(line);
    if (w.empty() || w[0][0] == '#') continue;
    double a = 0, b = 0;
    if (!headed) {
      if (w.size() != 2 || w[0] != "ge-hotspots" || !number(w[1], a))
        return bad("the file does not open with `ge-hotspots <version>`");
      if (static_cast<int>(a) != kHotVersion)
        return bad("version " + w[1] + " is not the version " + std::to_string(kHotVersion) +
                   " this reader knows");
      headed = true;
      continue;
    }
    if (w[0] == "map" && w.size() == 2) {
      out.map = w[1] == "-" ? "" : w[1];
    } else if (w[0] == "game" && w.size() == 2) {
      out.game = w[1] == "-" ? "" : w[1];
    } else if (w[0] == "source") {
      if (w.size() < 4 || !number(w[1], a) || !number(w[2], b))
        return bad("a source is `source <seconds> <events> <name>`");
      // The name is the rest of the line as written (it may hold spaces).
      size_t cut = 0;
      for (int k = 0; k < 3; k++) {
        cut = line.find_first_not_of(" \t", cut);
        cut = line.find_first_of(" \t", cut);
      }
      cut = line.find_first_not_of(" \t", cut);
      std::string name(line.substr(cut));
      while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.pop_back();
      out.sources.push_back({name, a, static_cast<int64_t>(b)});
    } else if (w[0] == "stay") {
      HotStay s;
      if (w.size() != 6 || !place_at(w, 1, s.at) || !number(w[4], a) || !number(w[5], b))
        return bad("a stay is `stay x y z seconds speed`");
      s.seconds = static_cast<float>(a);
      s.speed = static_cast<float>(b);
      add_stay(out, s.at, s.seconds, s.speed);
    } else {
      HotEvent e;
      if (w[0] == "hit") {
        e.kind = HotKind::hit;
        if (w.size() != 10 || !place_at(w, 1, e.from) || !place_at(w, 4, e.at) ||
            !number(w[7], a) || !number(w[9], b))
          return bad("a hit is `hit ax ay az vx vy vz damage weapon speed`");
        e.damage = static_cast<int32_t>(a);
        e.what = w[8];
        e.speed = static_cast<float>(b);
      } else if (w[0] == "kill") {
        e.kind = HotKind::kill;
        if (w.size() != 9 || !place_at(w, 1, e.from) || !place_at(w, 4, e.at) || !number(w[8], b))
          return bad("a kill is `kill ax ay az vx vy vz weapon speed`");
        e.what = w[7];
        e.speed = static_cast<float>(b);
      } else if (w[0] == "hurt") {
        e.kind = HotKind::hurt;
        if (w.size() != 6 || !place_at(w, 1, e.at) || !number(w[4], a))
          return bad("a hurt is `hurt vx vy vz damage cause`");
        e.damage = static_cast<int32_t>(a);
        e.what = w[5];
      } else if (w[0] == "death") {
        e.kind = HotKind::death;
        if (w.size() != 5 || !place_at(w, 1, e.at)) return bad("a death is `death vx vy vz cause`");
        e.what = w[4];
      } else if (w[0] == "jump") {
        e.kind = HotKind::jump;
        if (w.size() != 8 || !place_at(w, 1, e.from) || !place_at(w, 4, e.at))
          return bad("a jump is `jump fx fy fz tx ty tz kind`");
        e.what = w[7];
      } else {
        return bad("`" + w[0] + "` is not a line this reader knows");
      }
      if (e.what == "-") e.what.clear();
      out.events.push_back(std::move(e));
    }
  }
  if (!headed) {
    line_no = 1;
    return bad("the file is empty");
  }
  return true;
}

bool merge_hotspots(HotSpots& into, const HotSpots& more) {
  for (const HotSource& s : more.sources)
    for (const HotSource& have : into.sources)
      if (have.name == s.name) return false;
  if (into.map.empty()) into.map = more.map;
  if (into.game.empty()) into.game = more.game;
  into.sources.insert(into.sources.end(), more.sources.begin(), more.sources.end());
  into.events.insert(into.events.end(), more.events.begin(), more.events.end());
  for (const HotStay& s : more.stays) add_stay(into, s.at, s.seconds, s.speed);
  return true;
}

std::vector<HotPoint> layer_points(const HotSpots& h, HotLayer layer) {
  std::vector<HotPoint> out;
  const auto liquid = [](const std::string& w) {
    return w == "lava" || w == "slime" || w == "water";
  };
  for (const HotEvent& e : h.events) {
    const bool hit = e.kind == HotKind::hit, kill = e.kind == HotKind::kill;
    const float w = static_cast<float>(e.damage);
    switch (layer) {
      case HotLayer::attack:
        if (hit) out.push_back({e.from, w, e.speed, false});
        if (kill) out.push_back({e.from, kKillWeight, e.speed, true});
        break;
      case HotLayer::danger:
        if (hit || e.kind == HotKind::hurt) out.push_back({e.at, w, 0, false});
        if (kill || e.kind == HotKind::death) out.push_back({e.at, kKillWeight, 0, true});
        break;
      case HotLayer::kills:
        if (kill) out.push_back({e.from, 1, e.speed, true});
        break;
      case HotLayer::deaths:
        if (kill || e.kind == HotKind::death) out.push_back({e.at, 1, 0, true});
        break;
      case HotLayer::liquid:
        if (e.kind == HotKind::death && liquid(e.what)) out.push_back({e.at, 1, 0, true});
        break;
      case HotLayer::jump_from:
        if (e.kind == HotKind::jump) out.push_back({e.from, 1, 0, false});
        break;
      case HotLayer::jump_to:
        if (e.kind == HotKind::jump) out.push_back({e.at, 1, 0, false});
        break;
    }
  }
  return out;
}

std::vector<HotSpot> cluster_points(std::span<const HotPoint> points, float merge) {
  // The points summed by cube of `merge` units, then the cubes taken heaviest first: each joins
  // the heaviest spot already made whose middle lies within `merge` of its own, else starts one.
  struct Sum {
    double w = 0, x = 0, y = 0, z = 0, sq = 0, speed = 0;
    int32_t count = 0, kills = 0;
    Vec3f mid() const {
      return {static_cast<float>(x / w), static_cast<float>(y / w), static_cast<float>(z / w)};
    }
    void add(const Sum& o) {
      w += o.w, x += o.x, y += o.y, z += o.z, sq += o.sq, speed += o.speed;
      count += o.count, kills += o.kills;
    }
  };
  std::map<Cube, Sum> cubes;
  for (const HotPoint& p : points) {
    if (!(p.weight > 0)) continue;
    Sum& s = cubes[cube_of(p.at, merge)];
    const double w = static_cast<double>(p.weight);
    const double x = static_cast<double>(p.at.x), y = static_cast<double>(p.at.y),
                 z = static_cast<double>(p.at.z);
    s.w += w, s.x += w * x, s.y += w * y, s.z += w * z;
    s.sq += w * (x * x + y * y + z * z);
    s.speed += static_cast<double>(p.speed);
    s.count++;
    s.kills += p.kill ? 1 : 0;
  }
  std::vector<const Sum*> order;
  order.reserve(cubes.size());
  for (const auto& [cube, sum] : cubes) order.push_back(&sum);
  std::stable_sort(order.begin(), order.end(),
                   [](const Sum* a, const Sum* b) { return a->w > b->w; });
  std::vector<Sum> made;
  for (const Sum* s : order) {
    Sum* best = nullptr;
    for (Sum& m : made)
      if (dist2(m.mid(), s->mid()) <= merge * merge && (best == nullptr || m.w > best->w))
        best = &m;
    if (best != nullptr)
      best->add(*s);
    else
      made.push_back(*s);
  }
  std::vector<HotSpot> out;
  for (const Sum& m : made) {
    HotSpot spot;
    spot.at = m.mid();
    const double mx = m.x / m.w, my = m.y / m.w, mz = m.z / m.w;
    const double var = m.sq / m.w - (mx * mx + my * my + mz * mz);
    spot.radius = var > 0 ? static_cast<float>(std::sqrt(var)) : 0.0f;
    spot.count = m.count;
    spot.kills = m.kills;
    spot.weight = static_cast<float>(m.w);
    spot.speed = static_cast<float>(m.speed / static_cast<double>(m.count));
    out.push_back(spot);
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const HotSpot& a, const HotSpot& b) { return a.weight > b.weight; });
  return out;
}

float stay_seconds(const HotSpots& h, Vec3f at, float reach) {
  float total = 0;
  for (const HotStay& s : h.stays)
    if (dist2(s.at, at) <= reach * reach) total += s.seconds;
  return total;
}

void rate_spots(const HotSpots& h, std::vector<HotSpot>& spots, float reach, float least_s) {
  for (HotSpot& s : spots) {
    s.seconds = stay_seconds(h, s.at, std::max(reach, s.radius));
    s.rate = s.seconds >= least_s && s.seconds > 0 ? s.weight * 60.0f / s.seconds : 0.0f;
  }
  std::stable_sort(spots.begin(), spots.end(),
                   [](const HotSpot& a, const HotSpot& b) { return a.rate > b.rate; });
}

}  // namespace ge::shooterbots
