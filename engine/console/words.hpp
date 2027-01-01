// A SETTING'S WORDS: what every cvar says about itself, so `help`, a commented cfg and a cfg check
// all read one source (docs/console.md § A setting's words).
//
// THE HELP is ONE SENTENCE where one will do, two where the setting needs them and THREE AT MOST
// (`kMostSentences`) for the few whose working is truly hard: it starts with a capital letter (or
// a digit), ends with a full stop and says what the setting does with its unit, in a player's
// words: "The most players the server seats at once." A second sentence says what a player would
// otherwise have to guess (when it takes effect, what it costs, what a change looks like).
//
// THE ANSWER (`cvar_answer`): a setting's name typed alone in the console prints its value and
// default, the help, each value's meaning (the one its value takes now marked with "> ") and the
// RELATED settings and commands (`CvarSpec::related`, names split by spaces), a blank line
// between the parts:
//   "r_viewmodel_fov" is "64" (default "0")
//
//   The held weapon's own lens, in degrees across at 4:3 as fov is. ...
//
//     0: the view's (the default)
//   > 1..170: that many degrees across
//
//   Related: fov, r_viewmodel and r_viewmodel_x
// A help names no other setting to send the player to one: that is what `related` is for.
// `help <name>` prints the same; a command's is `command_answer`: its usage, its help, and what
// each value does where it takes values of its own (`Console::set_command_values`).
//
// THE VALUES say what each value does, entries separated by "; ", each "<pattern>: <meaning>":
//   0: off; 1: on                     a literal value, then what it does
//   0: no limit; 1..32: that many     a number range, both ends included; N for no bound that
//                                     way ("1..N": one and up)
//   lan: ...; invite: ...; listed: .. literal words
//   mono, square: that charset        any one of these, the same meaning for each
//   "": none                          the empty value
//   N: ...                            any number
//   TEXT: ...                         any text; NAME, FILE: the same, saying what it is
//   N S T: ...                        several words, each a pattern (a number each here)
// A value FITS (`value_fits`) when one entry's pattern matches it, word for word; a setting with
// no values fits anything, and one whose default is empty (unset: its owner's own default
// applies, as a game's rules have) also fits the empty value. A meaning marks the default with
// "(the default)". The meanings are fragments, read after the pattern ("0: off").
//
// CLOSED LISTS (`closed_list`): a text setting whose every entry is a plain lower-case word (or
// `""`, which `empty` says too), with at least one word among them, takes those words and no other.
// A line, a menu or a config that asks for another is refused (`SetResult::unlisted`) and the value
// stays:
//   r_weapon_models has no "warden". It takes classic or forge.
// A capital's difference is none ("Forge" sets forge). A list with a number, a placeholder (TEXT,
// NAME, N), a phrase or `""` alone is open: it takes anything, as code and a server may always set.
//
// The most sentences a help may have (THE HELP above).
inline constexpr int kMostSentences = 3;

// `words_fault` names what is wrong with a cvar's words (an empty help, two sentences, values
// that do not parse), or "" when they are right; a game's test runs it over every cvar it has.
//
// ge:summary A setting's words: help of one to three sentences, what each value does, the answer
// ge:keywords help values cvar-help explanation value-pattern value_fits words_fault sentence
// ge:keywords setting-words cfg-check cfg-comments stated_default value_choices few-values
// ge:keywords closed_list takes_word unlisted_text closed-list unknown-word refused-word
// ge:keywords cvar_answer command_answer sentence_count bare-name describe-setting
// ge:skill console
// ge:test tests/console_words_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"

namespace ge::console {

// One entry of a values text.
struct ValueEntry {
  std::string pattern;  // as written: "0", "1..32", "lan", "\"\"", "N", "TEXT", "N S T"
  std::string meaning;
};

// `values` split into its entries; false when one has no ": " or an empty side.
bool parse_values(std::string_view values, std::vector<ValueEntry>& out);
// Whether `value` matches `pattern` (above).
bool pattern_fits(std::string_view pattern, std::string_view value);
// Whether `value` is one the cvar's values allow (and within its kind's range); a cvar with no
// values text checks its range alone.
bool value_fits(const Cvar& cvar, std::string_view value);
// The words a closed list takes, in order (`""` as the empty one); empty when the list is open.
std::vector<std::string> closed_list(const Cvar& cvar);
// Whether the cvar takes `value` by its closed list (true for an open one, and for its default);
// `out` is the value to store, a listed word in the list's own letters.
bool takes_word(const Cvar& cvar, std::string_view value, std::string& out);
// The line that refuses `Cvar::unlisted`, naming the words it takes.
std::string unlisted_text(const Cvar& cvar);
// What each entry means for the cvar's value now ("" when none matches).
std::string value_meaning(const Cvar& cvar, std::string_view value);
// The sentences in a help: a full stop, question or exclamation mark, a space and a capital end
// one.
int sentence_count(std::string_view help);
// How much a setting's name typed alone answers (`con_describe`, the drop-down console's): its
// value line alone, with its help, or everything (the help, the values and the related names).
inline constexpr int kAnswerValue = 0, kAnswerHelp = 1, kAnswerFull = 2;
// A setting's default in words, `default "1"`; under a settings pack that gives another
// (`Cvars::defaults_from`) both, `default "1", nQuake default "0"`.
std::string default_text(const Cvar& cvar);
// What marks an entry of its values as a default while a pack gives it another than its own:
// " (default)", " (nQuake default)", or "".
std::string default_mark(const Cvar& cvar, const ValueEntry& entry);
// THE ANSWER (above): the lines a setting's name typed alone prints; `shown_name` the name the
// player typed when it is another game's spelling ("" the cvar's own); `detail` how much of it.
std::vector<std::string> cvar_answer(const Cvar& cvar, std::string_view shown_name = {},
                                     int detail = kAnswerFull);
// A command's answer: its usage (`help` up to its first ": " when that starts with the command's
// name), the rest of its help, then `values` (the values grammar) with the entry `current` fits
// marked ("" none marked).
std::vector<std::string> command_answer(std::string_view name, std::string_view help,
                                        std::string_view values = {}, std::string_view current = {},
                                        std::string_view related = {});
// "Related: a, b and c" from names split by spaces; "" when there are none.
std::string related_text(std::string_view related);
// What is wrong with a cvar's words, or "" when nothing is.
std::string words_fault(const Cvar& cvar);
// What is wrong with a command's help, or "" when nothing is: how to type it first ("<name>
// <arguments>", a released button's "-x" may show its "+x"), then ": ", then one to three
// sentences, a capital first and a full stop last.
std::string command_fault(std::string_view name, std::string_view help);
// The default the values text names: a literal entry whose meaning says "(the default)" ("1"
// from "1: normal (the default)"), or the value inside "(<value> the default)" ("10" from
// "0..1000: that rate (10 the default)"); "" when it names none.
std::string stated_default(std::string_view values);
// THE FEW VALUES a cvar takes, in its values' order, when it takes at most `most` (literal words,
// `""` and whole-number ranges of an integer or boolean cvar spelled out; a boolean with no values
// 0 and 1; an integer with none its min..max): what the console's suggestions offer as it is typed.
// Empty when it takes any number, any text, a wider range or fewer than two.
std::vector<std::string> value_choices(const Cvar& cvar, size_t most = 8);
// `values` for a cvar whose default is `fallback`: as written when it states that default or none,
// else with each "(... the default ...)" mark taken out, so a game that registers a shared cvar
// with its own default never reads another's named as its default.
std::string values_for_default(std::string_view values, std::string_view fallback);

}  // namespace ge::console
