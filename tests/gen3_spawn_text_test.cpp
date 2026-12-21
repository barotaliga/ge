// A map's entity text read (kits/gen3/spawn_text.hpp): tokens (quotes, comments, cut length),
// blocks and their damage, keys by name (the first match, case ignored or kept), the field table
// (the last value of a repeated key), a kept value's escapes, the drop keys by game type, and the
// class table.
//
// ge:summary Tests: the kit's entity text: tokens, blocks, keys, fields, drop keys, classes
// ge:keywords test gen3 spawn spawn-vars spawn_token read_spawn_block spawn_dropped
// ge:keywords apply_spawn_fields find_spawn_class
// ge:skill gen3 testing
#include <string>

#include "check.hpp"
#include "gen3/spawn_text.hpp"

namespace g3 = ge::gen3;

namespace {

const std::string kLook = "; read kits/gen3/spawn_text.cpp (skill: gen3)";

struct Ent {
  std::string name;
  int count = 0;
};
struct Game {
  int spawned = 0;
};

}  // namespace

TEST(tokens_skip_comments_and_blocks_read_their_pairs) {
  g3::SpawnCursor c{
      "// a map\n{ \"classname\" \"worldspawn\" /* note */ message \"hi\\nthere\" }\n"
      "{ \"classname\" \"light\" }"};
  g3::SpawnVars vars;
  std::string fault;
  CHECK(g3::read_spawn_block(c, vars, fault) == g3::SpawnBlock::read);
  CHECK_MSG(vars.size() == 2 && vars[0].second == "worldspawn" && vars[1].first == "message",
            "pairs read past comments, a bare token a key" + kLook);
  CHECK(g3::spawn_value(vars[1].second) == "hi\nthere");
  CHECK(g3::read_spawn_block(c, vars, fault) == g3::SpawnBlock::read && vars.size() == 1);
  CHECK(g3::read_spawn_block(c, vars, fault) == g3::SpawnBlock::ended);
}

TEST(a_damaged_block_says_how) {
  g3::SpawnVars vars;
  std::string fault;
  g3::SpawnCursor open{"\"classname\" \"x\""};
  CHECK(g3::read_spawn_block(open, vars, fault) == g3::SpawnBlock::damaged &&
        fault.find("should open with {") != std::string::npos);
  g3::SpawnCursor cut{"{ \"key\" }"};
  CHECK_MSG(g3::read_spawn_block(cut, vars, fault) == g3::SpawnBlock::damaged &&
                fault.find("has no value") != std::string::npos,
            "a key with no value is damage" + kLook);
  g3::SpawnLimits two;
  two.keys = 2;
  g3::SpawnCursor many{"{ a 1 b 2 c 3 }"};
  CHECK(g3::read_spawn_block(many, vars, fault, two) == g3::SpawnBlock::damaged);
}

TEST(keys_by_name_take_the_first_and_fields_the_last) {
  const g3::SpawnVars vars{{"Count", "3"}, {"count", "5"}, {"speed", "2.5"}};
  int32_t n = 0;
  CHECK_MSG(g3::spawn_int(vars, "count", "0", n) && n == 3,
            "a name helper takes the first match, case ignored" + kLook);
  CHECK(g3::spawn_int(vars, "count", "0", n, g3::KeyCase::kept) && n == 5);
  float f = 0;
  CHECK(!g3::spawn_float(vars, "wait", "1.5", f) && f == 1.5f);
  using Field = g3::SpawnField<Ent, Game>;
  const Field fields[] = {
      {"count", [](Game&, Ent& e, std::string_view v) { e.count = std::stoi(std::string(v)); }}};
  Game g;
  Ent e;
  g3::apply_spawn_fields(std::span<const Field>(fields), vars, g, e);
  CHECK_MSG(e.count == 5, "the field table keeps a repeated key's last value" + kLook);
}

TEST(drop_keys_follow_the_game_type) {
  const g3::SpawnVars free_only{{"notfree", "1"}};
  const g3::SpawnVars single_only{{"notsingle", "1"}};
  const g3::SpawnVars team_only{{"notteam", "1"}};
  g3::SpawnDrops d;
  CHECK(g3::spawn_dropped(free_only, 0, d) && !g3::spawn_dropped(free_only, 3, d));
  CHECK(g3::spawn_dropped(team_only, 4, d) && !g3::spawn_dropped(team_only, 0, d));
  CHECK(g3::spawn_dropped(single_only, 2, d) && !g3::spawn_dropped(single_only, 0, d));
  CHECK_MSG(!g3::spawn_dropped(free_only, 2, d), "single player reads notsingle alone" + kLook);
  d.single_reads_free = true;
  CHECK(g3::spawn_dropped(free_only, 2, d));
  const std::string_view own[] = {"notmine"};
  d.always = own;
  CHECK(g3::spawn_dropped({{"notmine", "1"}}, 0, d));
}

TEST(a_class_is_found_by_its_name_case_kept) {
  using Class = g3::SpawnClass<Game, Ent>;
  const Class classes[] = {{"func_door", [](Game& g, Ent&) { ++g.spawned; }}};
  Game g;
  Ent e;
  const Class* c = g3::find_spawn_class(std::span<const Class>(classes), "func_door");
  CHECK(c != nullptr);
  c->spawn(g, e);
  CHECK(g.spawned == 1);
  CHECK(g3::find_spawn_class(std::span<const Class>(classes), "FUNC_DOOR") == nullptr);
}
