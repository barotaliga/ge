// Quake III Arena's bot roster (q3_bot_roster.hpp).
//
// ge:summary Quake III Arena's bot roster read from its files, a bot's player info, the botlist
// ge:keywords q3 bots roster botlist bot-info
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_bots_test.cpp
#include "shooters_edge/games/q3/server/q3_bot_roster.hpp"

#include <cstdio>

#include "gen3/info_lists.hpp"

namespace shooters_edge::server {

namespace {

std::string or_else(std::string_view given, std::string_view fallback) {
  return std::string(given.empty() ? fallback : given);
}

std::string padded(std::string_view text, size_t width) {
  std::string out(text);
  if (out.size() < width) out.append(width - out.size(), ' ');
  return out;
}

}  // namespace

namespace {

void read_list(const Q3FileRead& read, std::string_view path, std::vector<Q3BotInfo>& out) {
  std::string text;
  if (!read(path, text)) return;
  for (const ge::gen3::InfoBlock& b : ge::gen3::read_info_lists(text)) {
    Q3BotInfo bot;
    bot.name = ge::gen3::info_value(b, "name");
    bot.funname = ge::gen3::info_value(b, "funname");
    bot.model = ge::gen3::info_value(b, "model");
    bot.headmodel = ge::gen3::info_value(b, "headmodel");
    bot.gender = ge::gen3::info_value(b, "gender");
    bot.color1 = ge::gen3::info_value(b, "color1");
    bot.color2 = ge::gen3::info_value(b, "color2");
    bot.aifile = ge::gen3::info_value(b, "aifile");
    out.push_back(std::move(bot));
  }
}

}  // namespace

std::vector<Q3BotInfo> q3_bot_roster(const Q3FileRead& read, std::string_view bots_file,
                                     const Q3FileList& list) {
  std::vector<Q3BotInfo> out;
  if (!read) return out;
  read_list(read, bots_file.empty() ? "scripts/bots.txt" : bots_file, out);
  if (list)
    for (const std::string& path : list("scripts/", ".bot")) read_list(read, path, out);
  return out;
}

const Q3BotInfo* q3_bot_named(const std::vector<Q3BotInfo>& roster, std::string_view name) {
  const std::string wanted = ge::gen3::small_text(name);
  for (const Q3BotInfo& bot : roster)
    if (ge::gen3::small_text(bot.name) == wanted) return &bot;
  return nullptr;
}

Q3InfoPairs q3_bot_info(const Q3BotInfo& bot, float skill, std::string_view altname) {
  Q3InfoPairs out;
  const std::string name = !altname.empty() ? std::string(altname) : or_else(bot.funname, bot.name);
  char said[32];
  std::snprintf(said, sizeof(said), "%1.2f", static_cast<double>(skill));
  out.emplace_back("name", name);
  out.emplace_back("rate", "25000");
  out.emplace_back("snaps", "20");
  out.emplace_back("skill", said);
  if (skill >= 1 && skill < 4)
    out.emplace_back("handicap", skill < 2 ? "50" : skill < 3 ? "70" : "90");
  const std::string model = or_else(bot.model, "visor/default");
  const std::string head = or_else(bot.headmodel, model);
  out.emplace_back("model", model);
  out.emplace_back("team_model", model);
  out.emplace_back("headmodel", head);
  out.emplace_back("team_headmodel", head);
  out.emplace_back("sex", or_else(bot.gender, "male"));
  out.emplace_back("color1", or_else(bot.color1, "4"));
  out.emplace_back("color2", or_else(bot.color2, "5"));
  return out;
}

std::vector<std::string> q3_bot_list(const std::vector<Q3BotInfo>& roster) {
  std::vector<std::string> out;
  out.push_back("^1" + padded("name", 17) + padded("model", 17) + padded("aifile", 21) + "funname");
  for (const Q3BotInfo& bot : roster)
    out.push_back(padded(or_else(bot.name, "UnnamedPlayer"), 16) + " " +
                  padded(or_else(bot.model, "visor/default"), 16) + " " +
                  padded(or_else(bot.aifile, "bots/default_c.c"), 20) + " " + bot.funname);
  return out;
}

}  // namespace shooters_edge::server
