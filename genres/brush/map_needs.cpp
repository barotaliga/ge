// The walk over a map's entities, its sky, its textures and the files beside it.
//
// ge:summary map_needs: the entity values that name files, the sky's six sides, outside textures
// ge:keywords map-needs map_needs entities sky wal lit map-pack
// ge:skill brush vfs
// ge:test tests/brush_map_needs_test.cpp
#include "brush/map_needs.hpp"

#include <array>
#include <set>

namespace ge::brush {
namespace {

std::string folded(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

bool ends_with_any(std::string_view s, std::initializer_list<std::string_view> tails) {
  for (const std::string_view t : tails)
    if (s.size() > t.size() && s.substr(s.size() - t.size()) == t) return true;
  return false;
}

bool is_sound_key(std::string_view key) {
  return key == "noise" ||
         (key.size() == 6 && key.substr(0, 5) == "noise" && key[5] >= '1' && key[5] <= '4');
}

// A value that could be a path in the game: no spaces, no climbing out, not absolute.
bool path_like(std::string_view v) {
  return !v.empty() && v[0] != '/' && v[0] != '*' && v.find("..") == std::string_view::npos &&
         v.find_first_of(" \t\n:") == std::string_view::npos;
}

struct Needs {
  std::vector<MapNeed> list;
  std::set<std::string> seen;  // each need once, by its first path
  void add(NeedKind kind, std::vector<std::string> any_of, std::string from, bool optional) {
    if (any_of.empty() || !seen.insert(any_of.front()).second) return;
    list.push_back({kind, std::move(any_of), std::move(from), optional});
  }
};

}  // namespace

std::string_view need_name(NeedKind kind) {
  static constexpr std::array<std::string_view, 6> kNames = {"sound", "model",   "picture",
                                                             "sky",   "texture", "beside"};
  return kNames[size_t(kind)];
}

std::vector<MapNeed> map_needs(const Map& map, std::string_view map_file) {
  Needs needs;
  const std::string self = folded(map_file);
  std::string sky;
  for (const Entity& e : map.entities) {
    const std::string& classname = e.get("classname");
    const bool world = classname == "worldspawn";
    // A model the 46 family's map compiler drew into the map: the game drops the entity.
    const bool drawn_in = map.family == Family::v46 && classname == "misc_model";
    for (const auto& [key, written] : e.pairs) {
      const std::string value = folded(written);
      std::string from = classname;
      from.append(".").append(key);
      if (world && (key == "sky" || key == "skyname")) {
        sky = value;
        continue;
      }
      if (world && key == "music") {
        for (size_t at = 0; at < value.size();) {
          const size_t end = std::min(value.find(' ', at), value.size());
          if (end > at && path_like(value.substr(at, end - at)))
            needs.add(NeedKind::sound, {value.substr(at, end - at)}, from, false);
          at = end + 1;
        }
        continue;
      }
      if (!path_like(value)) continue;
      if (is_sound_key(key)) {
        const std::string name = value.starts_with("sound/") ? value.substr(6) : value;
        needs.add(NeedKind::sound, {"sound/" + name}, from, false);
      } else if (ends_with_any(value, {".wav"})) {
        if (value.starts_with("sound/"))
          needs.add(NeedKind::sound, {value}, from, false);
        else
          needs.add(NeedKind::sound, {"sound/" + value, value}, from, false);
      } else if (ends_with_any(value, {".mdl", ".md2", ".md3", ".spr", ".sp2", ".iqm", ".bsp"})) {
        if (!drawn_in && value != self) needs.add(NeedKind::model, {value}, from, false);
      } else if (ends_with_any(value, {".pcx", ".tga", ".png", ".jpg", ".lmp"})) {
        needs.add(NeedKind::picture, {value}, from, true);
      }
    }
  }
  if (!sky.empty() && sky.find_first_of("./ ") == std::string::npos) {
    for (const char* side : {"rt", "bk", "lf", "ft", "up", "dn"}) {
      std::vector<std::string> any_of;
      for (const char* form : {"env/@", "gfx/env/@", "env/@_", "gfx/env/@_"}) {
        std::string base(form);
        base.replace(base.find('@'), 1, sky);
        base += side;
        for (const char* ext : {".tga", ".png", ".jpg", ".pcx"}) any_of.push_back(base + ext);
      }
      needs.add(NeedKind::sky, std::move(any_of), "sky", false);
    }
  }
  std::string stem = self;
  if (const size_t dot = stem.rfind('.'); dot != std::string::npos) stem.resize(dot);
  const size_t slash = stem.rfind('/');
  const std::string name = slash == std::string::npos ? stem : stem.substr(slash + 1);
  for (const Texture& t : map.textures) {
    if (t.name.empty()) continue;
    std::string tex = folded(t.name);
    if (map.family == Family::v38) {
      needs.add(NeedKind::texture, {"textures/" + tex + ".wal"}, "texture", t.sky);
    } else if (map.family != Family::v46 && t.indexed.empty() && !t.sky) {
      // A picture standing in for pixels the map does not carry (a `*` is written `#` on disk).
      for (char& c : tex) c = c == '*' ? '#' : c;
      std::string own = "textures/";  // the map's own folder first
      own.append(name).append("/").append(tex);
      needs.add(
          NeedKind::texture,
          {own + ".png", own + ".tga", "textures/" + tex + ".png", "textures/" + tex + ".tga"},
          "texture", true);
    }
  }
  needs.add(NeedKind::beside,
            {"maps/lits/" + name + ".lit", stem + ".lit", "lits/" + name + ".lit"}, "light", true);
  needs.add(NeedKind::beside, {stem + ".ent"}, "entities", true);
  needs.add(NeedKind::beside, {"locs/" + name + ".loc", stem + ".loc"}, "places", true);
  needs.add(NeedKind::beside, {stem + ".txt"}, "notes", true);
  return needs.list;
}

}  // namespace ge::brush
