// Quake III Arena's own settings: q3_cvars.hpp. Every setting the game registers, in one call.
//
// ge:summary Quake III Arena's own settings: every one registered in one call
// ge:keywords q3 cvars add_q3_cvars
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/q3/client/q3_cvars.hpp"

#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/q3/client/q3_cvars_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q3_cvars;

void add_q3_cvars(con::Console& c, GameCvarValues& v, const GameBindings& b) {
  add_q3_config_names(c);
  add_q3_orbit(c);
  // Its own HUD while it is loaded (the shell's own is the corners).
  if (c.cvars().find("hud_style") != nullptr)
    shooters_edge::hud::add_game_look(c.cvars(), "Quake III Arena");
  if (b.sbar_fill != nullptr) *b.sbar_fill = 0;  // Quake's tiles beside its status bar set aside
  // A line typed in the console with no slash: a command when its first word is one (or an alias
  // or a setting), else said to everyone, as the game says a bare line in a match (con_chat 2;
  // the view's `game_chat` is another game's own scale, where 2 says every line to the team).
  if (c.cvars().find("con_chat") != nullptr)
    c.cvars().add({.name = "con_chat",
                   .fallback = "2",
                   .help = "What a line typed in the console without a / is: a command, or "
                           "something said.",
                   .kind = con::CvarKind::integer,
                   .min = 0,
                   .max = 3,
                   .values = "0: a command; 1: said to everyone; 2: a command when its first word "
                             "is a command, alias or setting, else said (the default); 3: said to "
                             "the team",
                   .overlap = con::Overlap::same,
                   .related = "say say_team"});
  if (b.q3fx != nullptr) add_q3_fx_cvars(c.cvars(), *b.q3fx);
  if (b.q3fx != nullptr) add_q3_map_cvars(c.cvars(), *b.q3fx);
  add_q3_view_cvars(c.cvars());
  // Its music from its packs: `music <file> [loop]` and the level's music line (q3_music.hpp).
  if (b.music != nullptr) add_q3_music(c, *b.music, b.files);
  // Its mouse acceleration (cl_mouseAccel): the counts over the frame's whole milliseconds.
  if (b.controls != nullptr) b.controls->mouse.rule = ge::shooter::AccelRule::per_whole_ms;
  // Its move and turn keys count the share of the frame they were held, at each edge's own time:
  // a tap shorter than a frame moves by its length.
  if (b.controls != nullptr) b.controls->held_parts = true;
  // The lens +zoom narrows to (ours keeps its own in every other game).
  if (b.controls != nullptr)
    c.cvars().bind({.name = "cg_zoomfov",
                    .fallback = "22.5",
                    .flags = con::kArchive,
                    .help = "How narrow your view gets while the zoom key is held, in degrees.",
                    .min = 1,
                    .max = 160,
                    .values = "1..160: 22.5 the default",
                    .related = "+zoom cg_fov"},
                   &b.controls->zoom_lens);
  // The game's `weapon <n>`: that weapon taken in hand when it is carried (the join's hand checks),
  // one number and no list; numbers past the BFG (a mod's) are let be. Ours, a list chosen from
  // by the other games' rules, is set aside while this game is loaded.
  if (b.controls != nullptr && !c.has_command("weapon_pick"))
    c.add_command("weapon_pick", "weapon_pick <n>: Takes weapon n in hand when you carry it.",
                  [controls = b.controls](con::Console& k, const con::Args& a) {
                    double n = 0;
                    if (a.size() != 2 || !con::parse_number(a[1], n)) {
                      k.print("Give one weapon's number, 1 to 9.");
                      return;
                    }
                    if (n >= 1 && n <= 9) controls->buttons.impulse = static_cast<int>(n);
                  });
  c.add_command_own("weapon", "weapon_pick");
  // The game's `sizeup` and `sizedown` step its own view size (`cg_viewsize`, held to 30..100),
  // not the status bars' `viewsize` the other games' step.
  for (const auto& [word, own, step] :
       {std::tuple<const char*, const char*, int>{"sizeup", "view_bigger", 10},
        {"sizedown", "view_smaller", -10}}) {
    if (!c.has_command(own))
      c.add_command(own,
                    std::string(own) + ": Makes the view of the arena " +
                        (step > 0 ? "bigger" : "smaller") + " by 10.",
                    [step](con::Console& k, const con::Args&) {
                      if (const con::Cvar* size = k.cvars().find("cg_viewsize"))
                        k.cvars().set("cg_viewsize",
                                      std::to_string(static_cast<int>(size->number) + step),
                                      con::Source::local);
                    });
    c.add_command_own(word, own);
  }
  // A config's keys by the game's own names (cleared again by the next game's cvars).
  con::set_game_key_names(&q3_key_spelling);
  // The game's line for a press no bind takes, said only for its higher numbered buttons (the
  // pad's hat, by the game's AUX names); our keys of lower numbers stay silent, as its do.
  c.on_unbound_key([&c](std::string_view key, con::BindMode mode) {
    if (mode != con::BindMode::game) return;
    if (const std::string said = q3_unbound_line(key); !said.empty()) c.print(said);
  });
  // The window's size by the game's own mode numbers (r_mode, r_customwidth, modelist).
  ge::classic::add_classic_mode_settings(c, {.table = ge::classic::kQ3VideoModes});
  // The textures' brightness: the game multiplies their colours, ours the light they are lit by,
  // which shows the same; the game's 1 is the light as the maps were lit (our 2).
  if (b.light_intensity != nullptr) {
    c.cvars().add({.name = "r_intensity",
                   .fallback = "1",
                   .help = "How bright the walls' textures are: their colours times this.",
                   .min = 1,
                   .max = 2.5,
                   .values = "1..2.5: 1 the default, as the textures were painted",
                   .related = "r_gamma"});
    c.cvars().on_change("r_intensity",
                        [p = b.light_intensity](const con::Cvar& cv) { *p = 2 * cv.number; });
  }
  for (const std::unique_ptr<GameScreen>& s : v.screens)
    if (s->module == &q3_client_module) {
      add_q3_hud_cvars(c.cvars(), static_cast<Q3GameScreen&>(*s));
      add_q3_target_commands(c, static_cast<Q3GameScreen&>(*s).memory, b.console_view);
    }
  add_q3_roster_commands(c);
  {
    Q3GameScreen* screen = nullptr;
    for (const std::unique_ptr<GameScreen>& s : v.screens)
      if (s->module == &q3_client_module) screen = &static_cast<Q3GameScreen&>(*s);
    add_q3_vm_words(c, screen);
  }
  add_q3_net_cvars(c);
  // The game's demo freeze: 1 holds the demo playing on its frame (our demo_pause), 0 plays on.
  c.cvars().add({.name = "cl_freezeDemo",
                 .fallback = "0",
                 .help = "1 holds the demo playing on its frame; 0 lets it play on.",
                 .values = "0 (the default) or 1",
                 .related = "demo_pause timescale"});
  c.cvars().on_change("cl_freezeDemo", [&c](const con::Cvar& cv) {
    if (c.has_command("demo_pause")) c.run_now(cv.number != 0 ? "demo_pause 1" : "demo_pause 0");
  });
  add_q3_game_speed(c);
  // The single-player ladder's own record, kept between sessions: the skill played, the best place
  // on each level at each skill, the medals counted over every arena (q3/menu/q3_postgame.hpp),
  // and whether the screen after an arena lists the placings.
  c.cvars().add({.name = "g_spSkill",
                 .fallback = "2",
                 .flags = con::kArchive,
                 .help = "The skill the single-player arenas are played at, 1 to 5.",
                 .min = 1,
                 .max = 5,
                 .values = "1: I Can Win; 2: Bring It On (the default); 3: Hurt Me Plenty; 4: "
                           "Hardcore; 5: Nightmare!",
                 .related = "g_spScores1 g_spAwards"});
  for (int skill = 1; skill <= 5; skill++)
    c.cvars().add({.name = "g_spScores" + std::to_string(skill),
                   .fallback = "",
                   .flags = con::kArchive,
                   .help = "Your best place on each single-player level at skill " +
                           std::to_string(skill) + ", kept by the game.",
                   .kind = con::CvarKind::text,
                   .related = "g_spSkill"});
  c.cvars().add({.name = "g_spAwards",
                 .fallback = "",
                 .flags = con::kArchive,
                 .help = "The medals you won in the single-player arenas, counted by the game.",
                 .kind = con::CvarKind::text,
                 .related = "g_spScores1"});
  c.cvars().add({.name = "g_spVideos",
                 .fallback = "",
                 .flags = con::kArchive,
                 .help = "The tiers whose film you have seen, kept by the game.",
                 .kind = con::CvarKind::text,
                 .related = "g_spScores1"});
  c.cvars().add({.name = "com_errorMessage",
                 .fallback = "",
                 .help = "Why the last game joined was left (a kick, a refusal, a lost "
                         "connection), shown over the main page until a key is pressed.",
                 .kind = con::CvarKind::text});
  // GAME SERVER's limits kept for each game type, shown again when that type is picked.
  struct Kept {
    const char *name, *fallback, *help;
  };
  constexpr Kept kKept[] = {
      {"ui_ffa_fraglimit", "20", "The frag limit GAME SERVER offers for a free for all."},
      {"ui_ffa_timelimit", "0", "The time limit GAME SERVER offers for a free for all."},
      {"ui_tourney_fraglimit", "0", "The frag limit GAME SERVER offers for a tournament."},
      {"ui_tourney_timelimit", "15", "The time limit GAME SERVER offers for a tournament."},
      {"ui_team_fraglimit", "0", "The frag limit GAME SERVER offers for team deathmatch."},
      {"ui_team_timelimit", "20", "The time limit GAME SERVER offers for team deathmatch."},
      {"ui_team_friendly", "1", "Whether GAME SERVER offers team deathmatch with friendly fire."},
      {"ui_ctf_capturelimit", "8", "The capture limit GAME SERVER offers for capture the flag."},
      {"ui_ctf_timelimit", "30", "The time limit GAME SERVER offers for capture the flag."},
      {"ui_ctf_friendly", "0", "Whether GAME SERVER offers capture the flag with friendly fire."}};
  for (const Kept& k : kKept)
    if (c.cvars().find(k.name) == nullptr)
      c.cvars().add(
          {.name = k.name, .fallback = k.fallback, .flags = con::kArchive, .help = k.help});
  c.cvars().add({.name = "ui_spSelection",
                 .fallback = "",
                 .help = "The arena CHOOSE LEVEL opens on: its tier times four and its place in "
                         "the tier; empty, the first arena not yet won.",
                 .kind = con::CvarKind::text,
                 .related = "levelselect"});
  // The ladder's commands: the level select opened, and its record changed through the menu's
  // own screen (q3/menu/q3_postgame.hpp's `q3_ladder_command`). Each runs its line next, ahead of
  // what waits in the buffer, as an alias would (a cfg's later lines come after it).
  const auto order = [&c](const std::string& name, const std::string& help,
                          const std::string& line) {
    if (c.has_command(name)) return;
    c.add_command(name, help, [line](con::Console& k, const con::Args&) { k.insert(line); });
  };
  order("levelselect", "levelselect: Opens CHOOSE LEVEL, the single-player arenas.",
        "pushmenu single");
  order("ui_cinematics", "ui_cinematics: Opens CINEMATICS, the game's films.",
        "pushmenu cinematics");
  // TEAM ORDERS, from a key bound to it: only in a team game the player is playing in (watching,
  // or in a game without teams, the key does nothing).
  if (!c.has_command("ui_teamOrders"))
    c.add_command(
        "ui_teamOrders", "ui_teamOrders: Opens TEAM ORDERS in a team game.",
        [](con::Console& k, const con::Args&) {
          const hud::Q3Roster& roster = hud::q3_roster();
          constexpr int kTeamGame = 3, kWatching = 3;
          if (roster.game_type < kTeamGame || hud::q3_roster_own_team(roster) == kWatching) return;
          k.insert("pushmenu orders");
        });
  order("iamacheater", "iamacheater: Opens every single-player level at the first skill.",
        "menu_own iamacheater");
  order("iamamonkey", "iamamonkey: Gives you a hundred of every single-player medal.",
        "menu_own iamamonkey");
  c.cvars().add({.name = "ui_spScoreboard",
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "Whether the screen after a single-player arena lists everyone's place.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: listed (the default); 0: not"});
  // The weapon in hand (q3/defs/q3_hand.hpp): read by the join's own hand, and told to the
  // window's own server in the player's info.
  c.cvars().add({.name = "cg_autoswitch",
                 .fallback = "1",
                 .flags = con::kArchive | con::kUserInfo,
                 .help = "Whether a weapon you pick up is taken in hand at once.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: taken in hand, the machinegun apart (the default); 0: the weapon "
                           "in hand stays",
                 .related = "weapnext weapprev"});
  // The game's own spellings of the recording commands, while it is the game loaded. A spelling
  // finds its command when it is typed, so these stand whichever is registered first: a window
  // that starts on this game binds its settings before its record commands exist.
  c.add_command_synonym("stoprecord", "stop");
  c.add_command_synonym("demo", "playdemo");
  // Its `record` needs no name: the recording is the first free of demo0000 to demo9999.
  c.add_command_own("record", "record_next");
}

}  // namespace shooters_edge::client
