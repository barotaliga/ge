// The language a match is told in: the tables and the pages of the packs read, texts said, keys
// named.
//
// ge:summary Test: Return to Castle Wolfenstein's translations read, texts said and keys named
// ge:keywords rtcw language translation read_rtcw_translations rtcw_say_told rtcw_key_name test
// ge:skill ui testing
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"

namespace {

namespace hud = shooters_edge::hud;

const std::map<std::string, std::string>& files() {
  static const std::map<std::string, std::string> kFiles = {
      {"scripts/translation.cfg", R"(#version "1"
{
  english "called a vote."
  german "will abstimmen."
}
{
  english "Waiting for %i players"
  french "On attend %i joueurs"
  german "Warten auf %i Spieler"
  offset 3 4
}
{
  english "Axis sucessfully beat the clock!"
  german "Die Achse war schneller!"
}
{
  english " or "
  german " oder "
}
{
  english "Radio Room"
  german ""
}
)"},
      {"translations/translation-1_4.cfg", R"({
  english "called a 
vote."
  german "ruft zur Wahl."
}
)"},
      {"ui_mp/menus.txt", R"({ loadMenu { "ui_mp/main.menu" } })"},
      {"ui_mp/main.menu", R"({
  menuDef { name main rect 0 0 640 480
    itemDef { name options type 1 text "OPTIONS" rect 0 0 9 9 }
    itemDef { name rate type 4 text "Refresh:" rect 0 9 9 9 } }
  menuDef { name other rect 0 0 640 480
    itemDef { name one type 1 text "ONE" rect 0 0 9 9 } }
})"},
      {"ui_mp/german/main.menu", R"({
  menuDef { name main rect 0 0 640 480
    itemDef { name options type 1 text "OPTIONEN" rect 0 0 9 9 }
    itemDef { name rate type 4 text "Auffrischen: " rect 0 9 9 9 } }
  menuDef { name other rect 0 0 640 480
    itemDef { name two type 1 text "ZWEI" rect 0 0 9 9 } }
})"}};
  return kFiles;
}

bool open_file(const std::string& path, std::string& text) {
  const auto at = files().find(path);
  if (at == files().end()) return false;
  text = at->second;
  return true;
}

}  // namespace

TEST(a_language_is_its_tables_then_the_last_updates_then_the_pages) {
  const hud::RtcwSpeech german = hud::read_rtcw_speech(open_file, hud::kRtcwGerman);
  CHECK(german.faults.empty());
  const std::array<std::array<std::string_view, 2>, 9> kSaid = {{
      {"Called a VOTE.\n", "ruft zur Wahl.\n"},  // the last update's word, the line's end kept
      {"Waiting for %i players", "Warten auf %i Spieler"},
      {"Axis successfully beat the clock!", "Die Achse war schneller!"},
      {" or ", " oder "},
      {"Radio Room", "Radio Room"},  // no words in German
      {"Options", "OPTIONEN"},       // off the pages, by the items' order
      {"Refresh", "Auffrischen"},
      {"ONE", "ONE"},  // its page holds other items there
      {"never heard", "never heard"},
  }};
  for (const auto& [english, said] : kSaid) CHECK(german.of(english) == said);
  const hud::RtcwSpeech french = hud::read_rtcw_speech(open_file, hud::kRtcwFrench);
  CHECK(french.said.size() == size_t{1});
}

TEST(a_damaged_table_says_the_line) {
  const std::array<std::array<std::string_view, 2>, 4> kBad = {{
      {"{\n english \"%i of %s\"\n german \"%s von %i\"\n}", "t.cfg:4: other blanks"},
      {"{ english \"a\" german \"b\"", "t.cfg:1: no '}'"},
      {"{ english \"a\" dutch \"b\" }", "t.cfg:1: not a language"},
      {"english \"a\"", "t.cfg:1: a '{' was due"},
  }};
  for (const auto& [file, fault] : kBad) {
    hud::RtcwSpeech into;
    into.language = hud::kRtcwGerman;
    CHECK(!hud::read_rtcw_translations("t.cfg", file, into));
    CHECK(into.faults.size() == 1 && into.faults[0].starts_with(fault));
  }
}

TEST(what_is_said_follows_the_language_picked) {
  hud::rtcw_language_files([] { return ge::gen3::ScriptOpen(open_file); });
  CHECK(hud::rtcw_say("Waiting for %i players", {"4"}) == "Waiting for 4 players");
  hud::rtcw_language_is(hud::kRtcwGerman);
  CHECK(hud::rtcw_say("Waiting for %i players", {"4"}) == "Warten auf 4 Spieler");
  // A name is left alone even when it is a text.
  CHECK(hud::rtcw_say_told("[lof]Options^7 [lon]called a vote.\n") == "Options^7 ruft zur Wahl.\n");
  const std::vector<std::string> keys = {"space", "f"};
  CHECK(hud::rtcw_key_names(keys) == "LEERTASTE oder F");
  CHECK(hud::rtcw_key_names({}).empty());
  std::string page;
  CHECK(hud::rtcw_page_open(open_file)("ui_mp/main.menu", page));
  CHECK(page.find("OPTIONEN") != std::string::npos);
  hud::rtcw_language_is(hud::kRtcwEnglish);
  CHECK(hud::rtcw_say("Options") == "Options");
  CHECK(hud::rtcw_key_names(keys) == "SPACE or F");
}

TEST(a_key_has_each_languages_name) {
  struct Row {
    std::string_view bind;
    std::array<std::string_view, hud::kRtcwLanguages> names;
  };
  constexpr Row kRows[] = {
      {"mouse2", {"MOUSE2", "SOURIS2", "MAUS2", "MOUSE2", "RAT\xD3N2"}},
      {"kp_9", {"KP_PGUP", "PN_PGHAUT", "ZB_BILD-AUF", "TN_PAGGSU", "RE_P\xC1G(NUM)"}},
      {"kp_5", {"KP_5", "PN_5", "ZB_5", "TN_5", "5(NUM)"}},
      {"kp_del", {"KP_DEL", "PN_SUPPR", "ZB_ENTF", "TN_CANC", "SUPR(NUM)"}},
      {"kp_numlock", {"KP_NUMLOCK", "PN_VERRNUM", "ZB_NUM", "TN_BLOCNUM", "BLOQ_NUM"}},
      {"f12", {"F12", "F12", "F12", "F12", "F12"}},
      {"up", {"UPARROW", "HAUT", "PFEILT.AUF", "FRECCIASU", "CURSOR_ARRIBA"}}};
  for (const Row& row : kRows)
    for (size_t n = 0; n < row.names.size(); ++n)
      CHECK(hud::rtcw_key_name(row.bind, int32_t(n)) == row.names[n]);
}
