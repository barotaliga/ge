// THE REST OF WHAT A LEVEL'S SCRIPTS DO TO ITS SCENES: sounds and music, a character's marks,
// manner and gear, and a scripted entity's turns, clips and halts (rtcw_campaign_host.hpp hands
// each such action here). What is the game's to pass on (loops, words to the clients, settings) is
// left in `RtcwCampaign::scene`; sounds go among those of `game.anims.sounds`, by entity number.
//
// - **Heard**: `playsound` (a character with a second idle stands in it once it has spoken with no
//   enemy ever held; an entity's may loop, until `stopsound`), `mu_start`, `mu_play`, `mu_stop`,
//   `mu_fade` (a client's own words, told to all) and `mu_queue` (the track that follows).
// - **Marks, on or off**: `godmode` (nothing takes its health), `notarget` (no one sees or hears
//   it), `knockback` (off: a blow does not drive it), `zoom` (it looks through binoculars, given
//   to it either way), `explicit_routing` (it walks straight at markers), `parachute` (its clips
//   ask for it), `cigarette`, `lockplayer` (its hands are not listened to).
// - **Its manner**: `movetype walk|crouch|run|default` until told otherwise, `statetype
//   alert|relaxed` (its mood set as it is, no event sent), `attrib <name> <value>` (an unknown name
//   does nothing), `facetargetangles <name>` (it turns the way that thing is turned).
// - **`fireattarget <name> [ms]`**: it stands, turns to the thing from its eye and, facing it to
//   the degree (within 25 when the thing moves), holds its trigger; done once it has fired, and has
//   kept at it for longer than the time when one is given. It does not reload meanwhile.
// - **Its things**: `sethealth`, `setarmor` (added to what it has), `givearmor` (an item's worth,
//   100 at most), `giveinventory` (a key), `suggestweapon` (the client's to follow), `catchfire`.
// - **Its place**: `teleport <name>` (a unit above the place, turned its way, killing whoever is in
//   it), `pushaway <name>` (that character thrown 200 ahead and 200 aside of the line to it).
// - **The level's**: `foundsecret`, `objectivesneeded`, `cvar <name> <value>` (not `objective`).
// - **An entity's own**: `faceangles` (holds until turned), `playanim` (`looping forever` goes on
//   beside the script until its next `playanim`), `halt` (it stops where it is, and the script
//   holds a frame).
// - **A camera**: `startcam <file>`, `startcamblack <file>` (the screen black first), `stopcam`:
// the
//   player's client is told, and runs it (rtcw_game_camera.hpp).
// - `print` and `abort_if_loadgame` are done at once, with nothing to show.
//
// ge:summary Return to Castle Wolfenstein's scene orders: sounds, music, marks, manner, gear,
// ge:summary teleports, and scripted entities turned, played and halted
// ge:keywords rtcw level-script playsound stopsound mu_start mu_play mu_stop mu_fade mu_queue
// ge:keywords godmode notarget knockback zoom explicit_routing parachute cigarette lockplayer
// ge:keywords movetype statetype attrib facetargetangles fireattarget teleport pushaway catchfire
// ge:keywords foundsecret sethealth setarmor givearmor giveinventory faceangles playanim halt
// ge:skill shooter
// ge:test tests/rtcw_campaign_scene_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_orders.hpp"

namespace shooters_edge::server {

// The entity flag of a character with a cigarette.
inline constexpr int32_t kRtcwFlagSmokes = 0x04000000;

// A character's (or the player's) order carried out when it is one of the above
// (rtcw_campaign_order's answer).
bool rtcw_campaign_scene_order(const RtcwOrder& o, bool& done, std::string& fault);

// A scripted entity's command, the same: `cs` its script, at the command its run stands at.
bool rtcw_campaign_scene_command(RtcwGame& game, RtcwCampaign& c, RtcwCampaignScript& cs,
                                 const RtcwEntityCommand& command, bool& done);
// Its clip that plays on beside its script, for the frame.
void rtcw_campaign_scene_plays_on(RtcwGame& game, const RtcwCampaignScript& cs);

}  // namespace shooters_edge::server
