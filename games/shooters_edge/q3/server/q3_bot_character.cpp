// Quake III Arena's bot characters (q3_bot_character.hpp): a character file's skill block read into
// a slot, the reading tried in a fixed order of fallbacks, the default traits filled in, skills
// between blocks blended.
//
// ge:summary Quake III Arena's bot characters: skill blocks read, fallbacks, defaults, blends
// ge:keywords q3 bot-character skill-block fallbacks trait-blend
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#include "shooters_edge/q3/server/q3_bot_character.hpp"

#include <cmath>
#include <utility>

namespace shooters_edge::server {
namespace {

using Kind = Q3BotTrait::Kind;

void note(Q3BotCharacters& c, std::string line) { c.notes.push_back(std::move(line)); }

// Skips a block whose { was read, to its closing }.
bool skip_block(ge::gen3::ScriptReader& r) {
  ge::gen3::ScriptToken t;
  for (int depth = 1; depth > 0;) {
    if (!r.next(t)) return r.fail("a skill block without its }");
    if (t.kind == ge::gen3::ScriptKind::mark) depth += t.text == "{" ? 1 : t.text == "}" ? -1 : 0;
  }
  return true;
}

// Reads one trait's index and value inside a skill block; false at its } or on a fault.
bool read_trait(ge::gen3::ScriptReader& r, Q3BotCharacter& out, bool& done) {
  ge::gen3::ScriptToken t;
  if (!r.next(t)) return r.fail("a skill block without its }");
  if (t.kind == ge::gen3::ScriptKind::mark && t.text == "}") {
    done = true;
    return true;
  }
  if (t.kind != ge::gen3::ScriptKind::number || t.fraction)
    return r.fail("a trait's number is wanted, found " + t.text);
  if (t.whole < 0 || t.whole >= kQ3BotTraits)
    return r.fail("trait " + t.text + " is past the last, " + std::to_string(kQ3BotTraits - 1));
  Q3BotTrait& trait = out.traits[static_cast<size_t>(t.whole)];
  if (trait.kind != Kind::none) return r.fail("trait " + t.text + " is set twice");
  if (!r.next(t)) return r.fail("trait without a value");
  if (t.kind == ge::gen3::ScriptKind::number && t.fraction) {
    trait.kind = Kind::fraction;
    trait.fraction = static_cast<float>(t.value);
  } else if (t.kind == ge::gen3::ScriptKind::number) {
    trait.kind = Kind::whole;
    trait.whole = static_cast<int32_t>(t.whole);
  } else if (t.kind == ge::gen3::ScriptKind::text) {
    trait.kind = Kind::text;
    trait.text = t.text;
  } else {
    return r.fail("a trait's value must be a number or a text, found " + t.text);
  }
  return true;
}

// The block of skill `want` of `file` (the first block when `want` is negative).
std::optional<Q3BotCharacter> read_block(Q3BotCharacters& c, const std::string& file,
                                         int32_t want) {
  ge::gen3::ScriptReader r(c.open);
  if (!r.start(file)) {
    note(c, "can't open the character " + file);
    return std::nullopt;
  }
  ge::gen3::ScriptToken t;
  while (r.next(t)) {
    if (t.kind != ge::gen3::ScriptKind::name || t.text != "skill") {
      r.fail("only skill blocks belong in a character, found " + t.text);
      break;
    }
    if (!r.next(t) || t.kind != ge::gen3::ScriptKind::number) {
      r.fail("skill wants a number");
      break;
    }
    const int64_t skill = t.whole;
    if (!r.expect("{")) break;
    if (want >= 0 && skill != want) {
      if (!skip_block(r)) break;
      continue;
    }
    Q3BotCharacter ch;
    ch.file = file;
    ch.skill = static_cast<float>(skill);
    for (bool done = false; !done;)
      if (!read_trait(r, ch, done)) break;
    if (!r.fault().empty()) break;
    return ch;
  }
  if (!r.fault().empty()) note(c, r.fault());
  return std::nullopt;
}

int32_t kept(const Q3BotCharacters& c, const std::string& file, float skill) {
  for (size_t n = 1; n < c.slots.size(); ++n) {
    const std::optional<Q3BotCharacter>& ch = c.slots[n];
    if (ch && ch->file == file && (skill < 0 || std::fabs(ch->skill - skill) < 0.01f))
      return static_cast<int32_t>(n);
  }
  return 0;
}

// A slot known to hold a character (one just loaded into it).
Q3BotCharacter& held(Q3BotCharacters& c, int32_t n) {
  std::optional<Q3BotCharacter>& slot = c.slots[static_cast<size_t>(n)];
  if (!slot.has_value()) slot.emplace();
  return *slot;
}

int32_t free_slot(const Q3BotCharacters& c) {
  for (size_t n = 1; n < c.slots.size(); ++n)
    if (!c.slots[n]) return static_cast<int32_t>(n);
  return 0;
}

// The character of one block, `skill` rounded to its block; tried in order: the file at that
// skill, the default character at it, the file's first block, the default's first block, each
// first among those kept unless read again.
int32_t load_block(Q3BotCharacters& c, const std::string& file, float skill, bool again) {
  const int32_t slot = free_slot(c);
  if (slot == 0) return 0;
  const auto rounded = static_cast<int32_t>(std::lround(skill));
  struct Try {
    const std::string* file;
    int32_t block;
    float kept_skill;
  };
  const std::string fallback = kQ3BotDefaultCharacter;
  const Try tries[] = {
      {&file, rounded, skill}, {&fallback, rounded, skill}, {&file, -1, -1}, {&fallback, -1, -1}};
  for (const Try& t : tries) {
    if (!again) {
      if (const int32_t n = kept(c, *t.file, t.kept_skill); n != 0) return n;
    }
    std::optional<Q3BotCharacter> ch = read_block(c, *t.file, t.block);
    if (!ch) continue;
    note(c, "read skill " + std::to_string(static_cast<int32_t>(ch->skill)) + " of " + *t.file +
                " for " + file);
    c.slots[static_cast<size_t>(slot)] = std::move(ch);
    return slot;
  }
  note(c, "no skill of " + file + " could be read");
  return 0;
}

// A block's character with the default character's traits filling what it leaves out.
int32_t load_filled(Q3BotCharacters& c, const std::string& file, float skill) {
  const int32_t fallback = load_block(c, kQ3BotDefaultCharacter, skill, false);
  const int32_t own = load_block(c, file, skill, c.read_again);
  if (fallback == 0 || own == 0) return own;
  Q3BotCharacter& ch = held(c, own);
  const Q3BotCharacter& base = held(c, fallback);
  for (size_t i = 0; i < ch.traits.size(); ++i)
    if (ch.traits[i].kind == Kind::none) ch.traits[i] = base.traits[i];
  return own;
}

// Fractions blended from `low` toward `high`, the rest from `low`.
int32_t blend(Q3BotCharacters& c, int32_t low, int32_t high, float skill) {
  const int32_t slot = free_slot(c);
  if (slot == 0) return 0;
  const Q3BotCharacter& a = held(c, low);
  const Q3BotCharacter& b = held(c, high);
  Q3BotCharacter out;
  out.file = a.file;
  out.skill = skill;
  const float part = (skill - a.skill) / (b.skill - a.skill);
  for (size_t i = 0; i < out.traits.size(); ++i) {
    const Q3BotTrait &x = a.traits[i], &y = b.traits[i];
    if (x.kind == Kind::fraction && y.kind == Kind::fraction) {
      out.traits[i].kind = Kind::fraction;
      out.traits[i].fraction = x.fraction + (y.fraction - x.fraction) * part;
    } else if (x.kind != Kind::fraction) {
      out.traits[i] = x;
    }
  }
  c.slots[static_cast<size_t>(slot)] = std::move(out);
  return slot;
}

const Q3BotTrait* trait(Q3BotCharacters& c, int32_t n, int32_t index) {
  const Q3BotCharacter* ch = q3_bot_character(c, n);
  if (ch == nullptr) return nullptr;
  if (index < 0 || index >= kQ3BotTraits) {
    note(c, "there is no trait " + std::to_string(index));
    return nullptr;
  }
  const Q3BotTrait& t = ch->traits[static_cast<size_t>(index)];
  if (t.kind == Kind::none) {
    note(c, "trait " + std::to_string(index) + " is not set");
    return nullptr;
  }
  return &t;
}

}  // namespace

Q3BotCharacters q3_bot_characters(ge::gen3::ScriptOpen open) {
  Q3BotCharacters c;
  c.open = std::move(open);
  c.slots.resize(kQ3BotCharacterSlots + 1);
  return c;
}

int32_t q3_bot_load_character(Q3BotCharacters& c, const std::string& file, float skill) {
  skill = skill < 1 ? 1.0f : skill > 5 ? 5.0f : skill;
  if (skill == 1 || skill == 4 || skill == 5) return load_filled(c, file, skill);
  if (const int32_t n = kept(c, file, skill); n != 0) return n;
  const float low_skill = skill < 4 ? 1.0f : 4.0f;
  const int32_t low = load_filled(c, file, low_skill);
  if (low == 0) return 0;
  const int32_t high = load_filled(c, file, low_skill == 1 ? 4.0f : 5.0f);
  if (high == 0) return low;
  return blend(c, low, high, skill);
}

void q3_bot_free_character(Q3BotCharacters& c, int32_t n) {
  if (!c.read_again || q3_bot_character(c, n) == nullptr) return;
  c.slots[static_cast<size_t>(n)].reset();
}

const Q3BotCharacter* q3_bot_character(Q3BotCharacters& c, int32_t n) {
  if (n <= 0 || static_cast<size_t>(n) >= c.slots.size()) {
    note(c, "there is no character slot " + std::to_string(n));
    return nullptr;
  }
  std::optional<Q3BotCharacter>& slot = c.slots[static_cast<size_t>(n)];
  if (!slot.has_value()) {
    note(c, "character slot " + std::to_string(n) + " is empty");
    return nullptr;
  }
  return &*slot;
}

float q3_bot_trait_fraction(Q3BotCharacters& c, int32_t n, int32_t index) {
  const Q3BotTrait* t = trait(c, n, index);
  if (t == nullptr) return 0;
  if (t->kind == Kind::text) {
    note(c, "trait " + std::to_string(index) + " is a text, not a number");
    return 0;
  }
  return t->kind == Kind::whole ? static_cast<float>(t->whole) : t->fraction;
}

float q3_bot_trait_fraction(Q3BotCharacters& c, int32_t n, int32_t index, float least, float most) {
  if (q3_bot_character(c, n) == nullptr) return 0;
  if (least > most) {
    note(c, "trait " + std::to_string(index) + " can't be held between bounds the wrong way");
    return 0;
  }
  const float v = q3_bot_trait_fraction(c, n, index);
  return v < least ? least : v > most ? most : v;
}

int32_t q3_bot_trait_whole(Q3BotCharacters& c, int32_t n, int32_t index) {
  const Q3BotTrait* t = trait(c, n, index);
  if (t == nullptr) return 0;
  if (t->kind == Kind::text) {
    note(c, "trait " + std::to_string(index) + " is a text, not a number");
    return 0;
  }
  return t->kind == Kind::whole ? t->whole : static_cast<int32_t>(t->fraction);
}

int32_t q3_bot_trait_whole(Q3BotCharacters& c, int32_t n, int32_t index, int32_t least,
                           int32_t most) {
  if (q3_bot_character(c, n) == nullptr) return 0;
  if (least > most) {
    note(c, "trait " + std::to_string(index) + " can't be held between bounds the wrong way");
    return 0;
  }
  const int32_t v = q3_bot_trait_whole(c, n, index);
  return v < least ? least : v > most ? most : v;
}

std::string q3_bot_trait_text(Q3BotCharacters& c, int32_t n, int32_t index) {
  const Q3BotTrait* t = trait(c, n, index);
  if (t == nullptr) return {};
  if (t->kind != Kind::text) {
    note(c, "trait " + std::to_string(index) + " is a number, not a text");
    return {};
  }
  return t->text;
}

}  // namespace shooters_edge::server
