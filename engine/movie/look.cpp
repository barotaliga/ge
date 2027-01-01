// A film's config files read as settings and worn a scene at a time (look.hpp).
//
// ge:summary Config lines sifted to picture and sound settings, borrowed by scene, given back
// ge:keywords movie config film-look looks_only configs_in wear take_off refused
// ge:skill movie console
// ge:test tests/movie_look_test.cpp
#include "movie/look.hpp"

#include <algorithm>
#include <array>

#include "console/lex.hpp"
#include "console/scope.hpp"

namespace ge::movie {
namespace {

constexpr int kDeepest = 4;   // configs taking in configs
constexpr size_t kNamed = 8;  // things left out that are named, a file
constexpr size_t kMostBytes = 1 << 20;

bool is_set(std::string_view word) { return word == "set" || word == "seta"; }

}  // namespace

bool looks_only(const console::Cvar& v) {
  static constexpr std::array<std::string_view, 3> kKinds = {"r_", "gl_", "v_"};
  return v.name.find("volume") != std::string::npos ||
         std::ranges::any_of(kKinds, [&](std::string_view k) { return v.name.starts_with(k); });
}

std::vector<std::string> configs_in(std::string_view text) {
  std::vector<std::string> out;
  for (const console::Line& l : console::split_commands(text))
    if (std::vector<std::string> w = console::tokenize(l.text); w.size() == 2 && w[0] == "exec")
      out.push_back(std::move(w[1]));
  return out;
}

FilmLook::FilmLook(console::Console& console, Allows allows)
    : console_(console), allows_(allows ? std::move(allows) : Allows(looks_only)) {}

std::string FilmLook::take(std::string_view name, std::string_view value, Settings& to) const {
  constexpr uint32_t kNotAFilms = console::kUserInfo | console::kServerInfo | console::kServer |
                                  console::kCheat | console::kLatch | console::kReadOnly |
                                  console::kCreated | console::kProgramWide;
  const console::Cvar* v = std::as_const(console_).cvars().find(name);
  if (!v || (v->flags & kNotAFilms) || !allows_(*v)) return std::string(name);
  to[v->name] = value;
  return {};
}

void FilmLook::read_config(const std::string& file, int line, const ReadFile& read, int depth,
                           Settings& to) {
  const std::string where = "line " + std::to_string(line) + ": " + file;
  std::vector<uint8_t> bytes;
  if (depth > kDeepest)
    return refused_.push_back(where + ": configs take each other in without end");
  if (!read || !read(file, bytes) || bytes.size() > kMostBytes)
    return refused_.push_back(where + " is not among the film's or the game's files");
  std::vector<std::string> left;
  const std::string text = console::text_for(
      {reinterpret_cast<const char*>(bytes.data()), bytes.size()},
      [this](const std::string& game) { return std::as_const(console_).cvars().in_scope(game); });
  for (const console::Line& l : console::split_commands(text)) {
    const std::vector<std::string> w = console::tokenize(l.text);
    if (w.empty()) continue;
    if (w[0] == "exec" && w.size() == 2) {
      read_config(w[1], line, read, depth + 1, to);
      continue;
    }
    const size_t name = is_set(w[0]) ? 1 : 0;
    std::string no = w.size() == name + 2 ? take(w[name], w[name + 1], to) : w[0];
    if (!no.empty() && std::ranges::find(left, no) == left.end()) left.push_back(std::move(no));
  }
  if (left.empty()) return;
  std::string says = where + ": left out, not a setting of the picture or the sound: ";
  for (size_t i = 0; i < std::min(left.size(), kNamed); i++) says += (i ? ", " : "") + left[i];
  if (left.size() > kNamed) says += " and " + std::to_string(left.size() - kNamed) + " more";
  refused_.push_back(std::move(says));
}

void FilmLook::add(const std::vector<LookLine>& lines, const ReadFile& read, Settings& to) {
  for (const LookLine& l : lines) {
    if (!l.config.empty())
      read_config(l.config, l.line, read, 1, to);
    else if (!take(l.name, l.value, to).empty())
      refused_.push_back("line " + std::to_string(l.line) + ": " + l.name +
                         " is not a setting of the picture or the sound here");
  }
}

void FilmLook::prepare(const Script& script, const ReadFile& read) {
  refused_.clear();
  scenes_.clear();
  Settings film;
  add(script.looks, read, film);
  for (const SceneLines& s : script.scenes) {
    scenes_.push_back(film);
    add(s.looks, read, scenes_.back());
  }
}

void FilmLook::wear(size_t scene) {
  static const Settings kNone;
  const Settings& to = scene < scenes_.size() ? scenes_[scene] : kNone;
  if (to == worn_) return;
  loan_.take(console_);
  for (const auto& [name, value] : worn_)
    if (!to.contains(name)) loan_.set(console_, name, own_[name]);
  for (const auto& [name, value] : to) {
    if (const auto w = worn_.find(name); w != worn_.end() && w->second == value) continue;
    if (const console::Cvar* v = std::as_const(console_).cvars().find(name); v)
      own_.try_emplace(name, v->value);
    loan_.set(console_, name, value);
  }
  worn_ = to;
}

void FilmLook::take_off() {
  if (loan_.out()) loan_.give_back(console_);
  worn_.clear();
  own_.clear();
}

}  // namespace ge::movie
