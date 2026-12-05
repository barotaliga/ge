// Quake III Arena's script files read as tokens (q3/server/q3_script_reader.hpp): every kind of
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
#include "shooters_edge/q3/server/q3_bot_character.hpp"
#include "shooters_edge/q3/server/q3_script_reader.hpp"

namespace {

namespace sv = shooters_edge::server;
using Kind = sv::Q3ScriptKind;

// A reader over a few files held in memory.
sv::Q3ScriptReader reader(std::map<std::string, std::string> files) {
  return sv::Q3ScriptReader([files = std::move(files)](const std::string& path, std::string& text) {
    const auto f = files.find(path);
    if (f == files.end()) return false;
    text = f->second;
    return true;
  });
}

// Every token of `main` (from `files`), written back one a line as kind:text.
std::string tokens(std::map<std::string, std::string> files, std::string* fault = nullptr) {
  sv::Q3ScriptReader r = reader(std::move(files));
  CHECK(r.start("main"));
  std::string out;
  static constexpr const char* kKinds[] = {"name", "number", "text", "letter", "mark"};
  for (sv::Q3ScriptToken t; r.next(t);)
    out += std::string(kKinds[static_cast<int>(t.kind)]) + ":" + t.text + "\n";
  if (fault != nullptr) *fault = r.fault();
  CHECK_MSG(fault != nullptr || r.fault().empty(), r.fault());
  return out;
}

}  // namespace

TEST(every_kind_of_token_reads_with_its_value) {
  sv::Q3ScriptReader r = reader({{"main", "name_1 12 0.25 010 0x1F 0b101 7L \"a\\tb\\65\" 'c' >>= ."}});
  CHECK(r.start("main"));
  sv::Q3ScriptToken t;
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
  sv::Q3ScriptReader r = reader({{"main", "a // one\n/* two\nthree */ b \"x\" \"y\"\n\"z\";"}});
  CHECK(r.start("main"));
  sv::Q3ScriptToken t;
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
  const std::string got = tokens({{"main", "a\n#include \"inc/b.h\"\nc B"},
                                  {"inc/b.h", "#define B done\nb\n"}});
  CHECK_MSG(got == "name:a\nname:b\nname:c\nname:done\n", got);
  std::string fault;
  tokens({{"main", "#include \"gone.h\"\n"}}, &fault);
  CHECK_MSG(fault.find("main, line 1") != std::string::npos &&
                fault.find("gone.h") != std::string::npos,
            fault);
}

TEST(branches_taken_and_left) {
  const std::string got = tokens({{"main",
                                   "#define A\n"
                                   "#ifdef A\nyes1\n#else\nno1\n#endif\n"
                                   "#ifndef A\nno2\n#else\nyes2\n#endif\n"
                                   "#if 0\nno3\n#elif 2 > 1\nyes3\n#elif 1\nno4\n#else\nno5\n#endif\n"
                                   "#ifdef B\n#ifdef A\nno6\n#endif\n#define C\n#endif\n"
                                   "#ifdef C\nno7\n#endif\n"}});
  CHECK_MSG(got == "name:yes1\nname:yes2\nname:yes3\n", got);
}

TEST(dollar_sums_work_out_into_numbers) {
  sv::Q3ScriptReader r = reader({{"main",
                                  "#define MZ(value) (value) < 0 ? 0 : (value)\n"
                                  "#define FS 2\n"
                                  "#define BR 30\n"
                                  "$evalfloat(MZ(FS*10-BR)) $evalfloat(MZ(FS*10+BR)) "
                                  "$evalint(1|4) $evalint(3-10) $evalfloat(1/3)"}});
  CHECK(r.start("main"));
  sv::Q3ScriptToken t;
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
  sv::Q3ScriptReader r = reader({{"main", "skill 1 {"}});
  CHECK(r.start("main") && r.expect("skill"));
  CHECK(!r.expect("{") && r.fault().find("expected {") != std::string::npos);
}

TEST(a_define_from_the_game_before_reading) {
  sv::Q3ScriptReader r = reader({{"main", "#ifdef TEAM\nX\n#endif\nY"}});
  CHECK(r.define("TEAM 1"));
  CHECK(r.define("Y 2"));
  CHECK(r.start("main"));
  sv::Q3ScriptToken t;
  CHECK(r.next(t) && t.text == "X");
  CHECK(r.next(t) && t.whole == 2);
}

TEST(a_bot_character_is_read_at_a_skill_filled_from_the_default_and_blended) {
  const std::map<std::string, std::string> files{
      {"bots/default_c.c",
       "#define AIM 2\n"
       "skill 1 { 0 \"default\" AIM 0.1 3 7 }\n"
       "skill 4 { 0 \"default\" AIM 0.4 3 8 }\n"
       "skill 5 { 0 \"default\" AIM 0.5 3 9 }\n"},
      {"bots/sarge_c.c",
       "skill 1 { 0 \"Sarge\" 2 0.25 }\n"
       "skill 4 { 0 \"Sarge\" 2 0.75 }\n"
       "skill 5 { 0 \"Sarge\" 2 1.0 }\n"},
      {"bots/odd_c.c", "skill 3 { 0 \"Odd\" }\n"}};
  sv::Q3BotCharacters c = sv::q3_bot_characters([files](const std::string& p, std::string& t) {
    const auto f = files.find(p);
    if (f == files.end()) return false;
    t = f->second;
    return true;
  });
  const int32_t one = sv::q3_bot_load_character(c, "bots/sarge_c.c", 1);
  CHECK(one != 0);
  CHECK(sv::q3_bot_trait_text(c, one, 0) == "Sarge");
  CHECK(sv::q3_bot_trait_fraction(c, one, 2) == 0.25f);
  // Left out of Sarge's block: the default's of the same skill.
  CHECK(sv::q3_bot_trait_whole(c, one, 3) == 7);
  // The same file and skill again: the same slot.
  CHECK(sv::q3_bot_load_character(c, "bots/sarge_c.c", 1) == one);
  // Between 1 and 4: fractions blended, whole numbers from the lower block.
  const int32_t two = sv::q3_bot_load_character(c, "bots/sarge_c.c", 2.5f);
  CHECK(two != 0 && two != one);
  CHECK_MSG(sv::q3_bot_trait_fraction(c, two, 2) == 0.5f,
            std::to_string(sv::q3_bot_trait_fraction(c, two, 2)));
  CHECK(sv::q3_bot_trait_whole(c, two, 3) == 7);
  CHECK(sv::q3_bot_trait_fraction(c, two, 2, 0.0f, 0.3f) == 0.3f);
  // A skill past 5 is 5.
  CHECK(sv::q3_bot_trait_fraction(c, sv::q3_bot_load_character(c, "bots/sarge_c.c", 9), 2) == 1.0f);
  // A file with no block of the skill: the default character's block.
  const int32_t odd = sv::q3_bot_load_character(c, "bots/odd_c.c", 1);
  CHECK(odd != 0 && sv::q3_bot_trait_text(c, odd, 0) == "default");
  // Asked as the wrong kind, or a trait never set: nothing, and a note says so.
  const size_t notes = c.notes.size();
  CHECK(sv::q3_bot_trait_whole(c, one, 0) == 0 && sv::q3_bot_trait_text(c, one, 2).empty());
  CHECK(sv::q3_bot_trait_fraction(c, one, 40) == 0.0f && c.notes.size() == notes + 3);
  // Freeing keeps the character unless characters are read again each time.
  sv::q3_bot_free_character(c, one);
  CHECK(sv::q3_bot_character(c, one) != nullptr);
  c.read_again = true;
  sv::q3_bot_free_character(c, one);
  CHECK(c.slots[static_cast<size_t>(one)] == std::nullopt);
}
