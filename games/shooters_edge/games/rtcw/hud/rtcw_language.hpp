// THE LANGUAGE A MATCH OF RETURN TO CASTLE WOLFENSTEIN IS TOLD IN. The packs hold a table of
// English texts, each with its words in four other languages, and the menu's pages once more in a
// folder of each language. Whatever the game says to the player it says through here.
//
//   rtcw_language_files(mount);           // how the packs are opened when they are needed
//   rtcw_language_is(kRtcwGerman);        // the player's setting (`cl_language`)
//   rtcw_say("Waiting for %i players", {"4"})
//   rtcw_say_told("[lof]Anna [lon]called a vote.")   // a server's line, its names left alone
//   rtcw_key_name("space")                // what that language calls the key: "LEERTASTE"
//
// - **A text the packs do not translate is said in English**, as is everything until a language is
//   picked; case and line ends do not count when a text is looked up.
// - **The table** is `scripts/translation.cfg`, then the last update's own, which wins. An entry
//   whose blanks (`%s`, `%i`) are not the English one's stops its file: `faults` says where.
// - **The pages** add what the table lacks: an English page and its translation hold the same items
//   in the same order, so each item's words are a pair. A page changed in one language is left out.
// - Texts are the packs' own bytes, one a letter (Latin-1), as their letters are drawn.
//
// ge:summary Return to Castle Wolfenstein's language setting: its texts and key names translated
// ge:keywords rtcw language translation cl_language localisation rtcw_say rtcw_key_name rtcwspeech
// ge:keywords translation-table french german italian spanish menu-language key-names lon lof
// ge:skill ui classic
// ge:test tests/rtcw_language_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/script_reader.hpp"

namespace shooters_edge::hud {

enum RtcwLanguage : uint8_t { kRtcwEnglish, kRtcwFrench, kRtcwGerman, kRtcwItalian, kRtcwSpanish };
inline constexpr int32_t kRtcwLanguages = 5;

// Every text one language has.
struct RtcwSpeech {
  int32_t language = kRtcwEnglish;
  std::map<std::string, std::string, std::less<>> said;  // by the English one (`rtcw_text_key`)
  std::vector<std::string> faults;

  std::string of(std::string_view english) const;
};

// A text as it is looked up: small letters, no line ends, no blanks before it, and the tables'
// "sucessfully" spelled right.
std::string rtcw_text_key(std::string_view english);

// One table's texts in `into.language`, over what it holds; false: the file has a fault.
bool read_rtcw_translations(std::string_view path, std::string_view file, RtcwSpeech& into);
RtcwSpeech read_rtcw_speech(const ge::gen3::ScriptOpen& open, int32_t language);

// `path` in the language's own folder: "ui_mp/german/main.menu"; as it is for English.
std::string rtcw_page_path(std::string_view path, int32_t language);

// `open`, a menu's file taken from the folder of the language spoken as this was called.
ge::gen3::ScriptOpen rtcw_page_open(ge::gen3::ScriptOpen open);

// The language spoken now. Its files are read the first time something is said in it.
// `mount` opens them (both of the game's programs': the multiplayer one's packs hold the pages).
void rtcw_language_files(std::function<ge::gen3::ScriptOpen()> mount);
void rtcw_language_is(int32_t language);
int32_t rtcw_language();

std::string rtcw_say(std::string_view english);
std::string rtcw_say(std::string_view english, std::initializer_list<std::string_view> blanks);
std::string rtcw_say_told(std::string_view line);

// A bind's key as `language` calls it; the other: as the language spoken now does.
std::string rtcw_key_name(std::string_view bind, int32_t language);
std::string rtcw_key_name(std::string_view bind);
// The keys a word is on, two at most, by those names: "F OR MOUSE2"; "" for none.
std::string rtcw_key_names(std::span<const std::string> binds);

}  // namespace shooters_edge::hud
