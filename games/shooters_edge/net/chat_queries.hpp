// THE CHAT'S QUERIES: the words a player says to ask every client in the game what it is
// (`f_version` or `!version`, `f_server`, `f_fakeshaft`), and the answer our client gives. The
// game's window and the standalone bots (bot/) answer alike, so a bot is not told apart by the
// one question its client leaves unanswered. Header only: both link the shared network base.
//
// ge:summary The chat's version queries (f_version, f_server, f_fakeshaft) and our client's answers
// ge:keywords f_version f_server f_fakeshaft version-query chat-query version-line cl_queries
// ge:skill net shooter
// ge:test tests/shooters_edge_chat_ignore_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/classic/rulesets.hpp"

namespace shooters_edge::net {

// What a version query is answered with: the game and the system it runs on.
#if defined(_WIN32)
inline constexpr const char* kVersionLine = "Shooter's Edge (Windows)";
#elif defined(__APPLE__)
inline constexpr const char* kVersionLine = "Shooter's Edge (macOS)";
#elif defined(__linux__)
inline constexpr const char* kVersionLine = "Shooter's Edge (Linux)";
#else
inline constexpr const char* kVersionLine = "Shooter's Edge";
#endif

// One query answered at most this often, s.
inline constexpr double kQueryAnswerEvery_s = 20;

enum class ChatQuery : int8_t { none = -1, version = 0, server = 1, fakeshaft = 2 };

// The query a chat line's words ask: the word, then only digits and blanks.
inline ChatQuery chat_query(std::string_view words) {
  std::string plain;
  for (const char ch : words) plain += static_cast<char>(static_cast<unsigned char>(ch) & 0x7f);
  while (!plain.empty() && (plain.back() == '\n' || plain.back() == '\r')) plain.pop_back();
  const auto only_after = [&plain](size_t from) {
    for (size_t i = from; i < plain.size(); ++i)
      if (plain[i] != ' ' && (plain[i] < '0' || plain[i] > '9')) return false;
    return true;
  };
  for (const auto& [word, kind] :
       {std::pair<const char*, ChatQuery>{"f_version", ChatQuery::version},
        std::pair<const char*, ChatQuery>{"!version", ChatQuery::version},
        std::pair<const char*, ChatQuery>{"f_server", ChatQuery::server},
        std::pair<const char*, ChatQuery>{"f_fakeshaft", ChatQuery::fakeshaft}}) {
    const std::string_view w = word;
    if (plain.starts_with(w) && only_after(w.size())) return kind;
  }
  return ChatQuery::none;
}

// Any of the queries' or the replies' words in a chat line: such a line fires no trigger.
inline bool chat_asks_or_answers(std::string_view words) {
  static constexpr const char* kWords[] = {"f_version", "f_skins",   "f_fakeshaft",
                                           "f_server",  "f_scripts", "f_cmdline",
                                           "f_system",  "f_speed",   "f_modified"};
  for (const char* w : kWords)
    if (words.find(w) != std::string_view::npos) return true;
  return false;
}

// The console line that answers `q`: the version line, the server joined (`server`, empty: none),
// the beam's smoothing as `cl_fakeshaft` has it; empty when there is nothing to say.
inline std::string chat_query_answer(ChatQuery q, std::string_view server, double fakeshaft) {
  switch (q) {
    case ChatQuery::version:
      return "say \"" + std::string(kVersionLine) + "\"";
    case ChatQuery::server:
      return server.empty() ? std::string()
                            : "say \"f_server response: " + std::string(server) + "\"";
    case ChatQuery::fakeshaft:
      return "say \"" + ge::classic::fakeshaft_words(fakeshaft) + "\"";
    case ChatQuery::none:
      break;
  }
  return {};
}

}  // namespace shooters_edge::net
