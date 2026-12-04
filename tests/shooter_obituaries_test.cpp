// THE OBITUARY BOOK: a key read into its kind, weapon and marks; a line read back into who died
// and who killed; the longest fixed text first; red letters; names that split a line two ways.
//
// ge:summary Tests: death lines read back into frags by a book of templates
// ge:keywords test obituary obituaries obituary_book read kill-feed names gib quad teamkill
// ge:skill shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/obituaries.hpp"

namespace sh = ge::shooter;

namespace {

sh::ObituaryBook book() {
  sh::ObituaryBook b;
  CHECK(b.add("obit_rl", "%1 rides %2's rocket%n"));
  CHECK(b.add("obit_rl_gib", "%1 was gibbed by %2's rocket%n"));
  CHECK(b.add("obit_other", "%1 was gibbed by %2%n"));
  CHECK(b.add("obit_rl_quad_3", "%2 rips %1 a new one%n"));
  CHECK(b.add("obit_ng_2", "%1 was nailed by %2%n"));
  CHECK(b.add("tk_1", "%2 checks %4 glasses%n"));
  CHECK(b.add("self_gl", "%1 tries to put the pin back in%n"));
  CHECK(b.add("world_fall_2", "%1 fell to %3 death%n"));
  CHECK(b.add("self_electrocute", "%1 electrocutes himself.%n "));
  return b;
}

}  // namespace

TEST(a_key_says_the_kind_the_weapon_and_the_marks) {
  const sh::ObituaryBook b = book();
  const auto o = b.read("anna was gibbed by bo's rocket\n");
  CHECK(o.has_value());
  if (!o) return;
  CHECK(o->kind == sh::FragKind::frag && o->weapon == "rl" && o->gib && !o->quad);
  CHECK(o->victim == "anna" && o->killer == "bo");
  const auto q = b.read("bo rips anna a new one");
  CHECK(q.has_value() && q->quad && q->weapon == "rl" && q->killer == "bo" && q->victim == "anna");
  const auto n = b.read("anna was nailed by bo\n");
  CHECK(n.has_value() && n->weapon == "ng" && !n->gib);
}

TEST(a_key_of_no_kind_or_a_template_with_no_name_is_refused) {
  sh::ObituaryBook b;
  CHECK(!b.add("clock_tie", "%1 was here"));
  CHECK(!b.add("obit_rl", "nobody at all%n"));
  CHECK(b.size() == 0);
}

TEST(the_longest_fixed_text_is_tried_first) {
  const sh::ObituaryBook b = book();
  // "was gibbed by X's rocket" also fits "was gibbed by %2" with the killer "bo's rocket".
  const auto o = b.read("anna was gibbed by bo's rocket");
  CHECK(o.has_value() && o->weapon == "rl" && o->killer == "bo");
  const auto p = b.read("anna was gibbed by bo");
  CHECK(p.has_value() && p->weapon == "other" && p->killer == "bo");
}

TEST(deaths_with_no_killer_and_kills_with_no_victim) {
  const sh::ObituaryBook b = book();
  const auto s = b.read("anna tries to put the pin back in\n");
  CHECK(s.has_value() && s->kind == sh::FragKind::self && s->weapon == "gl");
  if (!s) return;
  CHECK(s->victim == "anna" && s->killer.empty());
  const auto w = b.read("anna fell to her death\n");
  CHECK(w.has_value() && w->kind == sh::FragKind::world && w->weapon == "fall");
  const auto t = b.read("bo checks his glasses\n");
  CHECK(t.has_value() && t->kind == sh::FragKind::teamkill && t->weapon.empty());
  if (!t) return;
  CHECK(t->killer == "bo" && t->victim.empty());
  // A template's stray blank after its newline is not asked of the line.
  CHECK(b.read("anna electrocutes himself.\n").has_value());
}

TEST(red_letters_match_and_names_keep_their_bytes) {
  const sh::ObituaryBook b = book();
  std::string line = "anna rides bo's rocket\n";
  for (size_t i = 5; i < 10; ++i) line[i] = static_cast<char>(line[i] | 0x80);  // "rides" in red
  std::string name = "anna";
  name[0] = static_cast<char>(name[0] | 0x80);
  line.replace(0, 4, name);
  const auto o = b.read(line);
  CHECK(o.has_value() && o->victim == name && o->killer == "bo");
}

TEST(known_names_settle_a_line_that_splits_two_ways) {
  sh::ObituaryBook b;
  CHECK(b.add("obit_ng", "%1 was nailed by %2%n"));
  const std::string line = "x was nailed by y was nailed by z";
  const auto first = b.read(line);
  CHECK(first.has_value() && first->victim == "x");
  const std::vector<std::string> names{"x was nailed by y", "z"};
  const auto sure = b.read(line, names);
  CHECK(sure.has_value() && sure->victim == "x was nailed by y" && sure->killer == "z");
}

TEST(a_line_that_is_no_death_reads_as_none) {
  const sh::ObituaryBook b = book();
  CHECK(!b.read("anna picked up the rocket launcher\n").has_value());
  CHECK(!b.read("").has_value());
  CHECK(!b.read(" rides 's rocket").has_value());
}
