// The drop-down console's completion, defined: what the input line names (a command, a cvar, a
// cvar's value), the suggestions and the hint under it, TAB and its list.
//
// ge:summary The console's completion: values typed, suggestions, hints, TAB and the list
// ge:keywords console complete completion tab suggest hint matches value-typed tab-list
// ge:keywords spellings alias
// ge:skill console
// ge:test tests/console_view_test.cpp
#include "console/view.hpp"

#include <algorithm>
#include <cctype>

#include "console/lex.hpp"
#include "console/preset.hpp"
#include "console/tab_list.hpp"
#include "console/words.hpp"

namespace ge::console {

namespace {

// Whether value `v` starts with the typed `part`, any case, a leading quote on either let be.
bool value_starts(std::string_view v, std::string_view part) {
  if (!v.empty() && v[0] == '"') v.remove_prefix(1);
  if (!part.empty() && part[0] == '"') part.remove_prefix(1);
  return lower(v).starts_with(lower(part));
}

std::string joined(const std::vector<std::string>& words, std::string_view between) {
  std::string out;
  for (const std::string& w : words) {
    if (!out.empty()) out += between;
    out += w;
  }
  return out;
}

// "alias a, b": the game spellings of cvar or command `name` ("" none).
std::string spellings_of(const Console& c, std::string_view name) {
  std::vector<std::string> names;
  if (!c.cvars().synonyms_shown()) return {};  // hidden at con_synonyms 2 (and gone at 0)
  for (const Synonym& s : c.cvars().synonyms())
    if (s.part < 0 && s.target != nullptr && s.target->name == name) names.push_back(s.name);
  for (const auto& [syn, target] : c.command_synonyms())
    if (target == name) names.push_back(syn);
  return names.empty() ? std::string() : "alias " + joined(names, ", ");
}

}  // namespace

bool ConsoleView::value_typed(const Cvar*& cvar, std::vector<std::string>& choices,
                              std::string& part, size_t& at) const {
  const bool slash = !input_.empty() && (input_[0] == '/' || input_[0] == '\\');
  if (!slash && (remote_ || chat_mode() == 1 || chat_mode() == 3)) return false;
  const size_t from = slash ? 1 : 0;
  const size_t space = input_.find(' ', from);
  if (space == std::string::npos || space == from) return false;
  const std::string name = input_.substr(from, space - from);
  const std::string rest = input_.substr(space + 1);
  if (name.find_first_of("\t;") != std::string::npos || rest.find(';') != std::string::npos)
    return false;
  cvar = c_.cvars().find(name);
  if (cvar != nullptr) {
    if (rest.find_first_of(" \t") != std::string::npos) return false;
    choices = value_choices(*cvar);
  } else {  // a word's own values (an item's name), quoted when it has a space
    choices = c_.arg_values(name);
    for (std::string& v : choices)
      if (v.find(' ') != std::string::npos) v.insert(0, 1, '"').push_back('"');
  }
  if (choices.empty()) return false;
  part = rest;
  at = space + 1;
  return true;
}

size_t ConsoleView::suggest_at() const {
  const Cvar* cvar = nullptr;
  std::vector<std::string> choices;
  std::string part;
  size_t at = 0;
  if (value_typed(cvar, choices, part, at)) return at;
  return !input_.empty() && (input_[0] == '/' || input_[0] == '\\') ? 1 : 0;
}

std::vector<Suggestion> ConsoleView::suggestions() const {
  std::vector<Suggestion> out = matches();
  if (suggest_ <= 0) out.clear();
  if (static_cast<int32_t>(out.size()) > suggest_) out.resize(static_cast<size_t>(suggest_));
  return out;
}

std::vector<Suggestion> ConsoleView::matches() const {
  std::vector<Suggestion> out;
  if (history_at_ >= 0) return out;  // a recalled line: the arrows walk on
  const Cvar* typed = nullptr;
  std::vector<std::string> choices;
  std::string part;
  size_t at = 0;
  if (value_typed(typed, choices, part, at)) {  // the values, in their own order
    for (const std::string& v : choices) {
      if (!value_starts(v, part)) continue;
      Suggestion s;
      s.name = v;
      s.kind = Suggestion::Kind::value;
      if (typed != nullptr) {
        s.detail = value_meaning(*typed, v);
        if (v == typed->value) s.detail = s.detail.empty() ? "now" : s.detail + " (now)";
      }
      out.push_back(std::move(s));
    }
    return out;
  }
  const std::string h = head();
  if (h.empty()) return out;
  const auto described = [&](Suggestion& s, const Cvar& v) {
    s.kind = Suggestion::Kind::cvar;
    s.detail = v.value;
    s.choices = joined(value_choices(v), ", ");
    if (v.help.empty() && c_.created_at(v.name) != nullptr) s.note = "not a game setting";
  };
  for (const std::string& name : c_.complete(h)) {
    Suggestion s;
    s.name = name;
    if (const Cvar* v = c_.cvars().find(name)) {
      described(s, *v);
    } else if (const auto a = c_.aliases().find(name); a != c_.aliases().end()) {
      s.kind = Suggestion::Kind::alias;
      s.detail = a->second.body;
    } else if (const auto m = c_.commands().find(name); m != c_.commands().end()) {
      s.detail = m->second.help;
      // A preset's level is computed from the cvars it writes: shown as a setting's value is.
      if (const auto p = c_.presets().find(name); p != c_.presets().end())
        s.detail = "= " + preset_now(c_.cvars(), *p->second) + "  " + s.detail;
    }
    if (s.kind != Suggestion::Kind::alias && s.note.empty()) s.note = spellings_of(c_, name);
    out.push_back(std::move(s));
  }
  // A game's spellings: its name for one of ours, said so.
  const std::string p = lower(h);
  const auto listed = [&out](const std::string& name) {
    return std::any_of(out.begin(), out.end(), [&](const Suggestion& s) { return s.name == name; });
  };
  // Other games' spellings complete only while they are shown (con_synonyms 1).
  const bool shown = c_.cvars().synonyms_shown();
  for (const Synonym& syn : c_.cvars().synonyms()) {
    if (!shown || syn.part >= 0 || syn.target == nullptr || syn.target->retired ||
        syn.name.compare(0, p.size(), p) != 0 || listed(syn.name))
      continue;
    Suggestion s;
    s.name = syn.name;
    described(s, *syn.target);
    s.note = "alias of " + syn.target->name;
    out.push_back(std::move(s));
  }
  for (const auto& [syn, target] : c_.command_synonyms()) {
    if (!shown || syn.compare(0, p.size(), p) != 0 || listed(syn)) continue;
    Suggestion s;
    s.name = syn;
    if (const auto m = c_.commands().find(target); m != c_.commands().end())
      s.detail = m->second.help;
    s.note = "alias of " + target;
    out.push_back(std::move(s));
  }
  for (Suggestion& s : out) {
    const auto u = uses_.find(s.name);
    s.uses = u == uses_.end() ? 0 : u->second;
  }
  std::stable_sort(out.begin(), out.end(), [](const Suggestion& a, const Suggestion& b) {
    if (a.uses != b.uses) return a.uses > b.uses;
    if (a.name.size() != b.name.size()) return a.name.size() < b.name.size();
    return a.name < b.name;
  });
  return out;
}

std::string ConsoleView::shared() const {
  const std::vector<Suggestion> all = matches();
  if (all.empty()) return "";
  std::string common = all[0].name;
  for (const Suggestion& m : all) {
    size_t n = 0;
    while (n < common.size() && n < m.name.size() &&
           std::tolower(static_cast<unsigned char>(common[n])) ==
               std::tolower(static_cast<unsigned char>(m.name[n])))
      ++n;
    common.resize(n);
  }
  return common;
}

std::string ConsoleView::hint() const {
  const std::vector<Suggestion> s = suggestions();
  if (s.empty()) return "";
  const size_t typed = input_.size() - std::min(input_.size(), suggest_at());
  // What Tab adds: the selected row's rest, else the rest every match shares.
  const std::string name =
      selected_ >= 0
          ? s[static_cast<size_t>(std::min<int>(selected_, static_cast<int>(s.size()) - 1))].name
          : shared();
  return name.size() > typed ? name.substr(typed) : "";
}

void ConsoleView::tab() {
  const std::vector<Suggestion> all = matches();
  if (all.empty()) return;
  if (selected_ >= 0 || all.size() == 1) {  // a row chosen, or the one match: taken
    accept();
    return;
  }
  // Several: the word completed to what every match shares, the list kept open; with nothing
  // more to add, Tab steps into the list (Tab again takes the row, Down walks on).
  const std::string common = shared();
  const size_t at = std::min(input_.size(), suggest_at());
  if (common.size() > input_.size() - at) {
    input_ = input_.substr(0, at) + common;
    cursor_ = input_.size();
  } else {
    selected_ = 0;
  }
}

bool ConsoleView::accept() {
  const std::vector<Suggestion> s = suggestions();
  if (s.empty()) return false;
  const Suggestion& pick = s[static_cast<size_t>(std::max(selected_, 0))];
  if (pick.kind == Suggestion::Kind::value) {
    input_ = input_.substr(0, suggest_at()) + pick.name;
  } else {
    const bool slash = input_[0] == '/';
    input_ = (slash ? "/" : "") + pick.name + " ";
  }
  cursor_ = input_.size();
  selected_ = -1;
  return true;
}

void ConsoleView::tab_list() {
  cursor_ = input_.size();
  const TabList t =
      ge::console::tab_list(c_, input_, head(), list_mode, list_threshold, tab_asked_);
  input_ = t.input;
  cursor_ = input_.size();
  if (!t.echo.empty()) add(LineKind::command, t.echo);
  for (const std::string& line : t.lines) add(LineKind::output, line);
}

}  // namespace ge::console
