// A ROCKET ARENA'S ROUNDS (bot/brain/arena.hpp): the line, the countdown and the fight read off
// the server's lines as the original arena and the modern servers' arena mode send them; a bot in
// line presses nothing, one in the countdown never fires; a server with no arena changes nothing.
// In a round the fighter wants nothing on the floor and looks for its foe inside the arena.
//
// ge:summary Tests: a rocket arena's line, countdown and fight read off the server's lines, and
// ge:summary the command held to them, and the fighter that hunts inside the arena in a round
// ge:keywords test arena rocket-arena rounds countdown fight line arena_round explore
// ge:skill bots testing
#include <string>

#include "bot/brain/arena.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/knowledge.hpp"
#include "check.hpp"

namespace br = sebot::brain;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

sh::MoveCmd pressing() {
  sh::MoveCmd c;
  c.forward = 320;
  c.side = -200;
  c.up = 0;
  c.buttons = sh::kButtonAttack | sh::kButtonJump;
  c.angles = {10, 90, 0};
  return c;
}

}  // namespace

TEST(no_arena_leaves_the_command_alone) {
  br::ArenaWatch w;
  br::arena_print(w, "Mallo was gibbed by Ragna's rocket\n");
  br::arena_centre(w, "Welcome!\n");
  CHECK(!w.arena);
  sh::MoveCmd c = pressing();
  br::arena_command(w, c);
  CHECK(c.buttons == static_cast<uint8_t>(sh::kButtonAttack | sh::kButtonJump));
  CHECK(c.forward == 320);
}

TEST(the_line_waits_unarmed_and_still) {
  br::ArenaWatch w;
  br::arena_print(w, "Ragna");
  br::arena_print(w, " is next in line\n");
  CHECK(w.arena);
  CHECK(w.phase == br::ArenaPhase::line);
  sh::MoveCmd c = pressing();
  br::arena_command(w, c);
  CHECK(c.buttons == 0);
  CHECK(c.forward == 0);
  CHECK(c.side == 0);
  CHECK(c.angles.y == 90.0f);  // still watching
}

TEST(the_countdown_moves_but_holds_fire_until_fight) {
  br::ArenaWatch w;
  br::arena_centre(w, "murk\n\n10");  // the original's line to the winner
  CHECK(w.phase == br::ArenaPhase::countdown);
  CHECK(w.count == 10);
  br::arena_centre(w, "Challenge the winner: Mallo\n\n3");  // the modern servers' line
  CHECK(w.count == 3);
  sh::MoveCmd c = pressing();
  br::arena_command(w, c);
  CHECK(c.buttons == sh::kButtonJump);
  CHECK(c.forward == 320);
  // Coloured (high-bit) letters read as plain.
  std::string fight = "FIGHT!";
  for (char& ch : fight) ch = static_cast<char>(static_cast<unsigned char>(ch) | 128);
  br::arena_centre(w, fight);
  CHECK(w.phase == br::ArenaPhase::fight);
  c = pressing();
  br::arena_command(w, c);
  CHECK(c.buttons == static_cast<uint8_t>(sh::kButtonAttack | sh::kButtonJump));
}

TEST(a_rounds_end_holds_until_the_next) {
  br::ArenaWatch w;
  br::arena_centre(w, "Ragna\n\n1");
  br::arena_centre(w, "FIGHT!");
  br::arena_print(w, " has failed\n");
  CHECK(w.phase == br::ArenaPhase::line);
  br::arena_centre(w, "nox\n\n10");  // the winner stays: told of the next challenger
  CHECK(w.phase == br::ArenaPhase::countdown);
}

TEST(a_number_on_its_own_line_under_the_names_counts_down) {
  br::ArenaWatch w;
  br::arena_print(w, "Mallo's Team vs. Ragna's Team");
  br::arena_centre(w, "Mallo's Team vs. Ragna's Team\n5");
  CHECK(w.phase == br::ArenaPhase::countdown);
  CHECK(w.count == 5);
  br::arena_centre(w, "FIGHT!");
  CHECK(w.phase == br::ArenaPhase::fight);
  br::arena_print(w, "Ragna's Team has won the match!");
  CHECK(w.phase == br::ArenaPhase::line);
  br::arena_centre(w, "FIGHT!");
  br::arena_print(w, "Ragna had 66 health and 34 armor left");
  CHECK(w.phase == br::ArenaPhase::line);
  br::arena_centre(w, "FIGHT!");
  br::arena_centre(w, "Ragna's Team has won the round!");  // Rocket Arena 2's, centred
  CHECK(w.phase == br::ArenaPhase::line);
}

TEST(a_name_ending_in_a_number_is_no_countdown) {
  br::ArenaWatch w;
  br::arena_centre(w, "player2");
  br::arena_centre(w, "Mallo 200:100       Ragna 150: 80");
  CHECK(!w.arena);
  CHECK(w.phase == br::ArenaPhase::none);
}

TEST(a_round_wants_no_item_and_searches_only_its_own_arena) {
  sb::Fighter f;
  sb::ItemSpot mega;
  mega.known = true;
  f.items.push_back(mega);
  CHECK(sb::item_in_mind(f, 0));
  f.arena_round = true;
  CHECK(!sb::item_in_mind(f, 0));  // everyone starts a round with everything: nothing to fetch
  // The arena's room (nodes 400 and 600 units off) and another arena far away: a round walks
  // the room it stands in, never toward the other arena.
  sb::NavGraph g;
  for (const float x : {0.0f, 400.0f, 600.0f, 6000.0f, 7000.0f}) {
    sb::NavNode n;
    n.origin = {x, 0, 0};
    g.nodes.push_back(n);
  }
  f.bot.pilot.pilot.g = &g;
  for (int k = 0; k < 20; k++) {
    f.explore_node = -1;
    const int32_t n = sb::explore_node(f, {0, 0, 0});
    CHECK(n == 1 || n == 2);
  }
}
