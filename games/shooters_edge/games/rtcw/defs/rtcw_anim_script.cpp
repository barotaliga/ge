// Reads a figure's animation script and looks its items up (rtcw_anim_script.hpp).
//
// voice: agent (a figure file's faults: whoever writes or checks the file reads them in the
// log and the labs; docs/architecture.md § Player text).
//
// ge:summary Reads Return to Castle Wolfenstein's animation script and finds the item that holds
// ge:keywords rtcw animation-script wolfanim-script read_rtcw_anim_script condition define
// ge:skill classic morph
// ge:test tests/rtcw_anim_script_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"

#include <string>

#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"

namespace ge::classic {

namespace {

using rtcw_anim::same;
using rtcw_anim::whole;
using rtcw_anim::Words;
using Names = std::span<const std::string_view>;

constexpr std::string_view kUnknown = "(unknown)";

constexpr std::string_view kSingleWeapons[] = {
    kUnknown,
    "Knife",
    "Luger",
    "MP40",
    "Mauser Rifle",
    "FG42 Paratroop Rifle",
    "Grenade",
    "Panzerfaust",
    "Venom",
    "Flamethrower",
    "Tesla Gun",
    "Colt",
    "Thompson",
    "",
    "Pineapple",
    "Sniper Scope",
    "Snooper Rifle",
    "FG42 Scope",
    "Sten",
    "sp5 pistol",
    "Dual Colts",
    kUnknown,
    "Dynamite Weapon",
    "MonsterAttack1",
    "MonsterAttack2",
    "MonsterAttack3",
    "Gauntlet",
    kUnknown,
    kUnknown,
    kUnknown,
    "nopickup(WP_MORTAR)",
    kUnknown,
};
constexpr std::string_view kMultiWeapons[] = {
    kUnknown,          "Knife",
    "Luger",           "MP40",
    "Mauser Rifle",    kUnknown,
    "Grenade",         "Panzerfaust",
    "Venom",           "Flamethrower",
    kUnknown,          kUnknown,
    "Other Knife",     "Colt",
    "Thompson",        kUnknown,
    kUnknown,          "Pineapple",
    kUnknown,          "Sniper Scope",
    kUnknown,          kUnknown,
    kUnknown,          kUnknown,
    kUnknown,          "Sten",
    "Syringe",         "Ammo Pack",
    "Artillery",       kUnknown,
    kUnknown,          kUnknown,
    "Dynamite Weapon", "Dynamite Weapon",
    kUnknown,          kUnknown,
    kUnknown,          kUnknown,
    "smokeTrail",      kUnknown,
    kUnknown,          "nopickup(WP_MORTAR)",
    kUnknown,          "medicheal",
    "Special",         "smokeGrenade",
    "Binoculars",
};

constexpr std::string_view kStates[] = {"relaxed", "query", "alert", "combat"};
constexpr std::string_view kMovetypes[] = {
    "** unused **", "idle",      "idlecr",   "walk",    "walkbk",    "walkcr",
    "walkcrbk",     "run",       "runbk",    "swim",    "swimbk",    "straferight",
    "strafeleft",   "turnright", "turnleft", "climbup", "climbdown", "fallen",
};
constexpr std::string_view kEvents[] = {
    "pain",   "death",           "fireweapon",   "jump",         "jumpbk",
    "land",   "dropweapon",      "raiseweapon",  "climbmount",   "climbdismount",
    "reload", "pickupgrenade",   "kickgrenade",  "query",        "inform_friendly_of_enemy",
    "kick",   "revive",          "firstsight",   "roll",         "flip",
    "dive",   "prone_to_crouch", "bulletimpact", "inspectsound",
};
constexpr std::string_view kParts[] = {"** unused **", "legs", "torso", "both"};
constexpr std::string_view kConds[] = {
    "weapons",  "enemy_position", "enemy_weapon",   "underwater",   "mounted",
    "movetype", "underhand",      "leaning",        "impact_point", "crouching",
    "stunned",  "firing",         "short_reaction", "enemy_team",   "parachute",
    "charging", "secondlife",     "health_level",   "defense",      "special_condition",
};
constexpr std::string_view kPositions[] = {"** unused **", "behind", "infront", "right", "left"};
constexpr std::string_view kMounted[] = {"** unused **", "mg42"};
constexpr std::string_view kLeaning[] = {"** unused **", "right", "left"};
constexpr std::string_view kImpacts[] = {"** unused **",  "head",       "chest",
                                         "gut",           "groin",      "shoulder_right",
                                         "shoulder_left", "knee_right", "knee_left"};
constexpr std::string_view kTeams[] = {"nazi",   "allies", "monster", "spare1",
                                       "spare2", "spare3", "spare4",  "neutral"};
constexpr std::string_view kHealth[] = {"1", "2", "3"};
constexpr std::string_view kSpecials[] = {"** unused **", "escape1_cutscene_1", "vill1_karl",
                                          "vill1_kessler"};
constexpr std::string_view kSections[] = {"defines", "animations", "canned_animations",
                                          "statechanges", "events"};
enum Section : uint8_t {
  kDefineSection,
  kAnimSection,
  kCannedSection,
  kChangeSection,
  kEventSection
};

constexpr size_t kDefineBytes = 10000;  // the names of every define, each with its end byte
constexpr int kDeepest = 3;             // brace levels

// The first place of `word` in `names` without regard to case, or -1.
int find(Names names, std::string_view word) {
  for (size_t i = 0; i < names.size(); ++i)
    if (same(names[i], word)) return int(i);
  return -1;
}

void set_bit(std::array<uint32_t, 2>& bits, int n) { bits[size_t(n) / 32] |= 1u << (n % 32); }

// The names of a condition's values; none for a plain mark.
Names named_values(int cond, RtcwRelease release) {
  switch (cond) {
    case kRtcwCondWeapons:
    case kRtcwCondEnemyWeapon:
      return rtcw_anim_weapon_names(release);
    case kRtcwCondEnemyPosition:
      return kPositions;
    case kRtcwCondMovetype:
      return Names(kMovetypes).first(size_t(rtcw_movetypes(release)));
    case kRtcwCondMounted:
      return kMounted;
    case kRtcwCondLeaning:
      return kLeaning;
    case kRtcwCondImpactPoint:
      return kImpacts;
    case kRtcwCondEnemyTeam:
      return kTeams;
    case kRtcwCondHealthLevel:
      return kHealth;
    case kRtcwCondSpecialCondition:
      return kSpecials;
    default:
      return {};
  }
}

struct Define {
  std::string name;
  std::array<uint32_t, 2> bits{};
};

// A bit condition's values are terms: a phrase (its words joined by single spaces) closed by a
// joint (`and`, `minus` or its synonym `not`), a comma, or the line's end. A `none` anywhere sets
// the unused bit at once and is no word of a phrase; `none,` also ends the condition, dropping the
// phrase it interrupts.
enum class Close : uint8_t { kAnd, kMinus, kComma, kLine, kNoneComma };

struct Term {
  std::string phrase;
  Close close = Close::kLine;
};

class Reader {
 public:
  Reader(std::string_view text, RtcwRelease release, RtcwAnimTable& table, RtcwAnimScript& out)
      : w_(text), release_(release), table_(table), out_(out) {}

  bool read(std::string* why);

 private:
  bool fail(const std::string& what) {
    if (fault_.empty()) fault_ = "line " + std::to_string(w_.line()) + ": " + what;
    return false;
  }
  Names values_of(int cond) const { return named_values(cond, release_); }
  Names conds() const { return Names(kConds).first(size_t(rtcw_conds(release_))); }
  Term term(std::array<uint32_t, 2>& result);
  bool phrase_bits(int cond, const std::string& phrase, std::array<uint32_t, 2>& pool);
  bool bits(int cond, std::array<uint32_t, 2>& result);
  bool conditions(RtcwAnimItem& item);
  bool commands(RtcwAnimItem& item);
  bool new_item(RtcwAnimList& list);
  bool define();

  Words w_;
  RtcwRelease release_;
  RtcwAnimTable& table_;
  RtcwAnimScript& out_;
  std::string fault_;
  std::array<std::vector<Define>, kRtcwMostConds> defines_{};
  size_t define_bytes_ = 0;
  int movetype_ = kRtcwMoveNone;  // the movetype whose commands are read in `animations`
  int event_ = -1;                // the event whose commands are read in `events`
  RtcwAnimList* list_ = nullptr;
};

Term Reader::term(std::array<uint32_t, 2>& result) {
  Term t;
  for (;;) {
    const std::string_view word = w_.word(true);
    if (word.empty()) {
      w_.back();
      return t;
    }
    if (word == ",") {
      t.close = Close::kComma;
      return t;
    }
    const bool none = same(word, "none"), none_comma = same(word, "none,");
    if (none || none_comma) {
      set_bit(result, 0);
      if (none) continue;
      t.close = Close::kNoneComma;
      return t;
    }
    if (same(word, "and") || same(word, "minus") || same(word, "not")) {
      t.close = same(word, "and") ? Close::kAnd : Close::kMinus;
      return t;
    }
    const bool comma = word.back() == ',';
    if (!t.phrase.empty()) t.phrase += ' ';
    t.phrase += word.substr(0, word.size() - (comma ? 1 : 0));
    if (comma) {
      t.close = Close::kComma;
      return t;
    }
  }
}

// The bits a phrase names, into `pool`: `all` and a define replace the pool, a value's own name
// adds its bit to it (names gather until an `all` or a define).
bool Reader::phrase_bits(int cond, const std::string& phrase, std::array<uint32_t, 2>& pool) {
  if (same(phrase, "all")) {
    pool = {~0u, ~0u};
    return true;
  }
  for (const Define& d : defines_[size_t(cond)]) {
    if (same(d.name, phrase)) {
      pool = d.bits;
      return true;
    }
  }
  const int n = find(values_of(cond), phrase);
  if (n < 0)
    return fail("'" + phrase + "' is no value of " + std::string(kConds[cond]) +
                " and no define; next: spell it as the game names it, or define it");
  set_bit(pool, n);
  return true;
}

// One bit condition's values folded into `result`: each term's bits added, or taken away once a
// `minus` has been read (it holds for the rest of the condition).
bool Reader::bits(int cond, std::array<uint32_t, 2>& result) {
  result[0] = 0;  // the shipped game clears only the first word
  std::array<uint32_t, 2> pool{};
  bool take_away = false;
  for (;;) {
    const Term t = term(result);
    if (t.close == Close::kNoneComma) return true;
    if (t.phrase.empty()) {
      if (t.close == Close::kLine) return true;
      if (t.close == Close::kMinus) {
        take_away = true;
        continue;
      }
      if (t.close == Close::kComma)
        return fail("a condition ends before its value; next: name a value before the comma");
      return fail("'and' where a value was due; next: name a value before it");
    }
    if (!phrase_bits(cond, t.phrase, pool)) return false;
    for (size_t i = 0; i < 2; ++i)
      result[i] = take_away ? result[i] & ~pool[i] : result[i] | pool[i];
    if (t.close == Close::kMinus) take_away = true;
    if (t.close == Close::kComma || t.close == Close::kLine) return true;
  }
}

bool Reader::conditions(RtcwAnimItem& item) {
  std::array<uint32_t, 2> value{};  // carried from one condition to the next
  for (;;) {
    const std::string_view word = w_.word(true);
    if (word.empty()) break;
    if (same(word, "default")) return true;
    const int cond = find(conds(), word);
    if (cond < 0)
      return fail("'" + std::string(word) +
                  "' is no condition; next: write default or a condition");
    if (rtcw_cond_is_bits(cond)) {
      if (!bits(cond, value)) return false;
    } else if (const Names names = values_of(cond); !names.empty()) {
      std::string token(w_.word(true));
      if (token.empty())
        return fail(std::string(kConds[cond]) + " ends the line; next: give it a value");
      if (token.back() == ',') token.pop_back();
      const int n = find(names, token);
      if (n < 0)
        return fail("'" + token + "' is no value of " + std::string(kConds[cond]) +
                    "; next: spell it as the game names it");
      value[0] = uint32_t(n);
    } else {
      value[0] = 1;
    }
    item.conditions.push_back({uint8_t(cond), value});
  }
  if (item.conditions.empty()) return fail("no conditions; next: write default or a condition");
  return true;
}

bool Reader::commands(RtcwAnimItem& item) {
  RtcwAnimCommand* command = nullptr;
  int part = 0;
  for (;;) {
    const std::string_view word = w_.word(part >= 1);  // a second part only on the same line
    if (word.empty()) break;
    if (word == "}") {
      w_.unread();
      break;
    }
    if (part == 0) {
      if (int(item.commands.size()) >= kRtcwMostCommands)
        return fail("more than " + std::to_string(kRtcwMostCommands) +
                    " commands in one item; next: split the item");
      item.commands.emplace_back();
      command = &item.commands.back();
    }
    const int body = find(kParts, word);
    command->part[size_t(part)] = int8_t(body);
    if (body > 0) {
      const std::string_view name = w_.word(true);
      if (name.empty()) return fail("a part with no clip; next: name the clip after it");
      const int clip = rtcw_clip_index(table_, name);
      if (clip < 0)
        return fail("'" + std::string(name) +
                    "' is no clip of the table; next: add it to wolfanim.cfg");
      command->clip[size_t(part)] = int16_t(clip);
      RtcwClip& c = table_.clips[size_t(clip)];
      command->duration[size_t(part)] = int16_t(c.duration_ms);
      if (movetype_ != kRtcwMoveNone && body != kRtcwPartTorso) c.movetypes |= 1u << movetype_;
      if (event_ == kRtcwEventFireWeapon) {
        c.flags |= kRtcwClipFiring;
        c.initial_ms = 40;
      }
      const std::string_view more = w_.word(true);
      if (!more.empty() && same(more, "duration")) {
        const std::string_view ms = w_.word(true);
        if (ms.empty()) return fail("duration with no time; next: give it in ms");
        command->duration[size_t(part)] = int16_t(whole(ms));
      } else {
        w_.back();
      }
      if (body != kRtcwPartBoth && part++ < 1) continue;
    } else {
      w_.unread();
    }
    for (;;) {
      const std::string_view option = w_.word(true);
      if (option.empty()) break;
      if (same(option, "sound")) {
        const std::string_view sound = w_.word(true);
        if (sound.empty()) return fail("sound with no name; next: name a sound script");
        if (sound.find(".wav") != std::string_view::npos)
          return fail("sound '" + std::string(sound) +
                      "' is a wav file; next: name a sound script");
        command->sound = std::string(sound);
      } else if (release_ == RtcwRelease::kSingle &&
                 (same(option, "showpart") || same(option, "hidepart"))) {
        const std::string_view n = w_.word(true);
        if (n.empty()) return fail(std::string(option) + " with no number; next: give 0 to 7");
        if (whole(n) > 7)
          return fail(std::string(option) + " " + std::string(n) + " is past 7; next: give 0 to 7");
      } else {
        return fail("'" + std::string(option) + "' is no command option; next: write sound <name>");
      }
    }
    part = 0;
  }
  return true;
}

bool Reader::new_item(RtcwAnimList& list) {
  w_.unread();
  if (w_.quoted()) return fail("a quoted word starts a condition; next: write it bare");
  RtcwAnimItem item;
  if (!conditions(item)) return false;
  if (int(list.size()) >= rtcw_most_list_items(release_))
    return fail("more than " + std::to_string(rtcw_most_list_items(release_)) +
                " items in one list; next: fold some together");
  if (int(out_.items.size()) >= rtcw_most_script_items(release_))
    return fail("more than " + std::to_string(rtcw_most_script_items(release_)) +
                " items in the script; next: fold some together");
  list.push_back(int32_t(out_.items.size()));
  out_.items.push_back(std::move(item));
  return true;
}

bool Reader::define() {
  const std::string_view type = w_.word(true);
  if (type.empty())
    return fail("set with no condition; next: write set <condition> <name> = <values>");
  const int cond = find(conds(), type);
  if (cond < 0)
    return fail("'" + std::string(type) + "' is no condition; next: name a bit condition");
  const std::string_view name = w_.word(true);
  if (name.empty()) return fail("set with no name; next: write set <condition> <name> = <values>");
  if (define_bytes_ + name.size() + 1 >= kDefineBytes)
    return fail("the defines' names pass " + std::to_string(kDefineBytes) +
                " bytes; next: shorten them");
  define_bytes_ += name.size() + 1;
  std::vector<Define>& defs = defines_[size_t(cond)];
  if (int(defs.size()) >= kRtcwMostDefines)
    return fail("more than " + std::to_string(kRtcwMostDefines) + " defines of " +
                std::string(kConds[cond]) + "; next: fold some together");
  const std::string_view equals = w_.word(true);
  if (equals != "=")
    return fail("set " + std::string(name) + " has no '='; next: write <name> = <values>");
  Define d{std::string(name), {}};
  if (!bits(cond, d.bits)) return false;
  defs.push_back(std::move(d));
  defines_[kRtcwCondEnemyWeapon] = defines_[kRtcwCondWeapons];
  return true;
}

bool Reader::read(std::string* why) {
  out_ = RtcwAnimScript{};
  out_.release = release_;
  Section mode = kDefineSection;
  std::array<int, kDeepest> at{-1, -1, -1};
  int level = 0;
  RtcwAnimItem* item = nullptr;
  const auto done = [&](bool ok) {
    if (!ok && why) *why = fault_;
    return ok;
  };
  for (;;) {
    const std::string_view word = w_.word();
    if (word.empty()) {
      if (level) return done(fail("the text ends inside braces; next: close every '{'"));
      break;
    }
    const auto unexpected = [&] {
      return done(
          fail("'" + std::string(word) + "' is out of place; next: check the braces round it"));
    };
    if (const int section = find(kSections, word); section >= 0) {
      if (level) return unexpected();
      mode = Section(section);
      movetype_ = kRtcwMoveNone;
      event_ = -1;
      continue;
    }
    if (mode == kDefineSection) {
      if (same(word, "set") && !define()) return done(false);
      continue;
    }
    const bool nested = mode == kAnimSection || mode == kCannedSection;
    const int commands_level = nested ? 3 : 2;
    if (word == "{") {
      if (level >= kDeepest || at[size_t(level)] < 0) return unexpected();
      ++level;
    } else if (word == "}") {
      --level;
      if (level < 0) return unexpected();
      if (level == (nested ? 1 : 0)) list_ = nullptr;
      at[size_t(level)] = -1;
    } else if (level == 0 && at[0] < 0) {
      list_ = nullptr;
      if (mode == kEventSection) {
        const int event = find(kEvents, word);
        if (event < 0)
          return done(fail("'" + std::string(word) + "' is no event; next: name an event"));
        at[0] = event;
        event_ = event;
        list_ = &out_.events[size_t(event)];
      } else {
        const bool change = mode == kChangeSection;
        if (!same(word, change ? "statechange" : "state"))
          return done(fail(std::string("'") + std::string(word) + "' where " +
                           (change ? "statechange" : "state") +
                           " was due; next: start the block with it"));
        int old_state = 0;
        if (change) {
          old_state = find(kStates, w_.word(true));
          if (old_state < 0) return done(fail("no old state; next: write statechange <old> <new>"));
        }
        const int state = find(kStates, w_.word(true));
        if (state < 0) return done(fail("no state; next: name relaxed, query, alert or combat"));
        at[0] = state;
        if (w_.word() != "{") return done(fail("no '{' after the state; next: open its block"));
        ++level;
        if (change) list_ = &out_.state_changes[size_t(old_state)][size_t(state)];
      }
      if (list_) list_->clear();
    } else if (nested && level == 1 && at[1] < 0) {
      const int movetype = find(Names(kMovetypes).first(size_t(rtcw_movetypes(release_))), word);
      if (movetype < 0)
        return done(fail("'" + std::string(word) + "' is no movetype; next: name one"));
      at[1] = movetype;
      if (mode == kAnimSection) {
        list_ = &out_.moves[size_t(at[0])][size_t(movetype)];
        movetype_ = movetype;
      } else {
        list_ = &out_.canned[size_t(at[0])][size_t(movetype)];
      }
      list_->clear();
    } else if (level == commands_level - 1 && at[size_t(level)] < 0) {
      if (!new_item(*list_)) return done(false);
      at[size_t(level)] = 1;
      item = &out_.items.back();
    } else if (level == commands_level) {
      w_.unread();
      if (w_.quoted()) return done(fail("a quoted word starts a command; next: write it bare"));
      if (!commands(*item)) return done(false);
    } else {
      return unexpected();
    }
  }
  return true;
}

}  // namespace

bool rtcw_anim_condition_named(RtcwRelease release, std::string_view cond, std::string_view value,
                               int* cond_out, int* value_out) {
  *cond_out = find(Names(kConds).first(size_t(rtcw_conds(release))), cond);
  if (*cond_out < 0) return false;
  *value_out = find(named_values(*cond_out, release), value);
  return *value_out >= 0;
}

std::span<const std::string_view> rtcw_anim_weapon_names(RtcwRelease release) {
  if (release == RtcwRelease::kSingle) return kSingleWeapons;
  return kMultiWeapons;
}

bool read_rtcw_anim_script(std::string_view text, RtcwRelease release, RtcwAnimTable& table,
                           RtcwAnimScript* out, std::string* why) {
  RtcwAnimScript script;
  Reader reader(text, release, table, script);
  if (!reader.read(why)) return false;
  *out = std::move(script);
  return true;
}

bool rtcw_item_holds(const RtcwAnimItem& item, const RtcwAnimNow& now) {
  for (const RtcwAnimCondition& c : item.conditions) {
    const std::array<uint32_t, 2>& v = now.value[c.cond];
    if (rtcw_cond_is_bits(c.cond)) {
      if (!(v[0] & c.value[0]) && !(v[1] & c.value[1])) return false;
    } else if (v[0] != c.value[0]) {
      return false;
    }
  }
  return true;
}

int rtcw_first_item(const RtcwAnimScript& script, const RtcwAnimList& list,
                    const RtcwAnimNow& now) {
  for (const int32_t i : list)
    if (rtcw_item_holds(script.items[size_t(i)], now)) return i;
  return -1;
}

int rtcw_move_item(const RtcwAnimScript& script, int state, int movetype, const RtcwAnimNow& now) {
  for (; state >= 0; --state) {
    const int i = rtcw_first_item(script, script.moves[size_t(state)][size_t(movetype)], now);
    if (i >= 0) return i;
  }
  return -1;
}

int rtcw_canned_item(const RtcwAnimScript& script, int state, int movetype,
                     const RtcwAnimNow& now) {
  return rtcw_first_item(script, script.canned[size_t(state)][size_t(movetype)], now);
}

int rtcw_state_change_item(const RtcwAnimScript& script, int old_state, int new_state,
                           const RtcwAnimNow& now) {
  return rtcw_first_item(script, script.state_changes[size_t(old_state)][size_t(new_state)], now);
}

int rtcw_event_item(const RtcwAnimScript& script, int event, const RtcwAnimNow& now) {
  const int i = rtcw_first_item(script, script.events[size_t(event)], now);
  if (i < 0 || script.items[size_t(i)].commands.empty()) return -1;
  return i;
}

}  // namespace ge::classic
