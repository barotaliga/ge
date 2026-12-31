// ge:summary The campaign's start, save and load words, each a line for the window's own server
// ge:keywords rtcw spmap newgame savegame loadgame hostspmap hostline sv_save
// ge:skill console shooter
// ge:test tests/rtcw_play_words_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_play_words.hpp"

#include <string>
#include <string_view>

#include "console/console.hpp"

namespace shooters_edge::client {
namespace {

namespace con = ge::console;

constexpr std::string_view kSkill = "g_gameskill";
constexpr std::string_view kFirstLevel = "cutscene1";

std::string named(std::string_view name) { return "\"" + std::string(name) + "\""; }

// A level on a fresh server; `more`: settings of its own, each with its value.
void start(con::Console& c, std::string_view level, std::string_view more) {
  const con::Cvar* skill = c.cvars().find(kSkill);
  std::string line = "hostspmap " + named(level);
  if (skill != nullptr) line.append(" ").append(kSkill).append(" ").append(skill->value);
  c.insert(line.append(more).append("\n"));
}

void add_start(con::Console& c, const char* word, const char* help, const char* more) {
  c.add_command(word, help, [more](con::Console& k, const con::Args& a) {
    if (a.size() < 2)
      k.print("Name the level after the word.");
    else
      start(k, a[1], more);
  });
}

}  // namespace

void add_rtcw_play_words(con::Console& c, const bool& playing) {
  c.cvars().add({.name = kSkill,
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "How hard the campaign is, from the next game on.",
                 .kind = con::CvarKind::integer,
                 .min = 0,
                 .max = 3,
                 .values = "0: easiest; 1: as usual (the default); 2: hard; 3: hardest",
                 .related = "spmap newgame"});
  add_start(c, "spmap", "spmap <level>: Plays the campaign from the start of that level.", "");
  add_start(c, "spdevmap", "spdevmap <level>: The same with the cheats on (god, give, noclip).",
            " cheats 1");
  c.add_command("campaign_new", "campaign_new: Starts the campaign from its first level.",
                [](con::Console& k, const con::Args&) { start(k, kFirstLevel, ""); });
  c.add_command("campaign_save", "campaign_save <name>: Saves the campaign under that name.",
                [&playing](con::Console& k, const con::Args& a) {
                  if (a.size() < 2)
                    k.print("Name the saved game after the word.");
                  else if (!playing)
                    k.print("There is no game to save: play the campaign first.");
                  else
                    k.insert("hostline savegame " + named(a[1]) + "\n");
                });
  c.add_command("campaign_load", "campaign_load <name>: Plays on from the game of that name.",
                [&playing](con::Console& k, const con::Args& a) {
                  if (a.size() < 2)
                    k.print("Name the saved game after the word.");
                  else if (playing)
                    k.insert("hostline loadgame " + named(a[1]) + "\n");
                  else
                    start(k, kFirstLevel, " sv_save " + named(a[1]));
                });
  c.set_command_related("campaign_save", "campaign_load campaign_new");
  c.add_command_own("newgame", "campaign_new");
  for (const char* word : {"save", "savegame"}) c.add_command_own(word, "campaign_save");
  for (const char* word : {"load", "loadgame"}) c.add_command_own(word, "campaign_load");
}

}  // namespace shooters_edge::client
