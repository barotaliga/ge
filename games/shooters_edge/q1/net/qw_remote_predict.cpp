// The prediction settings of a server joined (qw_remote_predict.hpp).
//
// ge:summary The prediction settings of a server joined: cl_predict and its kin, cl_lerp
// ge:keywords cl_predict cl_lerp prediction smoothing qw-client remote-settings
// ge:skill classic net console
// ge:test tests/shooters_edge_remote_test.cpp
#include "shooters_edge/q1/net/qw_remote_predict.hpp"

#include "console/console.hpp"
#include "shooters_edge/q1/net/qw_remote.hpp"

namespace shooters_edge::net {

void add_remote_predict_cvars(ge::console::Console& con, Remote& r) {
  con.cvars().bind({.name = "cl_predict",
                    .fallback = "1",
                    .help = "Whether your own moves on a server you joined are shown at once "
                            "rather than when the server answers.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: drawn where the server last put you, a round trip late; 1: "
                              "predicted as you move (the default)"},
                   &r.predict);
  // The held weapon predicted (remote_weapon.hpp).
  con.cvars().bind(
      {.name = "cl_predict_weapon",
       .fallback = "1",
       .help = "Whether your weapon's shots, frames and ammunition on a server you joined are "
               "shown as you fire.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: as the server sends them, a round trip late; 1: predicted (the default)"},
      &r.weapon.predict);
  con.cvars().bind(
      {.name = "cl_predict_weapon_sound",
       .fallback = "1",
       .help = "Which of your weapon's sounds play as you fire rather than when the server sends "
               "them. Above 1, the value adds up 2 to the power of each weapon's key to leave to "
               "the server: in Quake 2 the axe, 4 the shotgun up to 256 the lightning gun; in "
               "Quake II 2 the blaster up to 1024 the BFG10K.",
       .min = 0,
       .max = 2047,
       .values = "0: every one from the server; 1: every one as you fire (the default); 2..2047: "
                 "those weapons left to the server"},
      &r.weapon.sound_mask);
  con.cvars().bind({.name = "cl_predict_weapon_buffer",
                    .fallback = "1",
                    .help = "How many commands behind the newest your predicted weapon is shown.",
                    .min = 0,
                    .max = 10,
                    .values = "0: the newest; 1..10: that many behind (1 the default)"},
                   &r.weapon.buffer);
  con.cvars().bind({.name = "cl_predict_projectiles",
                    .fallback = "1",
                    .help = "Whether your own nails, bolts, rockets and grenades fly the moment "
                            "you fire on a server you joined, before the server's arrive.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: only the server's; 1: yours at once (the default)"},
                   &r.missiles.on);
  con.cvars().bind(
      {.name = "cl_predict_jump",
       .fallback = "1",
       .help = "Whether you hear your jump on a server you joined the moment you jump.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: when the server's sound arrives; 1: as you jump (the default)"},
      &r.predict_jump);
  con.cvars().bind({.name = "cl_predict_teleport",
                    .fallback = "1",
                    .help = "Whether a teleporter takes you to its far end and turns you the "
                            "moment you walk in on a server you joined.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: when the server's word arrives; 1: at once (the default)"},
                   &r.predict_teleports);
  con.cvars().bind({.name = "cl_predict_push",
                    .fallback = "1",
                    .help = "Whether a push, such as a wind tunnel or a jump pad, throws you the "
                            "moment you step in on a server you joined.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: when the server's word arrives; 1: at once (the default)"},
                   &r.predict_pushes);
  con.cvars().bind(
      {.name = "cl_predict_movers",
       .fallback = "1",
       .help = "Whether doors, lifts and trains move on at their speed in your predicted move on a "
               "server you joined, so one you ride never jolts you.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: where the last frame showed them; 1: run on at their speed (the default)"},
      &r.predict_movers);
  con.cvars().bind(
      {.name = "cl_predict_smoothview",
       .fallback = "1",
       .help = "How a correction of your predicted place is eased out on a server you joined.",
       .min = 0,
       .max = 2,
       .values =
           "0: snapped at once; 0..2: eased, 1 the usual pace and higher slower (1 the default)"},
      &r.smoothview);
  con.cvars().bind({.name = "cl_predict_players",
                    .fallback = "1",
                    .help = "Whether the other players on a server you joined are run ahead from "
                            "their last command to the time drawn.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: drawn where the last frame put them; 1: run ahead (the default)"},
                   &r.predict_players);
  con.cvars().bind({.name = "cl_lerp",
                    .fallback = "1",
                    .help = "Whether missiles and movers on a server you joined are drawn moving "
                            "smoothly between the server's frames.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: drawn where the newest frame put them; 1: drawn between the last "
                              "two frames (the default)"},
                   &r.lerp);
}

}  // namespace shooters_edge::net
