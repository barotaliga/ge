// A served match's bot settings (bot_server.hpp): each one's words and bounds, and all of them
// read.
//
// ge:summary A served match's bot settings registered on its console, and read together
// ge:keywords bot-server bot-server-settings bot_enable bot_minplayers bot_thinktime bot_nochat
// ge:skill gen3 bots console
// ge:test tests/gen3_bot_server_test.cpp
#include "gen3/bot_server.hpp"

#include <algorithm>
#include <string>

namespace ge::gen3 {

namespace con = ge::console;

void add_bot_server_settings(con::Cvars& cvars, const BotServerDefaults& from) {
  const auto add = [&](const con::CvarSpec& spec) {
    if (std::find(from.without.begin(), from.without.end(), spec.name) != from.without.end())
      return false;
    cvars.add(spec);
    return true;
  };
  const std::string think = std::to_string(from.think_ms), fill = std::to_string(from.fill_to);
  const std::string think_values = think + ": the default; 1 to " + std::to_string(kBotThinkMostMs);
  const std::string fill_values =
      from.fill_to == 0 ? std::string("0: no filling (the default); a count of players")
                        : fill + ": the default; 0: no filling; else a count of players";
  add({.name = "bot_enable",
       .fallback = from.enabled ? "1" : "0",
       .flags = con::kServer | con::kLatch,
       .help = "Whether bots may be added to the game, from the next map on.",
       .values = from.enabled ? "0: no bots; 1: bots may be added (the default)"
                              : "0: no bots (the default); 1: bots may be added",
       .related = "bot_minplayers"});
  if (add({.name = "bot_minplayers",
           .fallback = fill,
           .flags = con::kServer | con::kServerInfo,
           .help = "Bots join or leave every ten seconds until the game, or each team, has this "
                   "many players.",
           .values = fill_values,
           .related = "bot_enable"}))
    cvars.add_synonym("bot_miniplayers", "bot_minplayers");
  add({.name = "bot_nochat",
       .fallback = "0",
       .flags = con::kServer,
       .help = "Whether the game's own bots keep from chatting.",
       .values = "0: they chat (the default); 1: they never do",
       .related = "bot_fastchat"});
  add({.name = "bot_fastchat",
       .fallback = "0",
       .flags = con::kServer,
       .help = "Whether the game's own bots say every line they may, whatever their character.",
       .values = "0: by their character's chances (the default); 1: every time",
       .related = "bot_nochat"});
  add({.name = "bot_thinktime",
       .fallback = think,
       .flags = con::kServer | con::kCheat,
       .help = "Milliseconds between one of the game's own bots' thoughts.",
       .min = 1,
       .max = kBotThinkMostMs,
       .values = think_values,
       .related = "bot_enable"});
  add({.name = "bot_rocketjump",
       .fallback = from.rocket_jumps ? "1" : "0",
       .flags = con::kServer,
       .help = "Whether the game's own bots blast jump, on their way and in a fight.",
       .values = from.rocket_jumps ? "0: never; 1: when they hold what it takes (the default)"
                                   : "0: never (the default); 1: when they hold what it takes",
       .related = "bot_thinktime"});
  add({.name = "bot_grapple",
       .fallback = from.grapples ? "1" : "0",
       .flags = con::kServer,
       .help = "Whether the game's own bots throw the grappling hook along the ways a bot map has "
               "for it, when they carry one.",
       .values = from.grapples ? "0: never; 1: they ride the hook's ways (the default)"
                               : "0: never (the default); 1: they ride the hook's ways",
       .related = "bot_rocketjump"});
  add({.name = "bot_reloadcharacters",
       .fallback = "0",
       .flags = con::kServer,
       .help = "Whether each of the game's own bots reads its character, weights and chat files "
               "afresh instead of sharing those already read, from the next match.",
       .values = "0: shared (the default); 1: read for each bot",
       .related = "addbot"});
}

BotServerSettings bot_server_settings(const con::Cvars& cvars, const BotServerDefaults& from) {
  const auto number = [&cvars](std::string_view name, double unset) {
    const con::Cvar* held = cvars.find(name);
    return held != nullptr ? held->number : unset;
  };
  const auto on = [&number](std::string_view name, bool unset) {
    return number(name, unset ? 1 : 0) != 0;
  };
  BotServerSettings s;
  s.enabled = on("bot_enable", from.enabled);
  s.think_ms = std::clamp(int32_t(number("bot_thinktime", from.think_ms)), 1, kBotThinkMostMs);
  s.fill_to = int32_t(number("bot_minplayers", from.fill_to));
  s.no_chat = on("bot_nochat", false);
  s.fast_chat = on("bot_fastchat", false);
  s.rocket_jumps = on("bot_rocketjump", from.rocket_jumps);
  s.grapples = on("bot_grapple", from.grapples);
  s.fresh_characters = on("bot_reloadcharacters", false);
  return s;
}

}  // namespace ge::gen3
