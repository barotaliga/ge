// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// A map's entity text read (spawn_text.hpp): the tokens, the blocks, the keys by name, the drop
// keys.
//
// ge:summary A map's entity text read: the token rules, blocks, keys by name, drop keys
// ge:keywords gen3 spawn entity-token spawn-vars drop-keys
// ge:skill gen3
// ge:test tests/gen3_spawn_text_test.cpp
#include "gen3/spawn_text.hpp"

#include "gen3/text.hpp"

namespace ge::gen3 {

bool spawn_token(SpawnCursor& c, std::string& token, size_t token_chars) {
  using text_detail::at;
  token.clear();
  if (c.ended) return false;
  size_t i = c.pos;
  int ch = 0;
  for (;;) {
    while ((ch = at(c.text, i)) <= ' ') {
      if (!ch) {
        c.ended = true;
        return false;
      }
      ++i;
    }
    if (ch == '/' && at(c.text, i + 1) == '/') {
      i += 2;
      while (at(c.text, i) && at(c.text, i) != '\n') ++i;
    } else if (ch == '/' && at(c.text, i + 1) == '*') {
      i += 2;
      while (at(c.text, i) && (at(c.text, i) != '*' || at(c.text, i + 1) != '/')) ++i;
      if (at(c.text, i)) i += 2;
    } else {
      break;
    }
  }
  if (ch == '"') {
    ++i;
    for (;;) {
      ch = at(c.text, i++);
      if (ch == '"' || !ch) break;
      if (token.size() < token_chars) token += static_cast<char>(ch);
    }
    c.pos = i < c.text.size() ? i : c.text.size();
    return true;
  }
  do {
    if (token.size() < token_chars) token += static_cast<char>(ch);
    ++i;
    ch = at(c.text, i);
  } while (ch > 32);
  if (token.size() == token_chars) token.clear();
  c.pos = i;
  return true;
}

SpawnBlock read_spawn_block(SpawnCursor& c, SpawnVars& vars, std::string& fault,
                            const SpawnLimits& limits) {
  vars.clear();
  size_t chars = 0;
  std::string key, value;
  if (!spawn_token(c, key, limits.token_chars)) return SpawnBlock::ended;
  const auto damaged = [&fault](std::string text) {
    fault = std::move(text);
    return SpawnBlock::damaged;
  };
  if (key.empty() || key[0] != '{')
    return damaged("found '" + key + "' where an entity should open with {");
  for (;;) {
    if (!spawn_token(c, key, limits.token_chars)) return damaged("the text ends inside an entity");
    if (!key.empty() && key[0] == '}') break;
    if (!spawn_token(c, value, limits.token_chars))
      return damaged("the text ends inside an entity");
    if (!value.empty() && value[0] == '}') return damaged("the key '" + key + "' has no value");
    chars += key.size() + value.size() + 2;
    if (vars.size() == limits.keys || chars > limits.chars)
      return damaged("an entity has more keys than the " + std::to_string(limits.keys) +
                     ", or more text than the " + std::to_string(limits.chars) + " bytes, one may");
    vars.emplace_back(key, value);
  }
  return SpawnBlock::read;
}

bool same_key(std::string_view a, std::string_view b) { return same_text(a, b); }

bool spawn_text(const SpawnVars& vars, std::string_view key, std::string_view fallback,
                std::string_view& out, KeyCase match) {
  for (const auto& [k, v] : vars)
    if (match == KeyCase::kept ? k == key : same_text(key, k)) {
      out = v;
      return true;
    }
  out = fallback;
  return false;
}

bool spawn_int(const SpawnVars& vars, std::string_view key, std::string_view fallback, int32_t& out,
               KeyCase match) {
  std::string_view s;
  const bool present = spawn_text(vars, key, fallback, s, match);
  out = read_int(s);
  return present;
}

bool spawn_float(const SpawnVars& vars, std::string_view key, std::string_view fallback, float& out,
                 KeyCase match) {
  std::string_view s;
  const bool present = spawn_text(vars, key, fallback, s, match);
  out = read_float(s);
  return present;
}

std::string spawn_value(std::string_view value) {
  std::string out;
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '\\') {
      ++i;
      out += i < value.size() && value[i] == 'n' ? '\n' : '\\';
    } else {
      out += value[i];
    }
  }
  return out;
}

bool spawn_dropped(const SpawnVars& vars, int32_t game_type, const SpawnDrops& drops,
                   KeyCase match) {
  int32_t flag = 0;
  const bool single = game_type == drops.single_type;
  if (single) {
    spawn_int(vars, "notsingle", "0", flag, match);
    if (flag) return true;
  }
  if (!single || drops.single_reads_free) {
    spawn_int(vars, game_type >= drops.team_from ? "notteam" : "notfree", "0", flag, match);
    if (flag) return true;
  }
  for (const std::string_view key : drops.always) {
    spawn_int(vars, key, "0", flag, match);
    if (flag) return true;
  }
  return false;
}

}  // namespace ge::gen3
