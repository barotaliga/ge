// A level's steps read from text (solo_plan.hpp).
//
// voice: agent (what is wrong with a plan is read by who writes it; docs/architecture.md § Player
// text).
//
// ge:summary Reads a level's steps, a line each, and checks their names against the level
// ge:keywords solo plan parse steps words fault solo_plan solo_plan_lacks
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_plan_test.cpp
#include "shooterbots/solo_plan.hpp"

#include <algorithm>
#include <cstdlib>

namespace ge::shooterbots {

namespace {

constexpr const char* kDoNames[] = {"touch", "work",  "slay",  "stand",
                                    "ride",  "clear", "leave", "mood"};

struct Words {
  std::vector<std::string_view> all;
  size_t at = 0;

  explicit Words(std::string_view line) {
    line = line.substr(0, line.find('#'));
    constexpr std::string_view kBlank = " \t\r";
    for (size_t i = line.find_first_not_of(kBlank); i != std::string_view::npos;) {
      const size_t end = std::min(line.find_first_of(kBlank, i), line.size());
      all.push_back(line.substr(i, end - i));
      i = line.find_first_not_of(kBlank, end);
    }
  }
  [[nodiscard]] bool over() const { return at >= all.size(); }
  std::string_view next() { return over() ? std::string_view{} : all[at++]; }
  bool number(float& out) {
    if (over()) return false;
    // strtod, not from_chars: Apple's library has no from_chars for a double.
    const std::string w(all[at]);
    char* end = nullptr;
    const double v = std::strtod(w.c_str(), &end);
    if (end != w.c_str() + w.size()) return false;
    out = static_cast<float>(v);
    at++;
    return true;
  }
  bool spot(Vec3f& out) { return number(out.x) && number(out.y) && number(out.z); }
};

// One line's step; what is wrong with it, or empty.
std::string read(Words& w, SoloStep& s) {
  const std::string verb(w.next());
  if (verb == "calm" || verb == "loud" || verb == "rush") {
    s.what = SoloDo::mood;
    s.mood = verb == "calm" ? SoloMood::calm : verb == "rush" ? SoloMood::rush : SoloMood::loud;
  } else {
    const auto* const known = std::find(std::begin(kDoNames), std::end(kDoNames) - 1, verb);
    if (known == std::end(kDoNames) - 1) return "no step is called '" + verb + "'";
    s.what = static_cast<SoloDo>(known - std::begin(kDoNames));
  }
  const bool named = s.what == SoloDo::touch || s.what == SoloDo::work || s.what == SoloDo::slay ||
                     s.what == SoloDo::ride;
  if (named || (s.what == SoloDo::clear && !w.over())) s.who = w.next();
  // Which way out, of several: `leave near ...` names none.
  if (s.what == SoloDo::leave && !w.over() && w.all[w.at] != "near") s.who = w.next();
  if (named && s.who.empty()) return verb + " wants a name";
  if (s.what == SoloDo::stand) {
    if (!w.spot(s.spot)) return "stand wants a place: x y z";
    s.has_spot = true;
  }
  if (s.what == SoloDo::ride) {
    if (w.next() != "to" || !w.spot(s.spot)) return "ride wants where it goes: to x y z";
    s.has_spot = true;
  }
  while (!w.over()) {
    const std::string more(w.next());
    if (more == "near" && s.what != SoloDo::stand && s.what != SoloDo::ride) {
      if (!w.spot(s.spot)) return "near wants a place: x y z";
      s.has_spot = true;
    } else if (more == "from" && (s.what == SoloDo::work || s.what == SoloDo::slay)) {
      if (!w.spot(s.from)) return "from wants a place: x y z";
      s.has_from = true;
    } else if (more == "stay" && s.what == SoloDo::stand) {
      if (!w.number(s.stay) || s.stay < 0) return "stay wants seconds";
    } else if (more == "later") {
      s.later = true;
    } else {
      std::string wrong = "'";
      wrong += more;
      wrong += "' says nothing after ";
      wrong += verb;
      return wrong;
    }
  }
  return {};
}

}  // namespace

const char* solo_do_name(SoloDo d) { return kDoNames[static_cast<size_t>(d)]; }

bool solo_plan(std::string_view text, SoloPlan* out, std::string* error) {
  out->steps.clear();
  int line = 0;
  while (!text.empty()) {
    const size_t end = std::min(text.find('\n'), text.size());
    Words w(text.substr(0, end));
    text.remove_prefix(std::min(end + 1, text.size()));
    line++;
    if (w.over()) continue;
    SoloStep s;
    s.line = line;
    if (const std::string wrong = read(w, s); !wrong.empty()) {
      *error = "line " + std::to_string(line) + ": " + wrong;
      return false;
    }
    out->steps.push_back(std::move(s));
  }
  if (out->steps.empty() || out->steps.back().what != SoloDo::leave) {
    SoloStep s;
    s.line = line;
    out->steps.push_back(s);
  }
  return true;
}

std::vector<std::string> solo_plan_lacks(const SoloPlan& plan, std::span<const SoloThing> things) {
  std::vector<std::string> out;
  for (const SoloStep& s : plan.steps) {
    if (s.who.empty() || s.later) continue;
    if (std::ranges::none_of(things, [&](const SoloThing& t) { return s.means(t); }))
      out.push_back("line " + std::to_string(s.line) + ": " + s.who);
  }
  return out;
}

}  // namespace ge::shooterbots
