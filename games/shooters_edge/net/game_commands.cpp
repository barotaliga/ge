// The game's own commands from the window's console (game_commands.hpp).
//
// ge:summary The game's own commands from the window's console: cmd, Quake II's screen words
// ge:keywords cmd client-command send_game_command add_server_commands
// ge:skill shooter console
// ge:test tests/shooters_edge_game_commands_test.cpp
#include "shooters_edge/net/game_commands.hpp"

#include <sstream>
#include <utility>

#include "console/console.hpp"
#include "net/address.hpp"
#include "server/server.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

// The game words go to the game's rules: a joined server's, or the window's own game's where its
// rules answer them (client_module.hpp's `rules_words`).
bool rules_take_words(const client::Listen& l, const Remote& r) {
  if (r.active) return r.joined != nullptr && r.joined->quirks.rules_words;
  const client::ClientModule* m = client::listen_module(l);
  return m != nullptr && m->rules_words;
}

bool send_game_command(client::Listen& l, Remote& r, const std::string& line) {
  if (r.active) {
    remote_command(r, line);
    return true;
  }
  return client::listen_say(l, line);
}

std::string keep_favourite(ge::console::Console& con, const Remote& r) {
  if (!r.active) return "You are on no server to keep among your favourites.";
  if (r.own_server) return "The server you host is not kept among your favourites.";
  ge::console::Cvar* kept = con.cvars().find("sb_servers");
  if (kept == nullptr) return "This game keeps no favourite servers.";
  const std::string address = ge::net::to_string(r.server);
  std::istringstream words(kept->value);
  for (std::string w; words >> w;)
    if (w == address) return address + " is among your favourites already.";
  const std::string now = kept->value.empty() ? address : kept->value + " " + address;
  (void)con.cvars().set(*kept, now, ge::console::Source::local);
  return "Kept " + address + " among your favourites.";
}

void add_server_commands(ge::console::Console& con, client::Listen& l, Remote& r) {
  using Con = ge::console::Console;
  using Args = ge::console::Args;
  home_listen_commands(con, l, r);  // the home game's administrator's words
  con.add_command("cmd", "cmd <line>: Sends the line to the game's rules as your own command.",
                  [&l, &r](Con& c, const Args& a) {
                    const std::string line = a.rest(0);
                    if (line.empty())
                      c.print("cmd: type the command to send after it.");
                    else if (!send_game_command(l, r, line))
                      c.print("You need to be in a game for that.");
                  });
  con.set_command_related("cmd", "complete");
  // The grapple's key in every game (`cr_grapple`): the rules throw the hook and let it go.
  const auto hook = [&l, &r](const char* word) {
    return [&l, &r, word](Con&, const Args&) { (void)send_game_command(l, r, word); };
  };
  con.add_command("+hook",
                  "+hook: Throws the grapple's hook, and holds on while the key is down, in a match "
                  "that has one (cr_grapple).",
                  hook("hook"));
  con.add_command("-hook", "-hook: Lets the grapple go.", hook("unhook"));
  con.set_command_related("+hook", "cr_grapple");
  con.add_command("sb_favourite",
                  "sb_favourite: Keeps the server you are on among your favourites, the servers "
                  "JOIN A GAME always asks (sb_servers).",
                  [&r](Con& c, const Args&) { c.print(keep_favourite(c, r)); });
  con.set_command_related("sb_favourite", "sb_servers");
  // The server settings page's sheet (remote_sheet.hpp): the window's own match server's read in
  // process, else the server joined's.
  r.sheet.local = [&l, &r](ge::server::SettingsSheet& out) {
    if (r.active || !l.match || l.match->game == nullptr || l.match->game->sheet == nullptr)
      return false;
    l.match->game->sheet(l.match->state, 0, out);
    return true;
  };
  con.add_command("serversheet",
                  "serversheet open|refresh|changed|close: Asks for the server settings page's "
                  "sheet, keeps it, asks again after a change, or lets it go.",
                  [&r](Con&, const Args& a) {
                    remote_sheet_command(r, a.size() > 1 ? a[1] : std::string("refresh"),
                                         static_cast<double>(r.now_us) * 1e-6 + r.owed_s);
                  });
  con.set_command_related("serversheet", "serverinfo");
  // Quake II's `help` alone is the help computer, a word its rules answer: with a Quake II game
  // up it goes there; `help <name>` stays the console's.
  if (const auto it = con.commands().find("help"); it != con.commands().end()) {
    const Con::Command ours = it->second;
    con.add_command(
        "help", ours.help + " In Quake II, help alone opens the help computer.",
        [&l, &r, fn = ours.fn](Con& c, const Args& a) {
          if (a.size() == 1 && rules_take_words(l, r) && send_game_command(l, r, "help")) return;
          fn(c, a);
        },
        ours.flags);
    con.set_command_values("help", ours.values);
    con.set_command_related("help", ours.related);
  }
  // `disconnect` with no server joined leaves the game the window hosts (a deathmatch, a coop
  // game, single player): its server stops, the others on it are dropped and the title comes
  // back, as the classic games do; joined, it leaves the server as before.
  if (const auto it = con.commands().find("disconnect"); it != con.commands().end()) {
    const Con::Command ours = it->second;
    con.add_command(
        "disconnect",
        "disconnect: Leaves the server joined, or ends the game you are hosting and goes back to "
        "the title.",
        [&l, &r, fn = ours.fn](Con& c, const Args& a) {
          if (r.active || l.server == nullptr) {
            fn(c, a);
            return;
          }
          client::listen_stop(l);
          c.print("You left the game.");
        },
        ours.flags);
    con.set_command_values("disconnect", ours.values);
    con.set_command_related("disconnect", ours.related);
  }
  // Quake II's words, to its rules: the server joined's, else the window's own game's.
  static constexpr const char* kQ2WordsHelp[] = {
      "Shows Quake II's scoreboard; nothing in another game.",
      "Opens Quake II's inventory; nothing in another game.",
      "Closes Quake II's inventory; nothing in another game.",
      "Selects the next item in Quake II's inventory; nothing in another game.",
      "Selects the item before in Quake II's inventory; nothing in another game.",
      "Selects the next weapon in Quake II's inventory; nothing in another game.",
      "Selects the weapon before in Quake II's inventory; nothing in another game.",
      "Selects the next power-up in Quake II's inventory; nothing in another game.",
      "Selects the power-up before in Quake II's inventory; nothing in another game.",
      "Uses the selected item in Quake II's inventory; nothing in another game.",
      "Drops the selected item in Quake II's inventory; nothing in another game.",
      "Switches to the next weapon, in every game.",
      "Switches to the weapon before, in every game.",
  };
  static_assert(std::size(kQ2WordsHelp) == std::size(kQ2Words));
  for (size_t i = 0; i < std::size(kQ2Words); ++i) {
    const char* word = kQ2Words[i];
    const std::string w(word);
    con.add_command(word, w + ": " + kQ2WordsHelp[i], [&l, &r](Con& c, const Args& a) {
      if (rules_take_words(l, r))
        send_game_command(l, r, a[0]);
      else if (a[0] == "weapnext" || a[0] == "weapprev")  // Quake's impulses
        c.insert(a[0] == "weapnext" ? "impulse 10\n" : "impulse 12\n");
    });
  }
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"invdrop", "inven invuse"},
      {"inven", "putaway invnext invprev invuse"},
      {"invnext", "invprev invnextw invnextp inven"},
      {"invnextp", "invprevp invnext"},
      {"invnextw", "invprevw invnext"},
      {"invprev", "invnext inven"},
      {"invprevp", "invnextp"},
      {"invprevw", "invnextw"},
      {"invuse", "inven invdrop"},
      {"putaway", "inven"},
      {"score", "inven"},
      {"weapprev", "weapnext"}};
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

}  // namespace shooters_edge::net
