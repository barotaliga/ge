// QUAKE III ARENA'S BOT CHAT: the shared bot chat (kits/gen3/bot_chat.hpp) under the names the
// game's bots use. The calls are the kit's own (`ge::gen3::...`).
//
// ge:summary Quake III Arena's bot chat: the shared ones under its names
// ge:keywords q3 bot-chat chat-file synonyms random-strings match-templates reply-chat rchat
// ge:skill bots gen3
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>

#include "gen3/bot_chat.hpp"

namespace shooters_edge::server {

using Q3ChatPiece = ge::gen3::ChatPiece;
using Q3ChatLine = ge::gen3::ChatLine;
using Q3ChatLines = ge::gen3::ChatLines;
using Q3ChatPattern = ge::gen3::ChatPattern;
using Q3ChatTemplate = ge::gen3::ChatTemplate;
using Q3ChatMatch = ge::gen3::ChatMatch;
using Q3ChatKey = ge::gen3::ChatKey;
using Q3ChatReply = ge::gen3::ChatReply;
using Q3ChatSynonyms = ge::gen3::ChatSynonyms;
using Q3ChatRandom = ge::gen3::ChatRandom;
using Q3BotChat = ge::gen3::BotChat;
using Q3ChatFiles = ge::gen3::ChatFiles;
using Q3BotChatBook = ge::gen3::BotChatBook;
using Q3ConsoleLine = ge::gen3::BotConsoleLine;
using Q3BotChatState = ge::gen3::BotChatState;
inline constexpr auto kQ3ChatSize = ge::gen3::kChatSize;
inline constexpr auto kQ3ChatVariables = ge::gen3::kChatVariables;
inline constexpr auto kQ3ChatRecent = ge::gen3::kChatRecent;
inline constexpr auto kQ3ChatIt = ge::gen3::kChatIt;
inline constexpr auto kQ3ChatFemale = ge::gen3::kChatFemale;
inline constexpr auto kQ3ChatMale = ge::gen3::kChatMale;
inline constexpr auto kQ3SayAll = ge::gen3::kSayAll;
inline constexpr auto kQ3SayTeam = ge::gen3::kSayTeam;
inline constexpr auto kQ3SayTell = ge::gen3::kSayTell;

}  // namespace shooters_edge::server
