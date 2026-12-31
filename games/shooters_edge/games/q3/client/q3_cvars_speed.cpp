// Quake III Arena's game speed and its sound's Doppler shift in the window (q3_cvars.hpp):
// `timescale` and `fixedtime` told to the server this window hosts, `s_doppler` heard.
//
// ge:summary Quake III Arena's timescale and fixedtime told to its own server, and s_doppler
// ge:keywords q3 timescale fixedtime game-speed hostline add_q3_game_speed s_doppler doppler
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/games/q3/client/q3_cvars_internal.hpp"

namespace shooters_edge::client {

float& q3_doppler_strength() {
  static float strength = 1;
  return strength;
}

void add_q3_game_speed(con::Console& c) {
  struct Speed {
    const char *name, *fallback, *help, *values, *related;
    double max;
  };
  static constexpr Speed kSpeeds[] = {
      {"timescale", "1", "How fast a game you host runs, against the wall's clock.",
       "1: as it should (the default); 0.01..100: that many times as fast, while the server "
       "allows cheats",
       "fixedtime cg_timescaleFadeEnd", 100},
      {"fixedtime", "0", "Game time every frame of a game you host, in milliseconds.",
       "0: the wall's time (the default); 1..1000: that many ms a frame, over timescale",
       "timescale", 1000}};
  for (const Speed& s : kSpeeds) {
    if (c.cvars().find(s.name) != nullptr) continue;
    c.cvars().add({.name = s.name,
                   .fallback = s.fallback,
                   .flags = con::kCheat,
                   .help = s.help,
                   .min = 0,
                   .max = s.max,
                   .values = s.values,
                   .related = s.related});
    // Told to the window's own server, which runs the match and checks its own cheats; a game
    // switched to puts them back to what they already were, with nothing to tell.
    c.cvars().on_change(s.name, [&c, name = std::string(s.name),
                                 last = std::string(s.fallback)](const con::Cvar& cv) mutable {
      const std::string was = std::exchange(last, cv.value);
      if ((was == cv.fallback && was == cv.value) || !c.has_command("hostline")) return;
      c.execute("hostline " + name + " " + cv.value);
    });
  }
  // `levelshot` is the game's server command (the player moved to the intermission's spot, then the
  // picture asked for); the window's own picture of the next frame is the server's to ask for.
  if (c.has_command("levelshot")) {
    if (!c.has_command("q3_levelshot"))
      c.add_command("q3_levelshot",
                    "q3_levelshot: Asks the server you host for the level's picture in the menus "
                    "(cheats on, a free for all).",
                    [](con::Console& k, const con::Args&) { k.execute("cmd levelshot"); });
    c.add_command_own("levelshot", "q3_levelshot");
    c.add_command_synonym("q3_levelshot_take", "levelshot");
  }
  // A moving sound's pitch shifts as it passes: a rocket's roar rises as it nears and falls away.
  if (c.cvars().find("s_doppler") == nullptr)
    c.cvars().bind({.name = "s_doppler",
                    .fallback = "1",
                    .flags = con::kArchive,
                    .help = "How strongly a moving sound's pitch shifts as it comes and goes.",
                    .min = 0,
                    .max = 2,
                    .values = "1: as sound does (the default); 0: never; 0..2: that strength",
                    .related = "s_volume"},
                   &q3_doppler_strength());
}

}  // namespace shooters_edge::client
