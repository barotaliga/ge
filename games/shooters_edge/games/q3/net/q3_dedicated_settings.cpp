// The settings Quake III Arena's dedicated server keeps beside the rules' (q3_dedicated.hpp): its
// log, packs, rates, slots, masters and classic remix, bound to the served game; and the same made
// with no game, for the reference manual.
//
// ge:summary Quake III Arena's dedicated server: its own settings bound, and told to the manual
// ge:keywords q3 dedicated server-settings sv_pure sv_maxrate sv_master1 g_log sv_mapstart manual
// ge:skill net shooter console
// ge:test tests/shooters_edge_manual_test.cpp
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q3_dedicated;

namespace detail::q3_dedicated {

// The settings classic remix sends this server (client/remix/remix.hpp's `own_server_remix`):
// whether other games' maps are played, and where those games are installed.
void bind_other_games(Game& g) {
  g.cvars.bind({.name = "cr_enabled",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Whether the server plays Quake's, Quake II's and Return to Castle "
                        "Wolfenstein's maps too: one asked for that this game does not have is "
                        "read out of theirs, its items made this game's.",
                .kind = con::CvarKind::boolean,
                .values = "0: this game's maps alone (the default); 1: the other games' too",
                .related = "fs_basedir_q1 fs_basedir_q2 fs_basedir_rtcw cr_expansions"},
               &g.remix);
  g.cvars.bind({.name = "cr_expansions",
                .fallback = "1",
                .flags = con::kServer,
                .help = "Whether the other games' mission packs' maps are played too while "
                        "cr_enabled is on.",
                .kind = con::CvarKind::boolean,
                .values = "1: played (the default); 0: their base games' maps alone",
                .related = "cr_enabled"},
               &g.remix_packs);
  static constexpr const char* kValues =
      "\"\": this game's own (the default); q1: Quake's; q2: Quake II's; rtcw: Return to Castle "
      "Wolfenstein's";
  constexpr const char* kFlagValues = "\"\": this game's own (the default); q2: Quake II's";
  struct Word {
    std::string_view name, help, related;
    const char* values = kValues;
  };
  constexpr Word kWords[] = {
      {.name = "cr_items",
       .help = "Whose weapons the players fire while cr_enabled is on, from the next map: sets "
               "sv_wear.",
       .related = "cr_enabled cr_physics sv_wear"},
      {.name = "cr_physics",
       .help = "Whose movement the players run, jump and strafe with while cr_enabled is on: sets "
               "sv_physics.",
       .related = "cr_enabled cr_items sv_physics"},
      {.name = "cr_player_collision",
       .help = "Whose boxes the players stand and crouch in while cr_enabled is on, from the next "
               "map: sets sv_body.",
       .related = "cr_enabled cr_physics sv_body"},
      {.name = "cr_grapple",
       .help = "Whose grapple the players throw by the key of +hook while cr_enabled is on, from "
               "the next map: sets sv_grapple.",
       .related = "cr_enabled cr_techs sv_grapple",
       .values = kFlagValues},
      {.name = "cr_techs",
       .help = "Whose techs lie on the map, one to a player, while cr_enabled is on, from the next "
               "map: sets sv_techs.",
       .related = "cr_enabled cr_grapple sv_techs",
       .values = kFlagValues}};
  for (size_t i = 0; i < std::size(kWords); i++)
    g.cvars.bind({.name = kWords[i].name,
                  .fallback = "",
                  .flags = con::kServer,
                  .help = kWords[i].help,
                  .kind = con::CvarKind::text,
                  .values = kWords[i].values,
                  .related = kWords[i].related},
                 &g.remix_words[i]);
  for (size_t i = 0; i < std::size(g.installs); i++) {
    const std::string id(kRemixInstalls[i]);
    const gc::content::Profile* game = gc::content::find_profile(id);
    g.cvars.bind({.name = client::basedir_setting(id),
                  .fallback = "",
                  .flags = con::kServer,
                  .help = "The folder " + std::string(game != nullptr ? game->what : id) +
                          " is installed in, whose maps are read while cr_enabled is on.",
                  .kind = con::CvarKind::text,
                  .values = "\"\": none (the default); FOLDER: that install",
                  .related = "cr_enabled"},
                 &g.installs[i]);
  }
}

// The console told whose maps the server plays as `cr_enabled` or an install moves, in the words
// Quake's and Quake II's servers have; or which folder is not a whole game's.
void tell_remix(Game& g) {
  const std::string now = [&g] {
    std::string all = g.remix ? "on" : "";
    for (const std::string& at : g.installs)
      if (g.remix) all.append("\n").append(at);
    return all;
  }();
  if (now == g.remix_said) return;
  g.remix_said = now;
  if (now.empty()) return;
  client::RemixState st;
  for (const client::KnownGame& k : other_games(g)) {
    const gc::content::Profile* p = gc::content::find_profile(k.id);
    client::KnownGame whole{k.id, "", client::Edition::full};
    std::string why;
    if (p == nullptr || !client::check_game_folder(k.basedir, &whole.basedir, &why, *p)) {
      g.said.push_back(why);
    } else if (client::edition_of(whole.basedir, *p) != client::Edition::full) {
      g.said.push_back("Classic remix needs the full " + std::string(p->what) + ": " + k.basedir +
                       " is not.");
    } else if (st.other.empty()) {
      st.other = k.id;
    } else {
      st.more.push_back(whole);
    }
  }
  g.said.push_back(st.other.empty()
                       ? "Classic remix has no other game's maps to play: set fs_basedir_q1, "
                         "fs_basedir_q2 or fs_basedir_rtcw to the folder that game is installed "
                         "in."
                       : client::remix_on_line(st));
}

// The remix's words as they stand put into the settings the rules read, each when it moves: a value
// set by the rules' own name holds until then.
void take_remix_words(Game& g, bool in_map) {
  tell_remix(g);
  constexpr const char* kTold[] = {"sv_wear", "sv_physics", "sv_body", "sv_grapple", "sv_techs"};
  constexpr const char* kNames[] = {"cr_items", "cr_physics", "cr_player_collision", "cr_grapple",
                                    "cr_techs"};
  for (size_t i = 0; i < std::size(kTold); i++) {
    const std::string now = g.remix && g.remix_words[i] != "q3" ? g.remix_words[i] : "";
    if (now == g.remix_worn[i]) continue;
    g.remix_worn[i] = now;
    g.cvars.set(kTold[i], now, con::Source::local);
    if (in_map && i != 1)
      g.said.push_back(std::string(kNames[i]) + " takes effect on the next map.");
  }
}

ge::gen3::ServerDefaults server_defaults() {
  ge::gen3::ServerDefaults from;
  if (ship_masters)
    for (size_t i = 0; i < std::size(kQ3CommunityMasters); i++)
      from.masters[i] = kQ3CommunityMasters[i];
  from.masters_note =
      "\"\": none (a debug build's default; a release build's first three are the community's "
      "masters)";
  from.master_port = kQ3MasterPort;
  return from;
}

void bind_server_settings(Game& g) {
  ge::gen3::bind_server_settings(g.cvars, g.set, server_defaults());
  ge::gen3::bind_match_log(g.cvars, g.log, "games.log");
  g.cvars.bind({.name = "ui_singleplayeractive",
                .fallback = "0",
                .help = "1 while the single-player ladder plays on this server: it answers no "
                        "challenge and no info ask, so it is never found or joined from outside.",
                .kind = con::CvarKind::boolean,
                .values = "0: an ordinary server (the default); 1: the ladder's own; killserver "
                          "sets it back to 0",
                .related = "g_gametype killserver"},
               &g.single_player);
  bind_gen3_voice(g.cvars, g.serve.voice.set);
  bind_other_games(g);
}

}  // namespace detail::q3_dedicated

std::vector<con::ManualEntry> q3_server_manual(std::string_view layer) {
  const auto g = std::make_unique<Game>();
  bind_server_settings(*g);
  return con::describe_settings(g->cvars, layer);
}

}  // namespace shooters_edge::net
