// THE CONSOLE LANGUAGE'S GUIDE: how a config's lines are written (docs/console.md § Scripting and §
// Functions, conditions, variables and game values), in a player's words, stated once for every
// place that teaches it: a game CLI's `script help` (cli/game/script.cpp) and the reference
// manual's page (manual_page.hpp). The lists of commands, values and functions are never written
// here: each reader takes them from a live console.
//
// ge:summary The console language's guide in a player's words, for script help and the manual
// ge:keywords script-guide scripting-guide console-language autoexec var func cond bindif
// ge:keywords blocks expressions variables functions conditions limits manual script-help
// ge:skill console agent-interface
// ge:test tests/gamecli_script_test.cpp
#pragma once

#include <string_view>

namespace ge::console {

// Paragraphs split by a blank line, each led by its subject in capitals ("LINES. ...").
inline constexpr std::string_view kScriptGuide =
    R"(THE CONSOLE LANGUAGE: what config.cfg, autoexec.cfg and every cfg file is written in.

LINES. A command ends at a new line or a ; outside double quotes; // starts a comment. Words are
split on blanks; "two words" is one word (no escapes: a word cannot hold a double quote).
$name is a setting's or game value's value, $$ a $. In an alias, $1..$9 are its arguments.

SETTINGS. name value sets one; name alone says its value. seta also keeps a value the game does
not know, as the player's own; set makes one for this session only.

ALIASES AND BINDS. alias name "commands" makes a command; alias name { ... } over several lines.
bind key "commands" runs them on the key; a bind starting with + runs the - on its release.
bindif key <condition> <commands> [else <commands>] chooses on the press, and the release lets
go of the + button the press took. Write text inside a bindif's condition in single quotes.

IF. if <a> [<op> <b>] then <commands> [else <commands>], op one of == != < <= > >= isin eq ne
=~ (a regular expression). if (<expression>) then ... tests an expression. Blocks run over
several lines: if <condition> { ... } else { ... }, with } else { on one line, and else if.

EXPRESSIONS. Numbers, 'text' or "text", + - * / (+ joins text), comparisons, and or, ( ).
%name reads a setting; a bare name is a variable, then a game value, then a condition, else
text, so quote a word that names a value: ammo('rockets'). name(a, b) calls a function.
eval <expression> prints one; set_eval <setting> <expression> stores one.

VARIABLES. var name value, or var name = <expression>; unvar name; vars lists them. A variable is
never a setting and is never saved. Inside a function var sets the call's own (its parameters
are), else the session's when that has the name, else a new one of the call's.

FUNCTIONS. func name(a, b) {
  commands, if, and return <expression>
}
runs at once when called, as a command line (name 1 2) or in an expression (name(1, 2)), and
answers what return gives ("" without one). A function never waits: a wait in one stops it. One
that calls itself is stopped at 64 calls deep. unfunc name; funcs lists them.

CONDITIONS. cond name <expression> is a test with no arguments: if name { ... }, bindif mouse1
name +attack, if (name and health > 10) ...

LIMITS. No loop runs past a frame: wait spreads a script over frames, and a ruleset may limit how
many frames in a row may end on one. Under a strict ruleset a line that read the player's own state
(a team value or function, below) runs only the team's commands, such as say_team.)";

}  // namespace ge::console
