// THE JOINED WINDOW'S WEAPON PREDICTED (QuakeWorld's weapon prediction, mvd bit 0x80): the
// player's weapon state as the server last acknowledged it (games/q1/net/qw_delta.hpp), run forward
// over every command sent since by Quake's rules (shooters_edge/classic/weapon_predict.hpp), so a
// shot is drawn and heard when the button goes down, not a round trip later.
//
// THE SHOWN COMMAND: the one `cl_predict_weapon_buffer` + 1 before the next to send (1: the second
// newest), never past the newest, never before the second after the acknowledged one. The weapon
// drawn, its frame, the ammunition on the bar and the active weapon are the prediction's at that
// command; each pass rebuilds them from the server's state, so the server corrects a mistake at
// its next frame.
//
// THE FRAME is drawn from the prediction only once the server has sent a weapon frame other than 0
// (rules that animate it); rules that never do leave the hand to play its own shot.
//
// SHOTS AND SOUNDS: a shot is played once, when the shown command first reaches its command; a
// shot a correction moves by a command is not played twice (one of the same sound within 0.05 s
// of weapon clock is the same shot), and the lightning gun's hit at most once per 0.6 s. Each
// counts in `DemoState::own_shots`, which the window's hand fires on (client/held/held.cpp). The
// server's own copies on the player's entity (channel 1's weapon sounds, the axe's hit kept under
// `cl_predict_weapon_sound` 1, and channel 0's lightning start) are matched to the sounds the
// prediction played, by kind and command (`WeaponPlayed`, net/weapon_shown.hpp), and dropped; a
// copy that matches none is a shot the prediction missed and plays late. With the setting above 1
// its bits name the weapons left to the server (2 axe, 4 shotgun, 8 super
// shotgun, 16 nailgun, 32 super nailgun, 64 grenades, 128 rockets, 256 lightning).
//
// OFF: `cl_predict_weapon 0`, `cl_predict 0`, a spectator, a server that did not agree the bit or
// that sends flags 255, the intermission, a pause. Off, the drawn state is the server's.
//
// THE DRAWN STATE PUT BACK (`weapon_restore`): the stats and frame the prediction drew over are
// put back to the server's before the next frames are read, since a server sends a stat only when
// it changes.
//
// ge:summary QuakeWorld's weapon predicted in the joined window: the shown command, shots, sounds
// ge:keywords weapon-prediction cl_predict_weapon cl_predict_weapon_sound cl_predict_weapon_buffer
// ge:keywords cl_pext_weaponprediction predicted-sound shown-command own_shots weapon_restore
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_weapon_test.cpp
#pragma once

#include <string>

#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/net/remote_weapon.hpp"

namespace shooters_edge::net {

// One pass: the weapon run forward from `c`'s acknowledged state to the shown command and drawn
// into `d` (the stats, the player's frame), its new shots added to `d.started` and counted in
// `d.own_shots`, the server's copies of them dropped (any other plays late). `waterlevel` the
// predicted move's, `origin` the player's drawn place; `w_rank` the player's best-weapon order (""
// Quake's).
void weapon_predict(RemoteWeapon& w, const QwClientEnd& c, client::DemoState& d, int waterlevel,
                    const ge::shooter::Vec3f& origin, const std::string& w_rank);

}  // namespace shooters_edge::net
