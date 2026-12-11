// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's typed commands, the parts their files share (q3_rules.hpp): the line's
// bounds, a command as typed and who typed it, and how a line is said. Not part of the public API.
//
// ge:summary Quake III Arena's rules: the typed command and helpers q3_commands*.cpp share
// ge:keywords q3 q3-commands typed-command
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include <algorithm>
#include <iterator>
#include <span>
#include <string_view>

#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/server/q3_mod_host.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::server {
namespace detail::q3_commands {
using Words = std::span<const std::string_view>;

constexpr int32_t kSpectators = gc::kQ3TeamSpectator;
constexpr size_t kLineBytes = 1024;
constexpr size_t kSpeakerBytes = 63, kSaidBytes = 149, kNameBytes = kQ3NameChars - 1;
constexpr int32_t kSideChangeEveryMs = 5000;
constexpr int32_t kSuicideDamage = 100000;
constexpr char kNameMark = '\x19';  // sets a speaker's name off from what he says

// The words from `first` on with a space between, as long as they fit a line.
inline std::string joined(Words words, size_t first) {
  std::string line;
  for (size_t i = first; i < words.size(); ++i) {
    if (line.size() + words[i].size() >= kLineBytes - 1) break;
    line += words[i];
    if (i + 1 < words.size()) line += ' ';
  }
  return line;
}

inline std::string cut(std::string text, size_t bytes) {
  if (text.size() > bytes) text.resize(bytes);
  return text;
}

inline bool digit(int c) { return c >= '0' && c <= '9'; }

inline void print_to(Q3Game& g, int32_t client, std::string_view line) {
  q3_send(g, client, "print \"" + std::string(line) + "\"");
}

// One command a client typed.
struct Typed {
  Q3Game& g;
  int32_t n;
  Q3Ent& e;
  Q3Client& c;
  Words words;

  std::string_view word(size_t i) const { return i < words.size() ? words[i] : std::string_view{}; }
  std::string from(size_t first) const { return joined(words, first); }
  void answer(std::string_view line) const { print_to(g, n, line); }
};

enum class Say : uint8_t { all, team, tell };

void say(Q3Game& g, Q3Ent& speaker, int32_t target, Say mode, std::string_view words);
void chat(const Typed& t, Say mode, size_t skip = 1);
void voice_chat(const Typed& t, Say mode, bool sound_only);
void tell(const Typed& t);
void voice_tell(const Typed& t, bool sound_only);
void voice_taunt(const Typed& t);
void order(const Typed& t);
void kill_self(Q3Game& g, Q3Ent& e, int32_t health);
void count_forfeit(const Q3Game& g, Q3Client& c);
void change_team(const Typed& t);
void follow(const Typed& t);
void call_vote(const Typed& t);
void vote(const Typed& t);
void team_vote(const Typed& t);
void call_team_vote(const Typed& t);

}  // namespace detail::q3_commands

}  // namespace shooters_edge::server
