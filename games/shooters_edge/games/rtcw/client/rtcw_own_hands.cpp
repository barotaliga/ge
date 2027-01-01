// ge:summary Return to Castle Wolfenstein's own keys and weapon words registered, and put in a move
// ge:keywords rtcw rtcw_own_hands add_rtcw_hand_words rtcw_hands_command held pressed
// ge:skill console shooter
// ge:test tests/rtcw_own_hands_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_own_hands.hpp"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "console/cvar.hpp"
#include "shooter/controls.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::client {

namespace con = ge::console;
namespace gc = ge::classic;

namespace {

using Command = gc::RtcwCommand;

struct Key {
  std::string_view name;
  std::string_view instead;  // the name ours has when every game's window has `name` already
  uint8_t Command::*field;   // null: the kick
  int32_t bit;
  std::string_view does;
};
constexpr Key kKeys[] = {
    {"activate",
     {},
     &Command::buttons,
     gc::kRtcwButtonActivate,
     "Opens, takes or works what you look at"},
    {"useitem", {}, &Command::buttons, gc::kRtcwButtonUseHoldable, "Uses the item you carry"},
    {"sprint", {}, &Command::buttons, gc::kRtcwButtonSprint, "Runs faster while your breath lasts"},
    {"salute", {}, &Command::buttons, gc::kRtcwButtonGesture, "Salutes"},
    {"attack2", "secondfire", &Command::weapon_buttons, gc::kRtcwWeaponAttack2,
     "Fires the weapon's second way"},
    {"zoom", "binoculars", &Command::weapon_buttons, gc::kRtcwWeaponZoom,
     "Holds the binoculars to your eyes"},
    {"quickgren",
     {},
     &Command::weapon_buttons,
     gc::kRtcwWeaponQuickGrenade,
     "Throws a grenade at once"},
    {"reload", {}, &Command::weapon_buttons, gc::kRtcwWeaponReload, "Reloads"},
    {"leanleft", {}, &Command::weapon_buttons, gc::kRtcwWeaponLeanLeft, "Leans to the left"},
    {"leanright", {}, &Command::weapon_buttons, gc::kRtcwWeaponLeanRight, "Leans to the right"},
    {"dropweapon",
     {},
     &Command::weapon_buttons,
     gc::kRtcwWeaponDrop,
     "Puts down the two-handed weapon you carry, in a multiplayer match, to take up another"},
    {"kick", {}, nullptr, 0, "Kicks"},
};

struct Word {
  std::string_view word;
  std::string_view help;
};
constexpr Word kWords[] = {
    {"weapnextinbank", "Takes the next weapon of the same kind in hand."},
    {"weapprevinbank", "Takes the weapon before of the same kind in hand."},
    {"weapalt", "Turns to the weapon's other use: a scope, a silencer, a second pistol."},
    {"weaplastused", "Takes the weapon you fired before this one in hand."},
    {"itemnext", "Chooses the next item you carry."},
    {"itemprev", "Chooses the item before among those you carry."},
    {"zoomin", "Looks closer through a scope or the binoculars."},
    {"zoomout", "Looks less close through a scope or the binoculars."},
};
constexpr Word kNumbered[] = {
    {"weaponbank", "Takes a weapon of that kind in hand, 1 to 10; again, the next of them."},
    {"weapon", "Takes the weapon of that number in hand."},
};

struct Lens {
  const char *open, *step;
  RtcwLens lens;
  const char *open_at, *step_by;
  double widest, narrowest;
  const char* through;
};
constexpr Lens kLenses[] = {
    {"cg_zoomDefaultBinoc", "cg_zoomStepBinoc", RtcwLens::kBinoculars, "22.5", "3", 36, 8,
     "the binoculars"},
    {"cg_zoomDefaultSniper", "cg_zoomStepSniper", RtcwLens::kSniper, "15", "2", 20, 4,
     "the sniper rifle's scope"},
    {"cg_zoomDefaultSnooper", "cg_zoomStepSnooper", RtcwLens::kSnooper, "40", "5", 60, 20,
     "the night scope"},
    {"cg_zoomDefaultFG", "cg_zoomStepFG", RtcwLens::kFg42, "55", "10", 55, 55,
     "the paratroop rifle's scope"},
};

void put_key(con::Console& c, const Key& key, uint32_t bit) {
  const std::string name(key.instead.empty() ? key.name : key.instead);
  std::string help = "+" + name;
  help.append(": ").append(key.does).append(" while held.");
  const bool toggles = key.bit == gc::kRtcwWeaponZoom && key.field == &Command::weapon_buttons;
  c.add_command("+" + name, help, [bit, toggles](con::Console&, const con::Args&) {
    ge::shooter::KeyToggles* const t = toggles ? rtcw_own_hands().toggles : nullptr;
    if (t != nullptr && t->zoom) {
      t->zoom_on = !t->zoom_on;
      return;
    }
    rtcw_own_hands().held |= bit;
    rtcw_own_hands().pressed |= bit;
  });
  help = "-" + name;
  help.append(": Lets that key go.");
  c.add_command("-" + name, help,
                [bit](con::Console&, const con::Args&) { rtcw_own_hands().held &= ~bit; });
  if (key.instead.empty()) return;
  for (const char* way : {"+", "-"})
    c.add_command_own(std::string(way).append(key.name), way + name);
}

}  // namespace

RtcwOwnHands& rtcw_own_hands() {
  static RtcwOwnHands hands;
  return hands;
}

void add_rtcw_hand_words(con::Console& c) {
  for (size_t n = 0; n < std::size(kKeys); ++n) put_key(c, kKeys[n], 1u << n);
  for (const Word& w : kWords) {
    std::string help(w.word);
    c.add_command(w.word, help.append(": ").append(w.help),
                  [word = w.word](con::Console&, const con::Args&) {
                    rtcw_own_hands().words.push_back({std::string(word), 0});
                  });
  }
  for (const Word& w : kNumbered) {
    std::string help(w.word);
    c.add_command(w.word, help.append(" <number>: ").append(w.help),
                  [word = w.word](con::Console& k, const con::Args& a) {
                    if (a.size() < 2) {
                      k.print(std::string(word).append(" <number>"));
                      return;
                    }
                    rtcw_own_hands().words.push_back({std::string(word), std::atoi(a[1].c_str())});
                  });
  }
}

void add_rtcw_hand_cvars(con::Cvars& v, RtcwOwnHands& hands) {
  hands.keys = {};
  hands.zoom = {};
  v.add({.name = "cg_autoswitch",
         .fallback = "2",
         .flags = con::kArchive,
         .help = "Which weapons come into hand as you pick them up.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 5,
         .values = "0: none; 1: every one; 2: one you did not have (the default); 3: a better one; "
                   "4: a new or a better one; 5: a new one that is better",
         .overlap = con::Overlap::own});
  v.on_change("cg_autoswitch", [&hands](const con::Cvar& c) {
    hands.keys.take_up = RtcwTakeUp(std::clamp(int(c.number), 0, 5));
  });
  v.bind({.name = "cg_weaponCycleDelay",
          .fallback = "150",
          .flags = con::kArchive,
          .help = "How long a weapon key waits after the last one, in milliseconds.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 1000,
          .values = "0..1000: that long (150 the default)"},
         &hands.keys.key_gap_ms);
  v.bind({.name = "cg_useWeapsForZoom",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "The next and previous weapon keys zoom while you look through a scope.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: they change weapon; 1: next looks closer (the default); 2: previous does"},
         &hands.keys.wheel_zooms);
  v.add({.name = "cg_autoactivate",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "What lies in your way is picked up as you walk over it.",
         .kind = con::CvarKind::boolean,
         .values = "0: only with the use key; 1: by walking over it (the default)"});
  v.bind({.name = "cg_autoReload",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "An empty weapon reloads by itself, in a multiplayer match.",
          .kind = con::CvarKind::boolean,
          .values = "0: only with the reload key; 1: by itself (the default)"},
         &hands.reloads);
  v.add({.name = "cg_predictItems",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "In a match, what you walk over is yours at once, not when the server answers.",
         .kind = con::CvarKind::boolean,
         .values = "0: when the server says so; 1: at once (the default)"});
  for (const Lens& l : kLenses) {
    v.bind({.name = l.open,
            .fallback = l.open_at,
            .flags = con::kArchive,
            .help = std::string("How wide you see through ") + l.through + " at first, in degrees.",
            .min = l.narrowest,
            .max = l.widest,
            .related = l.step},
           &hands.zoom.open[size_t(l.lens)]);
    v.bind({.name = l.step,
            .fallback = l.step_by,
            .flags = con::kArchive,
            .help = std::string("How much closer each press looks through ") + l.through +
                    ", in degrees.",
            .min = 0,
            .max = 60,
            .related = l.open},
           &hands.zoom.step[size_t(l.lens)]);
  }
}

void rtcw_hands_command(RtcwOwnHands& hands, Command& command) {
  const uint32_t down = hands.held | std::exchange(hands.pressed, 0u);
  for (size_t n = 0; n < std::size(kKeys); ++n) {
    if ((down >> n & 1) == 0) continue;
    const Key& key = kKeys[n];
    if (key.field == nullptr)
      command.kick = 1;
    else
      command.*key.field = uint8_t(command.*key.field | key.bit);
  }
  if (hands.toggles != nullptr && hands.toggles->zoom && hands.toggles->zoom_on)
    command.weapon_buttons |= uint8_t(gc::kRtcwWeaponZoom);
  if ((command.buttons & gc::kRtcwButtonActivate) == 0 || command.right_move == 0) return;
  const bool right = command.right_move > 0;
  command.weapon_buttons |= uint8_t(right ? gc::kRtcwWeaponLeanRight : gc::kRtcwWeaponLeanLeft);
  command.right_move = 0;
}

}  // namespace shooters_edge::client
