// A game's figures for films, and their animations off the models' frame names (film_cast.hpp).
//
// ge:summary film_clips: a model's frame names as named animations; a figure for a film's stage
// ge:keywords film_clips film_figure film_clip film_cast frame-names animation gait
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#include "shooters_edge/client/movie/film_cast.hpp"

#include <algorithm>
#include <cctype>
#include <initializer_list>

namespace shooters_edge::client {
namespace {

// "quake:player": player.
std::string_view bare_name(std::string_view name) {
  return name.substr(name.find(':') + 1);  // npos + 1 is 0: all of it
}

template <class T>
const T* named_in(const std::vector<T>& all, std::string_view name) {
  const auto it = std::find_if(all.begin(), all.end(), [&](const T& t) { return t.name == name; });
  if (it != all.end()) return &*it;
  const auto guest = std::find_if(all.begin(), all.end(), [&](const T& t) {
    return !t.home.empty() && bare_name(t.name) == name;
  });
  return guest != all.end() ? &*guest : nullptr;
}

bool loops(std::string_view name) {
  for (const std::string_view w :
       {"stand", "stnd", "run", "walk", "prowl", "idle", "hover", "fly", "swim", "crstn", "crwalk"})
    if (name.find(w) != std::string_view::npos) return true;
  return false;
}

double seconds(const FilmClip& c) { return c.seconds > 0 ? c.seconds : c.count * kFilmFrameS; }

}  // namespace

const FilmFigure* FilmCast::figure(std::string_view name) const { return named_in(figures, name); }
const FilmShot* FilmCast::shot(std::string_view name, std::string_view home) const {
  for (const FilmShot& s : shots)
    if (!home.empty() && s.home == home && bare_name(s.name) == name) return &s;
  return named_in(shots, name);
}
std::vector<FilmPiece> FilmCast::blown(const FilmFigure& figure, uint32_t seed) const {
  auto by = figure.home.empty() ? pieces : nullptr;
  for (const FilmGuest& g : guests)
    if (!figure.home.empty() && g.home == figure.home) by = g.pieces;
  return by != nullptr ? by(figure, seed) : std::vector<FilmPiece>{};
}
const FilmEffect* FilmCast::effect(std::string_view name) const { return named_in(effects, name); }

std::vector<FilmClip> film_clips(const ge::morph::Model& model) {
  std::vector<FilmClip> clips;
  std::string word;
  int number = -1;
  for (size_t i = 0; i < model.frames.size(); i++) {
    std::string name;
    for (const char c : model.frames[i].name)
      if (c != '\0') name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    size_t end = name.size();
    while (end > 0 && std::isdigit(static_cast<unsigned char>(name[end - 1])) != 0) end--;
    // Three digits: the first says which of several ("pain203": the third frame of the second).
    if (name.size() - end == 3) end++;
    const std::string digits = name.substr(end);
    const int n = digits.empty() ? -1 : std::atoi(digits.c_str());
    std::string base = name.substr(0, end);
    if (!clips.empty() && base == word && n >= 0 && n == number + 1) {
      clips.back().count++;
    } else {
      word = base;
      while (base.size() > 1 && base.back() == '_') base.pop_back();
      std::string unique = base.empty() ? "clip" : base;
      for (int k = 2; std::any_of(clips.begin(), clips.end(),
                                  [&](const FilmClip& c) { return c.name == unique; });
           k++)
        unique = base + "_" + std::to_string(k);
      const bool round = loops(unique);
      clips.push_back(
          {.name = std::move(unique), .first = static_cast<int>(i), .count = 1, .loops = round});
    }
    number = n;
  }
  return clips;
}

int film_clip(const std::vector<FilmClip>& clips, float frame, std::string_view named) {
  const int at = static_cast<int>(frame);
  for (size_t i = 0; i < clips.size(); i++)
    if (frame >= 0 && at >= clips[i].first && at < clips[i].first + clips[i].count)
      return static_cast<int>(i);
  for (size_t i = 0; i < clips.size() && !named.empty(); i++)
    if (std::string_view(clips[i].name).starts_with(named)) return static_cast<int>(i);
  return -1;
}

float film_eyes(std::span<const FilmFace> faces, std::string_view figure, float other) {
  for (const FilmFace& f : faces)
    if (f.figure == figure) return f.eyes;
  return other;
}

bool death_clip(std::string_view name) {
  for (const std::string_view word : {"death", "deth", "die"})
    if (name.find(word) != std::string_view::npos) return true;
  return false;
}

ge::movie::Figure film_figure(const FilmFigure& f, const std::vector<FilmClip>& clips) {
  ge::movie::Figure g;
  g.name = f.name;
  g.eyes = static_cast<double>(f.eyes);
  for (const FilmClip& c : clips) {
    g.clips.push_back({c.name, seconds(c), c.loops});
    if (death_clip(c.name)) g.deaths.push_back(c.name);
  }
  g.limp = f.limp, g.gibs = f.gibs;
  g.face = f.face, g.limbs = f.limp;  // what it falls by bends too
  const auto name = [&](int c) { return c >= 0 ? clips[static_cast<size_t>(c)].name : ""; };
  const int run = film_clip(clips, f.run_frame, "run");
  int walk = film_clip(clips, f.walk_frame, "walk");
  if (walk < 0) walk = run >= 0 ? run : film_clip(clips, -1, "fly");
  g.idle = !f.idle.empty() ? f.idle : name(film_clip(clips, -1, "stand"));
  g.upper_free = f.upper_free;
  if (g.idle.empty()) g.idle = walk >= 0 ? name(walk) : name(clips.empty() ? -1 : 0);
  g.air = name(film_clip(clips, -1, "jump"));
  const auto gait = [&](int c, float speed) {
    ge::movie::Gait w;
    w.clip = name(c);
    w.speed = static_cast<double>(speed);
    if (c >= 0) w.stride = w.speed * seconds(clips[static_cast<size_t>(c)]);
    return w;
  };
  g.walk = gait(walk, f.walk);
  g.run = gait(run >= 0 ? run : walk, f.run);
  // One that walks with its run's steps takes shorter ones, no slower ones: half as far a round.
  if (walk == run && run >= 0) g.walk.stride = g.run.stride * 0.55;
  return g;
}

}  // namespace shooters_edge::client
