// The bot library's bot characters (bot_character.hpp): a character file's skill block read into
// a slot, the reading tried in a fixed order of fallbacks, the default traits filled in, skills
// between blocks blended.
//
// ge:summary The bot library's bot characters: skill blocks read, fallbacks, defaults, blends
// ge:keywords bot-character skill-block fallbacks trait-blend
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_script_test.cpp
#include "gen3/bot_character.hpp"

#include <cmath>
#include <utility>

namespace ge::gen3 {
namespace {

using Kind = BotTrait::Kind;

void note(BotCharacters& c, std::string line) { c.notes.push_back(std::move(line)); }

// Skips a block whose { was read, to its closing }.
bool skip_block(ScriptReader& r) {
  ScriptToken t;
  for (int depth = 1; depth > 0;) {
    if (!r.next(t)) return r.fail("a skill block without its }");
    if (t.kind == ScriptKind::mark) depth += t.text == "{" ? 1 : t.text == "}" ? -1 : 0;
  }
  return true;
}

// Reads one trait's index and value inside a skill block; false at its } or on a fault.
bool read_trait(ScriptReader& r, BotCharacter& out, bool& done) {
  ScriptToken t;
  if (!r.next(t)) return r.fail("a skill block without its }");
  if (t.kind == ScriptKind::mark && t.text == "}") {
    done = true;
    return true;
  }
  if (t.kind != ScriptKind::number || t.fraction)
    return r.fail("a trait's number is wanted, found " + t.text);
  if (t.whole < 0 || t.whole >= kBotTraits)
    return r.fail("trait " + t.text + " is past the last, " + std::to_string(kBotTraits - 1));
  BotTrait& trait = out.traits[static_cast<size_t>(t.whole)];
  if (trait.kind != Kind::none) return r.fail("trait " + t.text + " is set twice");
  if (!r.next(t)) return r.fail("trait without a value");
  if (t.kind == ScriptKind::number && t.fraction) {
    trait.kind = Kind::fraction;
    trait.fraction = static_cast<float>(t.value);
  } else if (t.kind == ScriptKind::number) {
    trait.kind = Kind::whole;
    trait.whole = static_cast<int32_t>(t.whole);
  } else if (t.kind == ScriptKind::text) {
    trait.kind = Kind::text;
    trait.text = t.text;
  } else {
    return r.fail("a trait's value must be a number or a text, found " + t.text);
  }
  return true;
}

// The block of skill `want` of `file` (the first block when `want` is negative).
std::optional<BotCharacter> read_block(BotCharacters& c, const std::string& file, int32_t want) {
  ScriptReader r(c.open);
  if (!r.start(file)) {
    note(c, "can't open the character " + file);
    return std::nullopt;
  }
  ScriptToken t;
  while (r.next(t)) {
    if (t.kind != ScriptKind::name || t.text != "skill") {
      r.fail("only skill blocks belong in a character, found " + t.text);
      break;
    }
    if (!r.next(t) || t.kind != ScriptKind::number) {
      r.fail("skill wants a number");
      break;
    }
    const int64_t skill = t.whole;
    if (!r.expect("{")) break;
    if (want >= 0 && skill != want) {
      if (!skip_block(r)) break;
      continue;
    }
    BotCharacter ch;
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

int32_t kept(const BotCharacters& c, const std::string& file, float skill) {
  for (size_t n = 1; n < c.slots.size(); ++n) {
    const std::optional<BotCharacter>& ch = c.slots[n];
    if (ch && ch->file == file && (skill < 0 || std::fabs(ch->skill - skill) < 0.01f))
      return static_cast<int32_t>(n);
  }
  return 0;
}

// A slot known to hold a character (one just loaded into it).
BotCharacter& held(BotCharacters& c, int32_t n) {
  std::optional<BotCharacter>& slot = c.slots[static_cast<size_t>(n)];
  if (!slot.has_value()) slot.emplace();
  return *slot;
}

int32_t free_slot(const BotCharacters& c) {
  for (size_t n = 1; n < c.slots.size(); ++n)
    if (!c.slots[n]) return static_cast<int32_t>(n);
  return 0;
}

// The character of one block, `skill` rounded to its block; tried in order: the file at that
// skill, the default character at it, the file's first block, the default's first block, each
// first among those kept unless read again.
int32_t load_block(BotCharacters& c, const std::string& file, float skill, bool again) {
  const int32_t slot = free_slot(c);
  if (slot == 0) return 0;
  const auto rounded = static_cast<int32_t>(std::lround(skill));
  struct Try {
    const std::string* file;
    int32_t block;
    float kept_skill;
  };
  const std::string fallback = kBotDefaultCharacter;
  const Try tries[] = {
      {&file, rounded, skill}, {&fallback, rounded, skill}, {&file, -1, -1}, {&fallback, -1, -1}};
  for (const Try& t : tries) {
    if (!again) {
      if (const int32_t n = kept(c, *t.file, t.kept_skill); n != 0) return n;
    }
    std::optional<BotCharacter> ch = read_block(c, *t.file, t.block);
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
int32_t load_filled(BotCharacters& c, const std::string& file, float skill) {
  const int32_t fallback = load_block(c, kBotDefaultCharacter, skill, false);
  const int32_t own = load_block(c, file, skill, c.read_again);
  if (fallback == 0 || own == 0) return own;
  BotCharacter& ch = held(c, own);
  const BotCharacter& base = held(c, fallback);
  for (size_t i = 0; i < ch.traits.size(); ++i)
    if (ch.traits[i].kind == Kind::none) ch.traits[i] = base.traits[i];
  return own;
}

// Fractions blended from `low` toward `high`, the rest from `low`.
int32_t blend(BotCharacters& c, int32_t low, int32_t high, float skill) {
  const int32_t slot = free_slot(c);
  if (slot == 0) return 0;
  const BotCharacter& a = held(c, low);
  const BotCharacter& b = held(c, high);
  BotCharacter out;
  out.file = a.file;
  out.skill = skill;
  const float part = (skill - a.skill) / (b.skill - a.skill);
  for (size_t i = 0; i < out.traits.size(); ++i) {
    const BotTrait &x = a.traits[i], &y = b.traits[i];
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

const BotTrait* trait(BotCharacters& c, int32_t n, int32_t index) {
  const BotCharacter* ch = bot_character(c, n);
  if (ch == nullptr) return nullptr;
  if (index < 0 || index >= kBotTraits) {
    note(c, "there is no trait " + std::to_string(index));
    return nullptr;
  }
  const BotTrait& t = ch->traits[static_cast<size_t>(index)];
  if (t.kind == Kind::none) {
    note(c, "trait " + std::to_string(index) + " is not set");
    return nullptr;
  }
  return &t;
}

}  // namespace

BotCharacters bot_characters(ScriptOpen open) {
  BotCharacters c;
  c.open = std::move(open);
  c.slots.resize(kBotCharacterSlots + 1);
  return c;
}

int32_t bot_load_character(BotCharacters& c, const std::string& file, float skill) {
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

void bot_free_character(BotCharacters& c, int32_t n) {
  if (!c.read_again || bot_character(c, n) == nullptr) return;
  c.slots[static_cast<size_t>(n)].reset();
}

const BotCharacter* bot_character(BotCharacters& c, int32_t n) {
  if (n <= 0 || static_cast<size_t>(n) >= c.slots.size()) {
    note(c, "there is no character slot " + std::to_string(n));
    return nullptr;
  }
  std::optional<BotCharacter>& slot = c.slots[static_cast<size_t>(n)];
  if (!slot.has_value()) {
    note(c, "character slot " + std::to_string(n) + " is empty");
    return nullptr;
  }
  return &*slot;
}

float bot_trait_fraction(BotCharacters& c, int32_t n, int32_t index) {
  const BotTrait* t = trait(c, n, index);
  if (t == nullptr) return 0;
  if (t->kind == Kind::text) {
    note(c, "trait " + std::to_string(index) + " is a text, not a number");
    return 0;
  }
  return t->kind == Kind::whole ? static_cast<float>(t->whole) : t->fraction;
}

float bot_trait_fraction(BotCharacters& c, int32_t n, int32_t index, float least, float most) {
  if (bot_character(c, n) == nullptr) return 0;
  if (least > most) {
    note(c, "trait " + std::to_string(index) + " can't be held between bounds the wrong way");
    return 0;
  }
  const float v = bot_trait_fraction(c, n, index);
  return v < least ? least : v > most ? most : v;
}

int32_t bot_trait_whole(BotCharacters& c, int32_t n, int32_t index) {
  const BotTrait* t = trait(c, n, index);
  if (t == nullptr) return 0;
  if (t->kind == Kind::text) {
    note(c, "trait " + std::to_string(index) + " is a text, not a number");
    return 0;
  }
  return t->kind == Kind::whole ? t->whole : static_cast<int32_t>(t->fraction);
}

int32_t bot_trait_whole(BotCharacters& c, int32_t n, int32_t index, int32_t least, int32_t most) {
  if (bot_character(c, n) == nullptr) return 0;
  if (least > most) {
    note(c, "trait " + std::to_string(index) + " can't be held between bounds the wrong way");
    return 0;
  }
  const int32_t v = bot_trait_whole(c, n, index);
  return v < least ? least : v > most ? most : v;
}

std::string bot_trait_text(BotCharacters& c, int32_t n, int32_t index) {
  const BotTrait* t = trait(c, n, index);
  if (t == nullptr) return {};
  if (t->kind != Kind::text) {
    note(c, "trait " + std::to_string(index) + " is a number, not a text");
    return {};
  }
  return t->text;
}

}  // namespace ge::gen3
