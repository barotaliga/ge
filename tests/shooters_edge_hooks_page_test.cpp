// THE PAGE OF HOOKS IS WHOLE (docs/porting/hooks.md): every member of every row a game fills is
// named in the page's section for that row, and every name there is still a member. The headers and
// the page are read as text, so the test holds in a build with any set of games.
//
// ge:summary Test: docs/porting/hooks.md names every member of every row a new game fills
// ge:keywords port-contract hooks-page client-module net-module game-module fx-module game-adapter
// ge:keywords stage-hooks hub-look own-look new-game port-game module-rows
// ge:skill port-game testing
#include <cctype>
#include <format>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"

// Every header a row below names, so that a change to one is a change that reaches this test.
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/hud/hub_board.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/hub/looks.hpp"
#include "shooters_edge/labs/stage_hooks.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "shooters_edge/net/join_quirks.hpp"
#include "shooters_edge/net/module_forward.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/server_asks.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace {

using Names = std::set<std::string, std::less<>>;

std::string text_of(const std::string& path) {
  std::ifstream in(std::string(GE_SOURCE_DIR) + "/" + path);
  std::ostringstream out;
  out << in.rdbuf();
  return out.str();
}

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

// The word that ends at `end` in `s` (spaces before `end` skipped).
std::string word_before(std::string_view s, size_t end) {
  while (end > 0 && !word_char(s[end - 1])) end--;
  size_t at = end;
  while (at > 0 && word_char(s[at - 1])) at--;
  return std::string(s.substr(at, end - at));
}

// A declaration's text with its template arguments and its default taken off.
std::string plain(std::string_view s) {
  std::string out;
  int depth = 0;
  for (char c : s) {
    if (c == '<') {
      depth++;
    } else if (c == '>') {
      depth--;
    } else if (depth == 0) {
      out.push_back(c);
    }
  }
  return out;
}

// The members one statement of a struct declares: a function pointer's name, a virtual call's, or
// each name of `int a = 0, b = 0`.
void declared(std::string_view statement, Names& out) {
  if (const size_t at = statement.find("(*"); at != std::string_view::npos) {
    size_t end = at + 2;
    while (end < statement.size() && word_char(statement[end])) end++;
    out.insert(word_before(statement, end));
    return;
  }
  const std::string s = plain(statement);
  if (const size_t at = s.find("virtual "); at != std::string::npos) {
    if (s.find('~') == std::string::npos) out.insert(word_before(s, s.find('(', at)));
    return;
  }
  if (s.find('(') != std::string::npos) return;  // a constructor
  for (size_t at = 0; at <= s.size();) {
    size_t comma = s.find(',', at);
    if (comma == std::string::npos) comma = s.size();
    const std::string_view one = std::string_view(s).substr(at, comma - at);
    if (std::string name = word_before(one, std::min(one.find('='), one.size())); !name.empty())
      out.insert(std::move(name));
    at = comma + 1;
  }
}

// The members of `type` in the header `source`; empty when it is not there.
Names members_of(std::string_view source, std::string_view type) {
  Names out;
  std::string code;
  for (size_t at = 0; at < source.size();) {  // the comments out
    const size_t end = std::min(source.find('\n', at), source.size());
    std::string_view line = source.substr(at, end - at);
    line = line.substr(0, line.find("//"));
    code.append(line).push_back('\n');
    at = end + 1;
  }
  size_t at = std::string::npos;
  for (std::string_view kind : {"\nstruct ", "\nclass "}) {
    const std::string head = std::string(kind).append(type).append(" {");
    if (at = code.find(head); at != std::string::npos) {
      at += head.size();
      break;
    }
  }
  if (at == std::string::npos) return out;
  std::string statement;
  bool nested = false;  // inside a struct, an enum or a body of its own
  for (int depth = 1; at < code.size(); at++) {
    const char c = code[at];
    if (c == '{') {
      const std::string_view s = statement;
      const bool type_of_its_own =
          s.find("struct ") != std::string_view::npos || s.find("enum ") != std::string_view::npos;
      const bool body = s.find("virtual ") != std::string_view::npos;
      if (depth == 1 && body) declared(statement, out);
      if (depth == 1) nested = type_of_its_own || body;
      depth++;
    } else if (c == '}') {
      if (--depth == 0) break;
      if (depth == 1 && nested) {
        statement.clear();
        nested = false;
      }
    } else if (depth == 1 && c == ';') {
      const size_t first = statement.find_first_not_of(" \n");
      const std::string_view s =
          first == std::string::npos ? "" : std::string_view(statement).substr(first);
      if (!s.empty() && !s.starts_with("using ") && !s.starts_with("static ") &&
          !s.starts_with("public:") && s.find("operator") == std::string_view::npos)
        declared(s, out);
      statement.clear();
    } else if (depth == 1) {
      statement.push_back(c);
      if (statement.ends_with("public:")) statement.clear();
    }
  }
  return out;
}

// The names in backquotes in `text` that could be a member's: lower case, no dot, slash or space.
Names quoted_names(std::string_view text) {
  Names out;
  for (size_t at = text.find('`'); at != std::string_view::npos;) {
    const size_t end = text.find('`', at + 1);
    if (end == std::string_view::npos) break;
    const std::string_view name = text.substr(at + 1, end - at - 1);
    bool member = !name.empty() && std::islower(static_cast<unsigned char>(name[0])) != 0;
    for (char c : name) member = member && word_char(c);
    if (member) out.insert(std::string(name));
    at = text.find('`', end + 1);
  }
  return out;
}

struct Row {
  std::string_view header;  // under games/shooters_edge/
  std::string_view type;
  // Where the page speaks of it: from this text to the next heading, or to the next blank line
  // when `paragraph`.
  std::string_view from;
  bool paragraph = false;
};

constexpr Row kRows[] = {
    {"classic/content/profile.hpp", "Profile", "## The game's data: `Profile`"},
    {"profiles/game_profile.hpp", "GameProfile", "## The game's facts: `GameProfile`"},
    {"client/module/game_adapter.hpp", "GameAdapter", "## Its files opened: `GameAdapter`"},
    {"server/game_module.hpp", "GameModule", "## Its rules: `GameModule`"},
    {"net/net_module.hpp", "NetModule", "## Its network: `NetModule`"},
    {"net/server_asks.hpp", "ServerAsks", "`ServerAsks` (", true},
    {"net/module_listen.hpp", "ModuleListen", "`ModuleListen` (", true},
    {"net/module_forward.hpp", "ModuleForward", "`ModuleForward` (", true},
    {"net/join_quirks.hpp", "JoinQuirks", "`JoinQuirks` (", true},
    {"client/module/client_module.hpp", "ClientModule", "## Its window: `ClientModule`"},
    {"client/effects/world_fx.hpp", "FxModule", "## Its effects: `FxModule`"},
    {"client/module/game_screen.hpp", "GameScreen", "## Its 2D: `GameScreen`"},
    {"menu/own_look.hpp", "OwnLook", "`games/shooters_edge/menu/own_look.hpp`", true},
    {"menu/classic_view.hpp", "ClassicPages", "`games/shooters_edge/menu/classic_view.hpp`", true},
    {"bots/bot_module.hpp", "BotModule", "`games/shooters_edge/bots/bot_module.hpp`", true},
    {"bots/bot_table.hpp", "BotTable", "`games/shooters_edge/bots/bot_table.hpp`", true},
    {"hub/looks.hpp", "HubLook", "`games/shooters_edge/hub/looks.hpp`", true},
    {"client/hud/hub_board.hpp", "HubBoard", "`games/shooters_edge/client/hud/hub_board.hpp`",
     true},
    {"labs/stage_hooks.hpp", "StageHooks", "`games/shooters_edge/labs/stage_hooks.hpp`", true},
};

}  // namespace

TEST(the_page_names_every_hook_a_new_game_fills) {
  const std::string page = text_of("docs/porting/hooks.md");
  CHECK_MSG(!page.empty(), "docs/porting/hooks.md does not read");
  for (const Row& row : kRows) {
    const std::string header = std::string("games/shooters_edge/").append(row.header);
    const std::string type(row.type);
    const Names members = members_of(text_of(header), row.type);
    CHECK_MSG(!members.empty(),
              std::format("{}: no struct {} there; next: mend kRows", header, type));
    size_t at = page.find(row.from);
    CHECK_MSG(at != std::string::npos,
              std::format("docs/porting/hooks.md: no text \"{}\" for {}", row.from, type));
    if (at == std::string::npos) continue;
    at += row.from.size();
    const size_t end = std::min(page.find(row.paragraph ? "\n\n" : "\n## ", at), page.size());
    const Names named = quoted_names(std::string_view(page).substr(at, end - at));
    for (const std::string& m : members)
      CHECK_MSG(named.contains(m),
                std::format(
                    "{}: {}::{} is not named in docs/porting/hooks.md; next: add it to the row of "
                    "what it is for, in {}'s section",
                    header, type, m, type));
  }
}

// A name on the page that is no member any more, looked for in the first column of the sections'
// tables and in the paragraphs that are only lists.
TEST(every_name_on_the_page_is_still_a_hook) {
  const std::string page = text_of("docs/porting/hooks.md");
  for (const Row& row : kRows) {
    const Names members =
        members_of(text_of(std::string("games/shooters_edge/").append(row.header)), row.type);
    size_t at = page.find(row.from);
    if (at == std::string::npos) continue;
    at += row.from.size();
    const size_t end = std::min(page.find(row.paragraph ? "\n\n" : "\n## ", at), page.size());
    std::string text = page.substr(at, end - at);
    if (!row.paragraph) {
      std::string cells;
      for (size_t line = text.find("\n| `"); line != std::string::npos;
           line = text.find("\n| `", line + 1))
        cells += text.substr(line, text.find(" | ", line + 3) - line);
      text = cells;
    }
    for (const std::string& name : quoted_names(text))
      CHECK_MSG(members.contains(name), "docs/porting/hooks.md: `" + name + "` is no member of " +
                                            std::string(row.type) + " (games/shooters_edge/" +
                                            std::string(row.header) + "); next: take it out");
  }
}
