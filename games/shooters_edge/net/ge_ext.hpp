// SHOOTER'S EDGE'S OWN EXTENSION BITS (`*ge_ext`), which our servers of every game offer and our
// client asks for: they travel in user info and server info as the z set does, so a classic client
// never asks for one and never gets a message it does not know. QuakeWorld's families beside them
// (x, x2, mvd, z) are games/q1/net/qw_ext.hpp's; Quake II's server reads only these.
//
// ge:summary Shooter's Edge's own extension bits (`*ge_ext`), shared by every game's server
// ge:keywords watched-commands svc-watched
// ge:keywords extensions ge_ext ge-bits named-effects item-back settings-sheet native-link
// ge:keywords every-frame hit-reports arsenal voice account-key client-clock
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_wire_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::net {

// The challenge's word for the native link (`getchallenge native` answered: kGeNative its bits;
// with kGeNativeSealed the host id u64 and the master's tag u64 follow, net/native.hpp).
constexpr uint32_t kMagicNative = 0x4556544e;

// The game's own set (`*ge_ext`, as the z set travels): named effects, svc ids 120 and 121; the
// aim help's bend told to the player it helped, svc id 122 (the client turns the view onto it);
// a download's archive, svc id 123 before the download (the client keeps the file in a partial of
// that archive: engine/vfs/partial.hpp); the other players' moves on Quake II's server, svc id
// 124 after each frame (the client runs them forward as the QuakeWorld join does:
// games/q2/net/q2_predict.hpp); the easy jump's share on Quake II's server, svc id 126 when it
// changes (the client strafes at it: games/q2/net/q2_remote.hpp); the tag of the key its logins'
// tickets are signed with, svc id 127 once known (Quake II has no server info to carry
// `*accountkey`: our client logs itself in by it, net/remote.hpp); the feel Quake II's
// server runs every player's move on (shooters_edge/games/q2/defs/q2_move.hpp's Q2Feel), svc id 122
// when it changes (the client predicts on it: games/q2/net/q2_predict.hpp); voice on Quake II's
// server, the first game's voice message as svc id 121 down and clc id 83 up (net/voice_route.hpp),
// and on a third-generation game's server the same message behind a message's end
// (net/gen3_voice.hpp); every rules frame of Quake II's server (`sv_fps` past 10), numbered by the
// frames the level has run, where a stock client gets the tenths alone
// (games/q2/net/q2_net_server.hpp); an item taken and when it comes back, svc id 119 to a spawned
// client when it is taken and again as it changes (the client draws it coming back ahead of time,
// shooters_edge/classic/enhance/hologram.hpp), on either server; the damage the player dealt (the
// hit marker's: Quake II's temporary entity 128, the QuakeWorld server's svc id 118) on either
// server; named effects (bit 1) on Quake II's server are Quake's looks of Quake's weapons fired by
// its rules under classic remix, temporary entities 129 to 134 (games/q2/server/q2_wire.hpp's
// `quake_looks`); the server's settings sheet (engine/server/sheet.hpp), svc id 125 in answer to
// `ge_sheet` (games/q1/net/qw_sheet.hpp); the weapons the player holds and his ammunition of each
// kind on Quake II's server, svc id 118 when they change (the window predicts a weapon change on
// them: games/q2/net/q2_weapon.hpp); the native link on the QuakeWorld server (`native_config`):
// our client asks `getchallenge native`, and a server with the link answers kMagicNative with the
// bit in the challenge, which sends the client back to join through the server's node; no one else
// sees it; the map pack on Quake II's server (bit 32768): the stuffed line `mappack <path>` before
// `precache` when the map is played out of its pack (engine/vfs/map_pack.hpp), which our client
// fetches whole in place of the map and each of its files, and before both `maprepo <told>` when
// the server names map repositories (net/map_repo_host.hpp), which our client asks a map it lacks
// of first; the match's phase on Quake II's server (bit 65536), svc id 114 with the phase in the
// words QuakeWorld's `status` says it (Standby, Countdown, In progress, End; "" with no lobby) at
// the start and as it changes, so our client records a match on its own there as on QuakeWorld's
// (client/demos/match_auto.hpp); every player's frags on Quake II's server (bit 131072), svc id 115
// with each player's slot and frags as they change, so our client's announcer tells the lead there
// as on QuakeWorld's (client/remix/remix_voice.hpp); the client's clock on the QuakeWorld server
// (bit 262144), offered only while the server writes every player's own recording
// (games/q1/net/qw_pov_record.hpp): our client honours it unasked and sends clc id 84 with each
// move, the times it received each packet and made each command by its own clock; our own weapons
// predicted (bit 524288) on the QuakeWorld server: under `cr_items se` a client that asks gets the
// true weapon state with flag 4 (classic/weapon_predict.hpp's `WeaponRules::own`), any other the
// flags that turn its prediction off; the commands of the player a spectator follows (bit 1048576)
// on Quake II's and the QuakeWorld server: svc id 112 (`kSvcWatched`) with his frame, a short
// length and a packet of replay/watched_wire.hpp, to a spectator alone and never with
// `sv_demo_inputs 0`.
constexpr uint32_t kGeNamedEffects = 1, kGeAimBend = 2, kGeDownloadOrigin = 4, kGeOtherMoves = 8,
                   kGeSpeedJumpShare = 16, kGeAccountKey = 32, kGeMoveFeel = 64, kGeVoice = 128,
                   kGeEveryFrame = 256, kGeItemBack = 512, kGeHitReports = 1024, kGeSettings = 2048,
                   kGeArsenal = 4096, kGeNative = 8192, kGeNativeSealed = 16384, kGeMapPack = 32768,
                   kGeMatchPhase = 65536, kGeScores = 131072, kGeClock = 262144,
                   kGeOwnWeapons = 524288, kGeWatchedCommands = 1048576;

constexpr uint8_t kSvcWatched = 112;

}  // namespace shooters_edge::net
