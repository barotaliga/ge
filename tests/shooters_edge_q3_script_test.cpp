// Quake III Arena's script files read as tokens (gen3/script_reader.hpp): every kind of
// token with its value; texts that follow one another joined; defines with and without
// parameters, quoted and joined; an include read where it stands; branches taken and left; the
// `$` sums with a branch inside them and a minus mark before a negative one; faults named with the
// file and line.
//
// ge:summary Tests Quake III Arena's script reader: tokens, defines, includes, branches, $ sums
// ge:keywords q3 script-reader test botfiles preprocessor evalfloat evalint define include
// ge:skill bots shooter testing
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/script_reader.hpp"
#include "shooters_edge/games/q3/server/q3_bot_character.hpp"
#include "shooters_edge/games/q3/server/q3_bot_chat.hpp"
#include "shooters_edge/games/q3/server/q3_bot_weapons.hpp"
#include "shooters_edge/games/q3/server/q3_bot_weights.hpp"

namespace {

namespace sv = shooters_edge::server;
using Kind = ge::gen3::ScriptKind;

// A reader over a few files held in memory.
ge::gen3::ScriptReader reader(std::map<std::string, std::string> files) {
  return ge::gen3::ScriptReader(
      [files = std::move(files)](const std::string& path, std::string& text) {
        const auto f = files.find(path);
        if (f == files.end()) return false;
        text = f->second;
        return true;
      });
}

// Every token of `main` (from `files`), written back one a line as kind:text.
std::string tokens(std::map<std::string, std::string> files, std::string* fault = nullptr) {
  ge::gen3::ScriptReader r = reader(std::move(files));
  CHECK(r.start("main"));
  std::string out;
  static constexpr const char* kKinds[] = {"name", "number", "text", "letter", "mark"};
  for (ge::gen3::ScriptToken t; r.next(t);)
    out += std::string(kKinds[static_cast<int>(t.kind)]) + ":" + t.text + "\n";
  if (fault != nullptr) *fault = r.fault();
  CHECK_MSG(fault != nullptr || r.fault().empty(), r.fault());
  return out;
}

}  // namespace

TEST(every_kind_of_token_reads_with_its_value) {
  ge::gen3::ScriptReader r =
      reader({{"main", "name_1 12 0.25 010 0x1F 0b101 7L \"a\\tb\\65\" 'c' >>= ."}});
  CHECK(r.start("main"));
  ge::gen3::ScriptToken t;
  CHECK(r.next(t) && t.kind == Kind::name && t.text == "name_1");
  CHECK(r.next(t) && t.kind == Kind::number && t.whole == 12 && !t.fraction);
  CHECK(r.next(t) && t.fraction && t.value == 0.25 && t.whole == 0);
  CHECK(r.next(t) && t.whole == 8);  // octal
  CHECK(r.next(t) && t.whole == 31);
  CHECK(r.next(t) && t.whole == 5);
  CHECK(r.next(t) && t.whole == 7 && t.text == "7");
  CHECK(r.next(t) && t.kind == Kind::text && t.text == "a\tbA");
  CHECK(r.next(t) && t.kind == Kind::letter && t.text == "c");
  CHECK(r.next(t) && t.kind == Kind::mark && t.text == ">>=");
  CHECK(r.next(t) && t.kind == Kind::mark && t.text == ".");
  CHECK(!r.next(t) && r.fault().empty());
}

TEST(comments_lines_and_joined_texts) {
  ge::gen3::ScriptReader r = reader({{"main", "a // one\n/* two\nthree */ b \"x\" \"y\"\n\"z\";"}});
  CHECK(r.start("main"));
  ge::gen3::ScriptToken t;
  CHECK(r.next(t) && t.text == "a" && t.line == 1);
  CHECK(r.next(t) && t.text == "b" && t.line == 3 && t.lines_before == 2 && t.spaced);
  CHECK(r.next(t) && t.kind == Kind::text && t.text == "xyz");
  CHECK(r.next(t) && t.text == ";");
}

TEST(defines_with_and_without_parameters) {
  const std::string got = tokens({{"main",
                                   "#define ONE 1\n"
                                   "#define PAIR(a, b) { a , b }\n"
                                   "#define NAME(x) #x\n"
                                   "#define JOIN(a, b) a ## b\n"
                                   "#define LONG 1 \\\n 2\n"
                                   "PAIR(ONE, (2 + 3)) NAME(hi there) JOIN(top, 9) LONG\n"
                                   "#undef ONE\nONE"}});
  CHECK_MSG(got ==
                "mark:{\nnumber:1\nmark:,\nmark:(\nnumber:2\nmark:+\nnumber:3\nmark:)\n"
                "mark:}\ntext:hithere\nname:top9\nnumber:1\nnumber:2\nname:ONE\n",
            got);
}

TEST(an_include_is_read_where_it_stands) {
  const std::string got =
      tokens({{"main", "a\n#include \"inc/b.h\"\nc B"}, {"inc/b.h", "#define B done\nb\n"}});
  CHECK_MSG(got == "name:a\nname:b\nname:c\nname:done\n", got);
  std::string fault;
  tokens({{"main", "#include \"gone.h\"\n"}}, &fault);
  CHECK_MSG(
      fault.find("main, line 1") != std::string::npos && fault.find("gone.h") != std::string::npos,
      fault);
}

TEST(branches_taken_and_left) {
  const std::string got =
      tokens({{"main",
               "#define A\n"
               "#ifdef A\nyes1\n#else\nno1\n#endif\n"
               "#ifndef A\nno2\n#else\nyes2\n#endif\n"
               "#if 0\nno3\n#elif 2 > 1\nyes3\n#elif 1\nno4\n#else\nno5\n#endif\n"
               "#ifdef B\n#ifdef A\nno6\n#endif\n#define C\n#endif\n"
               "#ifdef C\nno7\n#endif\n"}});
  CHECK_MSG(got == "name:yes1\nname:yes2\nname:yes3\n", got);
}

TEST(dollar_sums_work_out_into_numbers) {
  ge::gen3::ScriptReader r = reader({{"main",
                                      "#define MZ(value) (value) < 0 ? 0 : (value)\n"
                                      "#define FS 2\n"
                                      "#define BR 30\n"
                                      "$evalfloat(MZ(FS*10-BR)) $evalfloat(MZ(FS*10+BR)) "
                                      "$evalint(1|4) $evalint(3-10) $evalfloat(1/3)"}});
  CHECK(r.start("main"));
  ge::gen3::ScriptToken t;
  CHECK(r.next(t) && t.kind == Kind::number && t.value == 0.0 && t.fraction);
  CHECK(r.next(t) && t.value == 50.0 && t.text == "50.00");
  CHECK(r.next(t) && t.whole == 5 && !t.fraction);
  // A negative sum comes as a minus mark and the number.
  CHECK(r.signed_number(t) && t.whole == -7);
  CHECK(r.next(t) && t.text == "0.33" && t.value == 1.0 / 3.0);
  CHECK(!r.next(t) && r.fault().empty());
}

TEST(faults_name_the_file_and_line) {
  std::string fault;
  tokens({{"main", "a\n\"open"}}, &fault);
  CHECK_MSG(fault.find("main, line 2") != std::string::npos, fault);
  tokens({{"main", "$evalint(NOPE)"}}, &fault);
  CHECK_MSG(fault.find("NOPE") != std::string::npos, fault);
  tokens({{"main", "#endif"}}, &fault);
  CHECK_MSG(fault.find("#endif") != std::string::npos, fault);
  tokens({{"main", "$evalfloat(3 % 2)"}}, &fault);
  CHECK_MSG(fault.find("fractions") != std::string::npos, fault);
  ge::gen3::ScriptReader r = reader({{"main", "skill 1 {"}});
  CHECK(r.start("main") && r.expect("skill"));
  CHECK(!r.expect("{") && r.fault().find("expected {") != std::string::npos);
}

TEST(a_define_from_the_game_before_reading) {
  ge::gen3::ScriptReader r = reader({{"main", "#ifdef TEAM\nX\n#endif\nY"}});
  CHECK(r.define("TEAM 1"));
  CHECK(r.define("Y 2"));
  CHECK(r.start("main"));
  ge::gen3::ScriptToken t;
  CHECK(r.next(t) && t.text == "X");
  CHECK(r.next(t) && t.whole == 2);
}

TEST(a_bot_character_is_read_at_a_skill_filled_from_the_default_and_blended) {
  const std::map<std::string, std::string> files{{"bots/default_c.c",
                                                  "#define AIM 2\n"
                                                  "skill 1 { 0 \"default\" AIM 0.1 3 7 }\n"
                                                  "skill 4 { 0 \"default\" AIM 0.4 3 8 }\n"
                                                  "skill 5 { 0 \"default\" AIM 0.5 3 9 }\n"},
                                                 {"bots/sarge_c.c",
                                                  "skill 1 { 0 \"Sarge\" 2 0.25 }\n"
                                                  "skill 4 { 0 \"Sarge\" 2 0.75 }\n"
                                                  "skill 5 { 0 \"Sarge\" 2 1.0 }\n"},
                                                 {"bots/odd_c.c", "skill 3 { 0 \"Odd\" }\n"}};
  sv::Q3BotCharacters c = ge::gen3::bot_characters([files](const std::string& p, std::string& t) {
    const auto f = files.find(p);
    if (f == files.end()) return false;
    t = f->second;
    return true;
  });
  const int32_t one = ge::gen3::bot_load_character(c, "bots/sarge_c.c", 1);
  CHECK(one != 0);
  CHECK(ge::gen3::bot_trait_text(c, one, 0) == "Sarge");
  CHECK(ge::gen3::bot_trait_fraction(c, one, 2) == 0.25f);
  // Left out of Sarge's block: the default's of the same skill.
  CHECK(ge::gen3::bot_trait_whole(c, one, 3) == 7);
  // The same file and skill again: the same slot.
  CHECK(ge::gen3::bot_load_character(c, "bots/sarge_c.c", 1) == one);
  // Between 1 and 4: fractions blended, whole numbers from the lower block.
  const int32_t two = ge::gen3::bot_load_character(c, "bots/sarge_c.c", 2.5f);
  CHECK(two != 0 && two != one);
  CHECK_MSG(ge::gen3::bot_trait_fraction(c, two, 2) == 0.5f,
            std::to_string(ge::gen3::bot_trait_fraction(c, two, 2)));
  CHECK(ge::gen3::bot_trait_whole(c, two, 3) == 7);
  CHECK(ge::gen3::bot_trait_fraction(c, two, 2, 0.0f, 0.3f) == 0.3f);
  // A skill past 5 is 5.
  CHECK(ge::gen3::bot_trait_fraction(c, ge::gen3::bot_load_character(c, "bots/sarge_c.c", 9), 2) ==
        1.0f);
  // A file with no block of the skill: the default character's block.
  const int32_t odd = ge::gen3::bot_load_character(c, "bots/odd_c.c", 1);
  CHECK(odd != 0 && ge::gen3::bot_trait_text(c, odd, 0) == "default");
  // Asked as the wrong kind, or a trait never set: nothing, and a note says so.
  const size_t notes = c.notes.size();
  CHECK(ge::gen3::bot_trait_whole(c, one, 0) == 0 && ge::gen3::bot_trait_text(c, one, 2).empty());
  CHECK(ge::gen3::bot_trait_fraction(c, one, 40) == 0.0f && c.notes.size() == notes + 3);
  // Freeing keeps the character unless characters are read again each time.
  ge::gen3::bot_free_character(c, one);
  CHECK(ge::gen3::bot_character(c, one) != nullptr);
  c.read_again = true;
  ge::gen3::bot_free_character(c, one);
  CHECK(c.slots[static_cast<size_t>(one)] == std::nullopt);
}

TEST(fuzzy_weights_weigh_by_what_the_bot_holds) {
  const std::map<std::string, std::string> files{
      {"w.c",
       "#define SLOT_ROCKETS 3\n"
       "weight \"Rocket Launcher\" {\n"
       "  switch(SLOT_ROCKETS) {\n"
       "    case 1: return 0;\n"
       "    case 10: { switch(5) { case 50: return balance(20, 10, 30); default: return 40; } }\n"
       "    default: return balance(80, 60, 100);\n"
       "  }\n"
       "}\n"
       "weight \"armor\" switch(2) { case 100: return -5; }\n"
       "weight \"flag\" return 7;\n"}};
  sv::Q3BotWeightBook book;
  book.open = [files](const std::string& p, std::string& t) {
    const auto f = files.find(p);
    if (f == files.end()) return false;
    t = f->second;
    return true;
  };
  const auto w = ge::gen3::bot_read_weights(book, "w.c");
  CHECK(w != nullptr);
  const int32_t rl = ge::gen3::bot_weight_index(*w, "Rocket Launcher");
  const int32_t armor = ge::gen3::bot_weight_index(*w, "armor");
  CHECK(rl == 0 && armor == 1 && ge::gen3::bot_weight_index(*w, "none") == -1);
  std::vector<int32_t> inv(8, 0);
  // No rockets: the first case.
  CHECK(ge::gen3::bot_weight(*w, rl, inv) == 0.0f);
  // A few rockets: the inner switch on slot 5.
  inv[3] = 4;
  CHECK(ge::gen3::bot_weight(*w, rl, inv) == 20.0f);
  inv[5] = 60;
  CHECK(ge::gen3::bot_weight(*w, rl, inv) == 40.0f);
  // Plenty: the default's balance, decided.
  inv[3] = 50;
  CHECK(ge::gen3::bot_weight(*w, rl, inv) == 80.0f);
  // Undecided draws within the balance's range.
  ge::core::Rng rng = ge::core::make_rng(7);
  for (int i = 0; i < 20; ++i) {
    const float v = ge::gen3::bot_weight_undecided(*w, rl, inv, rng);
    CHECK_MSG(v >= 60.0f && v <= 100.0f, std::to_string(v));
  }
  // A negative value is read as its size, and a switch without a default weighs 0 past its cases.
  CHECK(ge::gen3::bot_weight(*w, armor, inv) == 5.0f);
  inv[2] = 200;
  CHECK(ge::gen3::bot_weight(*w, armor, inv) == 0.0f);
  CHECK(ge::gen3::bot_weight(*w, 2, inv) == 7.0f);
  bool negative = false, defaultless = false;
  for (const std::string& n : book.notes) {
    negative = negative || n.find("negative") != std::string::npos;
    defaultless = defaultless || n.find("without a default") != std::string::npos;
  }
  CHECK(negative && defaultless);
  // Kept: the same file hands out the same weights.
  CHECK(ge::gen3::bot_read_weights(book, "w.c") == w);
  // Scaled to the middle of the range, and bred.
  sv::Q3BotWeights copy = *w;
  ge::gen3::bot_weights_scale(copy, "Rocket Launcher", 0.5f);
  CHECK(ge::gen3::bot_weight(copy, rl, inv) == 80.0f);
  sv::Q3BotWeights out = *w;
  CHECK(ge::gen3::bot_weights_interbreed(*w, copy, out));
  // A fault names the file and line.
  sv::Q3BotWeightBook bad;
  bad.open = [](const std::string&, std::string& t) {
    t = "weight \"x\" switch(1) { case 2: return 1; default: return 2; default: return 3; }";
    return true;
  };
  CHECK(ge::gen3::bot_read_weights(bad, "bad.c") == nullptr);
  CHECK(!bad.notes.empty() && bad.notes.back().find("two defaults") != std::string::npos);
}

TEST(the_weapon_list_reads_and_the_heaviest_weapon_for_what_is_held_is_chosen) {
  const std::map<std::string, std::string> files{
      {"weapons.c",
       "weaponinfo { name \"Rail\" number 2 projectile \"slug\" numprojectiles 1\n"
       "  offset {0, 0, -8} recoil {} reload 1.5 }\n"
       "weaponinfo { name \"Rocket\" number 3 projectile \"rocket\" speed 900 }\n"
       "projectileinfo { name \"slug\" damage 100 }\n"
       "projectileinfo { name \"rocket\" damage 100 radius 120 gravity 0 push -5 }\n"},
      {"w.c",
       "weight \"Rail\" switch(1) { case 1: return 0; default: return 60; }\n"
       "weight \"Rocket\" switch(2) { case 1: return 0; default: return 50; }\n"},
      {"nofire.c", "weaponinfo { name \"Odd\" number 1 projectile \"none\" }\n"},
      {"far.c", "weaponinfo { name \"Odd\" number 40 projectile \"none\" }\n"}};
  const ge::gen3::ScriptOpen open = [files](const std::string& p, std::string& t) {
    const auto f = files.find(p);
    if (f == files.end()) return false;
    t = f->second;
    return true;
  };
  std::vector<std::string> notes;
  sv::Q3BotWeaponList list;
  CHECK(ge::gen3::bot_read_weapons(open, "weapons.c", list, notes));
  CHECK(list.weapons.size() == 32 && ge::gen3::bot_weapon(list, 1) != nullptr &&
        !ge::gen3::bot_weapon(list, 1)->valid && ge::gen3::bot_weapon(list, 0) == nullptr);
  const sv::Q3BotWeapon& rail = *ge::gen3::bot_weapon(list, 2);
  CHECK(rail.fired.damage == 100 && rail.offset.z == -8.0f && rail.reload == 1.5f);
  CHECK(ge::gen3::bot_weapon(list, 3)->fired.push == -5.0f);
  // A weapon firing what no record names, a number out of range: refused, saying why.
  sv::Q3BotWeaponList bad;
  CHECK(!ge::gen3::bot_read_weapons(open, "nofire.c", bad, notes));
  CHECK_MSG(notes.back().find("none") != std::string::npos, notes.back());
  CHECK(!ge::gen3::bot_read_weapons(open, "far.c", bad, notes));
  CHECK_MSG(notes.back().find("40") != std::string::npos, notes.back());
  sv::Q3BotWeightBook book;
  book.open = open;
  sv::Q3BotWeaponState ws;
  CHECK(ge::gen3::bot_weapon_weights(ws, book, list, "w.c"));
  std::vector<int32_t> inv(4, 0);
  CHECK(ge::gen3::bot_best_weapon(ws, list, inv) == 0);
  inv[2] = 1;
  CHECK(ge::gen3::bot_best_weapon(ws, list, inv) == 3);
  inv[1] = 1;
  CHECK(ge::gen3::bot_best_weapon(ws, list, inv) == 2);
}

TEST(a_bot_chats_from_its_files_answers_by_keys_and_matches_lines) {
  const std::map<std::string, std::string> files{
      {"syn.c",
       "#define CTX_ITEM 1\n#define CTX_REPLY 2\n"
       "CTX_ITEM { [(\"Rocket Launcher\", 1), (\"rl\", 0)] }\n"
       "CTX_REPLY { [(\"you\", 1), (\"u\", 0)] }\n"},
      {"rnd.c", "ENEMY = { \"punk\"; } GREET = { \"hi \", ENEMY; }\n"},
      {"match.c",
       "1 { 0, \" entered the game\" = (5, 0); \"go to \", 1, \" now\"|\"\" = (6, 2); }\n"},
      {"rchat.c",
       "[\"weird\", !\"not\"] = 5 { \"Weird? \", 0, \"!\"; }\n"
       "[name, \"suck\"] = 7 { \"Not as much as \", 0, \".\"; }\n"
       "[(\"where is \", 1)] = 6 { \"Find \", 1, \" yourself.\"; }\n"
       "[&female, \"hello\"] = 9 { \"Hello sister.\"; }\n"},
      {"bots/sarge_t.c",
       "chat \"other\" { type \"x\" { \"never\"; } }\n"
       "chat \"sarge\" { type \"game_enter\" { GREET, \", \", 0, \"~!\"; }\n"
       "  type \"item\" { \"get the rl\"; } }\n"},
      {"bad_t.c", "chat \"sarge\" { type \"x\" { \"a\", 2.5; } }\n"}};
  const ge::gen3::ScriptOpen open = [files](const std::string& p, std::string& t) {
    const auto f = files.find(p);
    if (f == files.end()) return false;
    t = f->second;
    return true;
  };
  sv::Q3BotChatBook book;
  book.open = open;
  CHECK_MSG(ge::gen3::bot_setup_chat(book), book.notes.empty() ? "" : book.notes.back());
  CHECK(book.synonyms.size() == 2 && book.randoms.size() == 2 && book.templates.size() == 2 &&
        book.replies.size() == 4);
  sv::Q3BotChatState bot;
  bot.name = "Sarge";
  bot.gender = sv::kQ3ChatMale;
  CHECK(ge::gen3::bot_load_chat(book, bot, "bots/sarge_t.c", "sarge"));
  CHECK(ge::gen3::bot_initial_chat_count(bot, "GAME_ENTER") == 1 &&
        ge::gen3::bot_initial_chat_count(bot, "x") == 0);
  auto rng = ge::core::make_rng(1);
  const std::string_view vars[] = {"Visor"};
  // Random lines inside random lines, a variable, a tilde left out as the line goes out.
  ge::gen3::bot_initial_chat(book, bot, "game_enter", 0, vars, 1, rng);
  CHECK_MSG(ge::gen3::bot_enter_chat(bot, 3, sv::kQ3SayTeam) == "say_team hi punk, Visor!",
            bot.said);
  CHECK(ge::gen3::bot_enter_chat(bot, 3, sv::kQ3SayAll).empty());
  // The message's context swaps each synonym list's words for one drawn by weight: the weightless
  // short form never wins.
  ge::gen3::bot_initial_chat(book, bot, "item", 1, {}, 1, rng);
  CHECK_MSG(ge::gen3::bot_take_chat(bot) == "get the Rocket Launcher", bot.said);
  // A second bot with the same file and name shares the kept chat; a bad line refuses a file.
  sv::Q3BotChatState other;
  CHECK(ge::gen3::bot_load_chat(book, other, "bots/sarge_t.c", "sarge") && other.chat == bot.chat);
  CHECK(!ge::gen3::bot_load_chat(book, other, "bad_t.c", "sarge") && !other.chat);
  CHECK(!ge::gen3::bot_load_chat(book, other, "bots/sarge_t.c", "nobody"));
  // Replies: the highest priority whose keys hold; an absent key that is there rules one out.
  CHECK(ge::gen3::bot_reply_chat(book, bot, "you are weird", 0, 0, vars, 2, rng));
  CHECK_MSG(ge::gen3::bot_take_chat(bot) == "Weird? Visor!", bot.said);
  CHECK(!ge::gen3::bot_reply_chat(book, bot, "you are not weird", 0, 0, vars, 2, rng));
  CHECK(ge::gen3::bot_reply_chat(book, bot, "sarge you suck", 0, 0, vars, 2, rng));
  CHECK(ge::gen3::bot_take_chat(bot) == "Not as much as Visor.");
  CHECK(!ge::gen3::bot_reply_chat(book, bot, "hello", 0, 0, vars, 2, rng));
  bot.gender = sv::kQ3ChatFemale;
  CHECK(ge::gen3::bot_reply_chat(book, bot, "hello", 0, 0, vars, 2, rng));
  // A template key's variable, its synonyms put back in the variable's context.
  CHECK(ge::gen3::bot_reply_chat(book, bot, "where is u", 0, 2, vars, 2, rng));
  const std::string found = ge::gen3::bot_take_chat(bot);
  CHECK_MSG(found == "Find you yourself.", found);
  // Matching a console line: a variable runs up to the next text, or to the end.
  sv::Q3ChatMatch m;
  CHECK(ge::gen3::bot_find_match(book, "Sarge entered the game\n", 1, m) && m.type == 5);
  CHECK(ge::gen3::bot_match_variable(m, 0) == "Sarge");
  CHECK(ge::gen3::bot_find_match(book, "go to the quad", 1, m) && m.subtype == 2);
  CHECK(ge::gen3::bot_match_variable(m, 1) == "the quad");
  CHECK(!ge::gen3::bot_find_match(book, "Sarge entered the game", 2, m));
  std::string text = "  a!!  rl, \tthe end  ";
  ge::gen3::bot_unify_spaces(text);
  CHECK_MSG(text == "a rl, the end", text);
  ge::gen3::bot_replace_synonyms(book, text, 1);
  CHECK_MSG(text == "a Rocket Launcher, the end", text);
  CHECK(ge::gen3::bot_text_contains("Rocket", "CK", false) == 2 &&
        ge::gen3::bot_text_contains("Rocket", "CK", true) == -1);
  // The console: handles count up, lines held for all bots together up to the book's limit.
  book.most_console = 2;
  ge::gen3::bot_queue_console(book, bot, 1, "one", 1);
  ge::gen3::bot_queue_console(book, other, 1, "two", 1);
  ge::gen3::bot_queue_console(book, bot, 1, "three", 1);
  CHECK(bot.console.size() == 1 && book.console_held == 2 && bot.console.front().handle == 1);
  ge::gen3::bot_remove_console(book, bot, 1);
  ge::gen3::bot_clear_console(book, other);
  CHECK(book.console_held == 0 && bot.console.empty());
}
