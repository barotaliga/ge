// THE HELD WEAPON PREDICTED IN THE JOINED WINDOW: the player's settings for it and the last pass's
// state, on the window's join (net/remote.hpp) for every game. Each game's row runs the pass by its
// own rules (Quake's: q1/net/qw_remote_weapon.hpp; Quake II's: q2/net/q2_weapon.hpp); `predict`
// (`cl_predict_weapon`) is read by every game.
//
// ge:summary The held weapon predicted in the joined window: the settings and the last pass's state
// ge:keywords weapon-prediction cl_predict_weapon remote-weapon fired shown
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_weapon_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "shooters_edge/classic/weapon_predict.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/net/weapon_shown.hpp"

namespace shooters_edge::net {

// The stats the prediction draws over.
inline constexpr int kWeaponDrawn[] = {client::kStatWeapon,  client::kStatAmmo,
                                       client::kStatShells,  client::kStatNails,
                                       client::kStatRockets, client::kStatCells,
                                       client::kStatActiveWeapon};

struct RemoteWeapon {
  // The settings (bound by add_remote_commands).
  bool predict = true;  // cl_predict_weapon
  int sound_mask = 1;   // cl_predict_weapon_sound
  int buffer = 1;       // cl_predict_weapon_buffer
  // The last pass.
  bool on = false;                 // it predicted
  ge::classic::WeaponState shown;  // the state at the shown command
  uint32_t played_to = 0;          // the newest command whose shots have played
  float last_shot[16] = {};        // the weapon clock of each sound's last play, by kind
  bool frames_live = false;        // the server has sent a weapon frame other than 0
  WeaponPlayed played;             // the sounds played, by command, for the server's copies
  uint32_t copies_from = 0;        // the acknowledged command at the last pass
  uint32_t filled_late = 0;        // the server's copies that matched none and played (labs)
  // The shots this pass played first, with the command each was fired on (own_missiles.hpp
  // throws the nails, rockets and grenades among them).
  struct Fired {
    ge::classic::WeaponEvent shot;
    uint32_t command = 0;
    bool midair = false;  // the state's midair flag: the rocket flies at twice the speed
    int weapon = 0;       // the weapon in hand that fired it, under `rules`
    ge::classic::WeaponRules rules = ge::classic::WeaponRules::quake;
  };
  std::vector<Fired> fired;
  // What the drawn state held before the prediction drew over it (`applied`).
  bool applied = false;
  int32_t stats[client::kStatCount] = {};
  int frame = 0;
};

// The drawn stats and frame put back to the server's (before the next frames are read).
inline void weapon_restore(RemoteWeapon& w, client::DemoState& d) {
  if (!w.applied) return;
  for (const int k : kWeaponDrawn) d.stats[k] = w.stats[k];
  if (d.player >= 0 && static_cast<size_t>(d.player) < d.players.size())
    d.players[static_cast<size_t>(d.player)].weapon_frame = w.frame;
  w.applied = false;
}

}  // namespace shooters_edge::net
