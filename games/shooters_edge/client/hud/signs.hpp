// THE SIGNS OVER PLAYERS' HEADS AND AN OBJECTIVE'S CARRIER, AS THE WINDOW DRAWS THEM: a small
// picture turned to the eye, hidden by whatever stands before it, coming down with a player who
// crouches and never over the viewer himself. The rules (which sign, who sees it, how high) are
// genres/shooter/signs.hpp's.
//
// - A SIGN (`r_player_signs`): someone calls something out (he said a line), has a chat line or a
//   menu up, or was not heard from for a second.
// - A CARRIER'S MARK (`r_carrier_mark`): over whoever has a flag, a document or a bomb. A game
//   names what it marks in rows of `CarrierMark`: the effect bit its server gives the carrier, the
//   picture, its size and the air under it. The sign, when there is one too, hangs above it.
//
// Both are off until asked for, in every game that never had them (and always in classic mode).
//
// WHAT EACH GAME KNOWS (`demo_signs`, a joined game's and a recording's; `listen_signs`, the
// window's own server's), in map units:
//
// | | Quake, QuakeWorld | Quake II | Quake III Arena |
// | --- | --- | --- | --- |
// | Calls out | his chat line | his chat line | the balloon as he types it |
// | Types | the `chat` key of his user info | nothing says it | its own balloon |
// | Not heard from | the age of his last move | nothing says it | its own sign |
// | Carries a flag | his effect bits | his effect bits | what he has |
//
// Quake III Arena draws its signs itself, in its own pictures
// (games/q3/client/q3_things_meshes.cpp), by the same rules. "Cannot be hurt yet" and "waits for
// help" have rows and pictures here and no user in these games: none of them guards a player who
// just arrived or has anyone to be helped up.
//
// A figure drawn as nothing but its eyes wears no sign (it would give him away), only the mark of
// what he carries.
//
// ge:summary Signs over players' heads and the carrier's mark drawn: who, where, the pictures
// ge:keywords signs player-signs carrier-mark flag-carrier overhead r_player_signs r_carrier_mark
// ge:keywords place_signs demo_signs listen_signs sign_frames note_calls ctf objective document
// ge:skill shooter render
// ge:test tests/shooters_edge_signs_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/hull.hpp"
#include "shooter/signs.hpp"
#include "shooters_edge/classic/sign_switches.hpp"

namespace ge::render {
struct SpriteFrame;  // render/sprites.hpp
}  // namespace ge::render

namespace shooters_edge::client {

namespace sh = ge::shooter;

struct DemoState;
struct DemoPrint;
struct Listen;
struct Placed;

// THE PICTURES, by number: the shared signs first (sh::SignPicture), then what is carried.
enum class SignArt : uint8_t { red_flag = uint8_t(sh::SignPicture::count), blue_flag, count };
inline constexpr size_t kSignArt = size_t(SignArt::count);
inline constexpr uint32_t kSignPx = 64;  // a picture's side
// Every picture, painted in code, its middle where it hangs.
std::vector<ge::render::SpriteFrame> sign_frames();

// What a game marks over its carrier.
struct CarrierMark {
  int effect = 0;  // the entity's effect bit
  int picture = 0;
  sh::SignShape shape{.radius = 9, .gap = 5};  // its size, and the air between it and his head
};
inline constexpr sh::SignShape kSignShape{.radius = 7, .gap = 4};

// One player as his game knows him.
struct SignedPlayer {
  int entity = 0;
  int effects = 0;
  float top = 32;  // the top of the box he is in now, over his origin
  bool ally = false, dead = false;
  bool unseen = false;  // drawn as his eyes alone
  sh::SignFacts facts;
  std::string name;  // the window's own server: what his chat lines begin with
};

// A picture to draw: its middle in map units, half its side.
struct SignDraw {
  int picture = 0;
  sh::Vec3f at;
  float radius = 0;
  float alpha = 1;
};

using ge::classic::SignSwitches;  // each game offers the settings it wants

// The pictures over `players` at `now_s` (the clock their facts are on), each over the figure
// `drawn` for him (a player with none is not in sight of the eye) and none over `own`.
void place_signs(std::span<const SignedPlayer> players, std::span<const Placed> drawn, int own,
                 double now_s, std::span<const CarrierMark> carriers, const SignSwitches& on,
                 std::vector<SignDraw>& out);

// Who is there in a joined game or a recording, and in the window's own.
void demo_signs(const DemoState& s, std::vector<SignedPlayer>& out);
void listen_signs(const Listen& l, std::vector<SignedPlayer>& out);

// A chat line in `prints` marks its speaker as calling out now (`DemoState::called_s`).
void note_calls(DemoState& s, std::span<const DemoPrint> prints);

// The same for the window's own server, whose lines carry no speaker but by his name: what was read
// so far and when each player last spoke, by slot.
struct HeardCalls {
  size_t seen = 0;
  std::array<double, 32> called{};
  bool begun = false;
};
void hear_calls(HeardCalls& h, std::span<const std::string> prints, std::span<const int> levels,
                double now_s, std::vector<SignedPlayer>& players);

}  // namespace shooters_edge::client
