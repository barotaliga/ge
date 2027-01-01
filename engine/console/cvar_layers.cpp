// The cvar registry's layers (cvar.hpp § LAYERS AND ONE NAME, ONE MEANING): a name meeting one an
// earlier layer registered, by what its spec declares (`same`, `own`, or a clash), and a layer
// taken away again; and SCOPES, a setting's value per game over its common one.
// voice: agent (a clash is read by tests and agents, never printed to a player)
//
// ge:summary Cvar layers: same-named settings met by declaration, clashes recorded, a layer dropped
// ge:keywords cvar-layer layer drop_layer overlap clash same own set-aside retired one-name
// ge:keywords per-game-cvar game-scope shadow meet scope scoped set_scope set_scoped override
// ge:keywords per-game-override unset_scoped split_scoped
// ge:skill console
// ge:test tests/console_cvar_layers_test.cpp
#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "console/cvar.hpp"
#include "console/words.hpp"

namespace ge::console {

void Cvars::set_layer(std::string_view layer) { layer_ = lower(layer); }

std::string clash_text(const CvarClash& c) {
  const auto named = [](const std::string& l) { return l.empty() ? std::string("(none)") : l; };
  return "cvar " + c.name + ": layer " + named(c.layer) + " registered the name layer " +
         named(c.earlier_layer) + " already has (" + c.why + "), so it was not merged: \"" +
         c.earlier_help + "\" stays, \"" + c.help +
         "\" is not reachable; next: give the later spec .overlap = Overlap::same if both are one "
         "setting, Overlap::own if it is the game's own meaning of the name, or rename it "
         "(docs/porting-games.md § One name, one meaning)";
}

Cvar& Cvars::meet(Cvar& c, const CvarSpec& spec, CvarTarget target) {
  const auto clash = [&](std::string why) -> Cvar& {
    clashes_.push_back({.name = c.name,
                        .earlier_layer = c.layer,
                        .layer = layer_,
                        .earlier_help = c.help,
                        .help = std::string(spec.help),
                        .why = std::move(why)});
    return c;
  };
  if (spec.overlap == Overlap::none) return clash("no overlap declared");
  // A copy of the definition as it stands, to come back when this layer is dropped.
  auto was = std::make_shared<Cvar>(c);
  was->earlier.clear();
  if (spec.overlap == Overlap::same) {
    // One setting: it must read its text the same way, or it is not the same.
    if (spec.kind != c.kind) return clash("same declared, but another kind");
    c.earlier.push_back({layer_, std::move(was), Overlap::same});
    const std::string value = c.value;
    const bool keep = c.explicit_set;
    c.fallback = std::string(spec.fallback);
    c.help = std::string(spec.help);
    c.values = std::string(spec.values);
    c.related = std::string(spec.related);
    c.flags = spec.flags | (c.flags & kArchive);
    c.min = c.kind == CvarKind::boolean ? 0 : spec.min;
    c.max = c.kind == CvarKind::boolean ? 1 : spec.max;
    if (target.index() != 0) c.also.push_back(target);
    c.layer = layer_;
    store(c, spec.fallback);
    c.fallback = c.value;
    if (keep) store(c, value);  // the player's own value stays, under the new range
    c.below = c.value;
    ++c.revision;
    return c;
  }
  // The game's own meaning: the earlier setting waits, unreachable, and its field keeps its value.
  std::vector<CvarEarlier> earlier = std::move(c.earlier);
  earlier.push_back({layer_, std::move(was), Overlap::own});
  const uint32_t revision = c.revision;
  c.also.clear();
  c.layer = layer_;
  define(c, spec, target);
  c.earlier = std::move(earlier);
  c.below = c.value;
  c.revision = revision + 1;
  traced(c, c.value, Source::code, SetResult::changed, "the game's own meaning of the name");
  return c;
}

int Cvars::drop_layer(std::string_view layer) {
  const std::string key = lower(layer);
  int touched = 0;
  for (auto& c : all_) {
    bool hit = false;
    // What the layer replaced or set aside comes back, newest first, with its value and fields.
    while (!c->earlier.empty() && c->earlier.back().layer == key) {
      std::shared_ptr<Cvar> was = std::move(c->earlier.back().was);
      // One setting (`same`): a value the player set stays, under the earlier range and default.
      // One only the game's own files gave it goes with the game.
      const bool keep = c->earlier.back().how == Overlap::same && c->explicit_set &&
                        !left_by_files(*c, player_value(*c, scope_));
      const std::string value = c->value;
      const std::string fallback = c->shipped.value_or(c->fallback);
      const std::optional<std::string> said = c->said;
      const bool chosen = c->default_chosen;
      std::vector<CvarEarlier> rest = std::move(c->earlier);
      rest.pop_back();
      const uint32_t revision = c->revision;
      std::map<std::string, std::string> scoped = std::move(c->scoped);  // the player's, kept
      std::set<std::string> scoped_chosen = std::move(c->scoped_chosen);
      std::string common = std::move(c->common);
      std::set<std::string> waiting = std::move(c->scoped_waiting);
      const bool for_next_game = c->for_next_game;
      *c = *was;
      c->scoped_waiting = std::move(waiting);
      c->for_next_game = for_next_game;
      c->scoped = std::move(scoped);
      c->scoped_chosen = std::move(scoped_chosen);
      c->common = std::move(common);
      c->earlier = std::move(rest);
      if (keep) {
        store(*c, value);
        c->explicit_set = true;
        c->default_chosen = chosen || (c->value == c->fallback && c->fallback != fallback);
        forget_shipped(*c);
        c->said = said;
      } else if (left_by_files(*c, player_value(*c, scope_))) {
        put_back(*c);
        forget_shipped(*c);
      }
      c->revision = revision + 1;
      write_fields(*c);
      if (c->value != value)
        traced(*c, c->value, Source::code, SetResult::changed, "another game was loaded");
      hit = true;
    }
    if (!hit && c->layer == key && !c->retired) {
      c->retired = true;
      c->has_latched = false;
      c->latched.clear();
      hit = true;
    }
    if (hit) ++touched;
  }
  // Its other names for settings (a game's own spelling of one) go with it.
  const size_t names = synonyms_.size();
  std::erase_if(synonyms_, [&key](const Synonym& s) { return s.layer == key; });
  return touched + static_cast<int>(names - synonyms_.size());
}

// THE GAME'S OWN DEFAULTS (cvar.hpp).

const std::string& player_value(const Cvar& c, const std::string& scope) {
  if (!c.scoped.empty() && c.scoped.count(scope) != 0) return c.common;
  if (c.lock) return c.lock->wanted;
  if ((c.flags & kUserInfo) != 0) return c.value;
  return !c.implied_by.empty() ? c.below : c.has_latched ? c.latched : c.value;
}

namespace {

// As numbers when both are, else to the letter: a name's capitals are the player's.
bool same_text(std::string_view a, std::string_view b) {
  double x = 0, y = 0;
  return a == b || (parse_number(a, x) && parse_number(b, y) && x == y);
}

}  // namespace

bool left_by_files(const Cvar& c, std::string_view value) {
  const auto is = [value](const std::optional<std::string>& said) {
    return said && same_text(*said, value);
  };
  return is(c.shipped) && !is(c.said);
}

void Cvars::forget_shipped(Cvar& c) {
  c.shipped.reset();
  c.shipped_by.clear();
  c.shipped_under.clear();
}

void Cvars::mark_said(Cvar& c, std::string_view text) {
  if (applying_) return;  // a scope's own value, not the common one
  if (defaults_) {
    const std::string under = c.own_default();
    c.shipped = std::string(text);
    const bool pack = !pack_.empty() && !same_text(text, under);
    c.shipped_by = pack ? pack_ : std::string();
    c.shipped_under = pack ? under : std::string();
  } else if (config_ || noting_said_) {
    c.said = std::string(text);
  }
}

void Cvars::settle_scopes(Cvar& c, std::string_view value, Source source) {
  if (c.scoped.empty() || applying_) return;
  // Typed: the common value, and the loaded scope's own given up for it.
  if (!config_ && source == Source::local) c.scoped.erase(scope_);
  if (c.scoped.count(scope_) == 0) c.common = std::string(value);
}

void Cvars::put_back(Cvar& c) {
  const Kept<bool> untraced(untraced_);
  untraced_ = true;
  const std::string was = c.value;
  c.explicit_set = false;
  c.spelled.clear();
  if ((c.flags & kCreated) != 0 && meta(c.name) == nullptr) {
    remove_created(c.name);  // the last game's own variable: gone with it
  } else if (!c.scoped.empty() && c.scoped.count(scope_) != 0) {
    c.common = c.fallback;
  } else if (c.lock) {
    set(c, std::string(c.fallback), Source::code);
  } else if (!c.implied_by.empty()) {
    c.below = c.fallback;
  } else if ((c.flags & kLatch) != 0) {
    c.below = c.fallback;
    c.has_latched = c.value != c.fallback;
    c.latched = c.has_latched ? c.fallback : std::string();
  } else {
    store(c, std::string(c.fallback));
    c.below = c.value;
  }
  untraced_ = false;
  if (c.value != was && !c.retired)
    traced(c, c.value, Source::code, SetResult::changed, "another game was loaded");
}

void Cvars::begin_defaults() {
  for (auto& c : all_) {
    if (!c->shipped && !c->said) continue;
    const std::string value = player_value(*c, scope_);
    if (!c->retired && left_by_files(*c, value))
      put_back(*c);
    else if (c->explicit_set && value == c->fallback && c->shipped.value_or(value) != value)
      c->default_chosen = true;  // the player's choice over that game's: said still
    forget_shipped(*c);
    c->said.reset();
  }
  defaults_ = true;
  pack_.clear();
}

void Cvars::keep_defaults() {
  defaults_ = false;
  pack_.clear();
  for (auto& c : all_)
    if (c->shipped && !c->retired) drop_leftover(scope_, c->name, c->game_default());
}

// SCOPES (cvar.hpp).

bool Cvars::split_scoped(std::string_view name, std::string& scope, std::string& base) const {
  const size_t colon = name.find(':');
  if (colon == std::string_view::npos || colon == 0 || colon + 1 >= name.size()) return false;
  scope = lower(name.substr(0, colon));
  base = lower(name.substr(colon + 1));
  // The word is the game's as a file's `scope` names it ("q2" for baseq2); one nobody knows stays.
  if (std::string named = scope_named(scope); !named.empty()) scope = std::move(named);
  if (scope == "game") scope = scope_;
  return !scope.empty() && valid_name(scope) && valid_name(base);
}

bool Cvars::goes_to_game(const Cvar& c, Source source) const {
  return (c.flags & kPerGame) != 0 && source == Source::local && !applying_ &&
         (!config_ || own_config_);
}

int Cvars::give_shared_to(std::string_view scope, std::span<const std::string_view> all) {
  const std::string key = lower(scope);
  int moved = 0;
  for (auto& c : all_) {
    if ((c->flags & kPerGame) == 0 || c->retired || c->for_next_game || key.empty()) continue;
    const std::string common = c->scoped.empty() ? c->value : c->common;
    if (common == c->fallback) continue;
    const auto give = [&](const std::string& game) {
      if (c->scoped.count(game) == 0) set_scoped(game, c->name, common, Source::local);
    };
    give(key);
    if ((c->flags & kOldToAll) != 0)
      for (const std::string_view game : all) give(lower(game));
    c->common = c->fallback;
    if (c->scoped.count(scope_) == 0) {
      store(*c, c->fallback);
      c->below = c->value;
      traced(*c, c->value, Source::code, SetResult::changed, "each game keeps its own now");
    }
    c->said.reset();
    ++moved;
  }
  return moved;
}

void Cvars::set_scope(std::string_view scope) {
  scope_ = lower(scope);
  for (auto& c : all_) {
    if (std::exchange(c->for_next_game, c->for_next_game && scope_.empty())) {
      if (scope_.empty()) continue;
      const std::string typed = c->scoped.empty() ? c->value : c->common;
      set_scoped(scope_, c->name, typed, Source::local);
      c->common = c->fallback;
    }
    c->scoped_waiting.erase(scope_);
    if (c->scoped.empty()) continue;
    const auto it = c->scoped.find(scope_);
    // One set before its game loaded may be a word this game's list lacks: the common one then.
    std::string listed;
    const bool own = it != c->scoped.end() && takes_word(*c, it->second, listed);
    const std::string& want = own ? listed : c->common;
    if (want == c->value) continue;
    store(*c, want);
    c->below = c->value;
  }
}

void Cvars::set_scope_names(const std::vector<std::string>& names) {
  scope_names_.clear();
  for (const std::string& n : names)
    if (!n.empty()) scope_names_.push_back(lower(n));
}

void Cvars::know_scope(std::string_view name, std::string_view scope) {
  known_scopes_[lower(name)] = lower(scope);
}

bool Cvars::in_scope(std::string_view name) const {
  const std::string key = lower(name);
  return key == "game" || (!scope_.empty() && key == scope_) ||
         std::find(scope_names_.begin(), scope_names_.end(), key) != scope_names_.end();
}

std::string Cvars::scope_named(std::string_view name) const {
  std::string key = lower(name);
  if (in_scope(key)) return scope_.empty() ? key : scope_;
  if (const auto at = known_scopes_.find(key); at != known_scopes_.end()) return at->second;
  for (const auto& [id, scope] : known_scopes_)
    if (scope == key) return key;
  return known_scopes_.empty() ? key : std::string();
}

SetResult Cvars::set_scoped(std::string_view scope, std::string_view name, std::string_view value,
                            Source source, bool chosen) {
  Cvar* c = find(name);
  if (c == nullptr) return SetResult::unknown;
  const std::string key = lower(scope);
  const Kept<std::string> for_game(trace_scope_);  // THE TRACE
  trace_scope_ = key;
  std::string word;
  if (key == scope_ && source == Source::local && !takes_word(*c, value, word)) {
    c->unlisted = std::string(value);
    traced(*c, value, source, SetResult::unlisted);
    return SetResult::unlisted;
  }
  if (!chosen && key == scope_ && c->shipped && same_text(*c->shipped, value)) {  // LEFTOVERS
    unset_scoped(key, name);
    traced(*c, value, source, SetResult::same);
    return SetResult::same;
  }
  if (c->scoped.empty()) c->common = c->value;
  if (chosen)
    c->scoped_chosen.insert(key);
  else
    c->scoped_chosen.erase(key);
  c->scoped[key] = std::string(value);
  if (key != scope_) {  // kept for when that game loads
    if ((c->flags & kPerGame) != 0) c->scoped_waiting.insert(key);
    traced(*c, value, source, SetResult::changed);
    return SetResult::changed;
  }
  applying_ = true;
  const SetResult r = set(*c, value, source);
  applying_ = false;
  c->scoped[key] = c->value;  // as stored: clamped, normalised
  // PER GAME: put back to its default, with no common value under it, it is no value of its own.
  if ((c->flags & kPerGame) != 0 && c->value == c->fallback && c->common == c->fallback)
    unset_scoped(key, c->name);
  return r;
}

bool Cvars::drop_leftover(std::string_view scope, std::string_view name, std::string_view value) {
  const Cvar* c = find(name);
  if (c == nullptr) return false;
  const std::string key = lower(scope);
  const auto it = c->scoped.find(key);
  if (it == c->scoped.end() || c->scoped_chosen.count(key) != 0 || !same_text(it->second, value))
    return false;
  return unset_scoped(key, name);
}

bool Cvars::unset_scoped(std::string_view scope, std::string_view name) {
  Cvar* c = find(name);
  if (c == nullptr || c->scoped.erase(lower(scope)) == 0) return false;
  if (lower(scope) == scope_) {
    store(*c, c->common);
    c->below = c->value;
  }
  return true;
}

}  // namespace ge::console
