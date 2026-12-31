// The shooters_edge window's command line: flags read wherever they stand, a `+` console line
// running to the next flag, an unknown flag refused with the line it followed named, -benchmark
// naming -timedemo, a negative number kept as a console word, the first command with no `+`, and
// the game picked by a setting, not a flag.
//
// ge:summary Tests: the window's command line, its flags anywhere and its refusals
// ge:keywords test command-line args parse unknown-flag plus-commands timedemo
// ge:skill shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/window/args.hpp"

namespace {

namespace cl = shooters_edge::client;

// The words as a command line (argv[0] the program) parsed into `a`.
bool parse_words(std::vector<std::string> words, cl::Args& a, std::string& why) {
  words.insert(words.begin(), "shooters_edge");
  std::vector<char*> argv;
  argv.reserve(words.size());
  for (std::string& w : words) argv.push_back(w.data());
  return cl::parse(static_cast<int>(argv.size()), argv.data(), a, why);
}

TEST(a_flag_after_a_console_line_is_read_as_a_flag) {
  cl::Args a;
  std::string why;
  CHECK(parse_words({"+vid_classic", "0", "-timedemo", "demo1", "+vid_fullscreen", "1"}, a, why));
  CHECK(a.timedemo == "demo1");
  CHECK((a.plus == std::vector<std::string>{"+vid_classic", "0", "+vid_fullscreen", "1"}));
}

TEST(an_unknown_flag_is_refused_with_the_console_line_it_followed) {
  cl::Args a;
  std::string why;
  CHECK(!parse_words({"+vid_classic", "0", "-frobnicate", "1"}, a, why));
  CHECK(why.find("unknown flag -frobnicate") != std::string::npos);
  CHECK(why.find("+vid_classic") != std::string::npos);
  CHECK(why.find("next:") == std::string::npos);  // a player reads it
  cl::Args b;
  CHECK(!parse_words({"--frobs=2"}, b, why));
  CHECK(why.find("unknown flag --frobs=2") != std::string::npos);
}

TEST(a_clip_is_read_off_the_demos_clock) {
  cl::Args a;
  std::string why;
  CHECK(parse_words({"-demovideo", "m.mvd", "c.gif", "--from=4:31", "--to=279", "--highlight=3",
                     "--gif-width=320"},
                    a, why));
  CHECK(a.from == 271 && a.to == 279 && a.highlight == 3 && a.gif_width == 320);
  cl::Args b;
  CHECK(!parse_words({"--from=soon"}, b, why));
  CHECK(why.find("--from=soon") != std::string::npos && why.find("m:ss") != std::string::npos);
}

TEST(pictures_of_demos_take_a_folder_a_format_and_a_size) {
  cl::Args a;
  std::string error;
  CHECK(parse_words(
      {"-demopictures", "demos", "--out=shots", "--format=png", "--size=640x480", "-again"}, a,
      error));
  CHECK(a.demopictures == "demos" && a.out == "shots" && a.format == "png" && a.again);
  CHECK(a.width == 640 && a.height == 480 && !cl::played_live(a));
}

TEST(benchmark_names_its_new_name) {
  cl::Args a;
  std::string why;
  CHECK(!parse_words({"+vid_classic", "1", "-benchmark", "demo1"}, a, why));
  CHECK(why.find("renamed: use -timedemo") != std::string::npos);
}

TEST(a_negative_number_is_a_console_word) {
  cl::Args a;
  std::string why;
  CHECK(parse_words({"+cl_gunx", "-1", "+cl_guny", "-0.5"}, a, why));
  CHECK((a.plus == std::vector<std::string>{"+cl_gunx", "-1", "+cl_guny", "-0.5"}));
  CHECK(!cl::flag_like("-1") && !cl::flag_like("-") && cl::flag_like("-x") &&
        cl::flag_like("--size=1x1"));
}

TEST(the_first_command_needs_no_plus) {
  cl::Args a;
  std::string why;
  CHECK(parse_words({"coopgame", "2", "expert", "-game", "id1", "+map", "e1m2"}, a, why));
  CHECK((a.plus == std::vector<std::string>{"coopgame", "2", "expert", "+map", "e1m2"}));
  CHECK(a.game == "id1" && a.game_set);
}

TEST(the_game_is_a_setting_and_a_mod_its_folder) {
  // The game and its install are settings (`fs_basegame`, `fs_basedir_<id>`) like any other: a
  // console line, read by client/content/installs.hpp. A mod's folder is still a flag.
  cl::Args a;
  std::string why;
  CHECK(parse_words({"+set", "fs_basegame", "q2", "-game", "ctf"}, a, why));
  CHECK((a.plus == std::vector<std::string>{"+set", "fs_basegame", "q2"}));
  CHECK(a.game == "ctf" && a.game_set);
  cl::Args e;
  CHECK(parse_words({"--game=rogue"}, e, why));
  CHECK(e.game == "rogue" && e.game_set);
  // A launcher's `+set fs_game <folder>` names the mod's folder too; the flag wins over it.
  cl::Args f;
  CHECK(parse_words({"+set", "fs_basegame", "q3", "+set", "fs_game", "osp", "+map", "q3dm6"}, f,
                    why));
  CHECK(f.game == "osp" && f.game_set);
  CHECK((f.plus == std::vector<std::string>{"+set", "fs_basegame", "q3", "+map", "q3dm6"}));
  cl::Args both;
  CHECK(parse_words({"-game", "cpma", "+set", "fs_game", "osp"}, both, why));
  CHECK(both.game == "cpma" && both.plus.empty());
  // The flags the settings replaced are gone: refused as any unknown flag.
  for (const char* gone : {"-classic", "-basedir"}) {
    cl::Args c;
    CHECK(!parse_words({gone, "q2"}, c, why));
    CHECK_MSG(why.find(std::string("unknown flag ") + gone) != std::string::npos, why);
  }
}

TEST(sizes_by_name_or_width_and_height) {
  cl::Args a;
  std::string why;
  CHECK(parse_words({"--size=1440p"}, a, why));
  CHECK(a.width == 2560 && a.height == 1440);
  CHECK(parse_words({"--resolution=800x600"}, a, why));
  CHECK(a.width == 800 && a.height == 600);
  int w = 0, h = 0;
  CHECK(!cl::size_named("8x8", w, h) && !cl::size_named("big", w, h));
  cl::Args b;
  CHECK(!parse_words({"--size=big"}, b, why));
  CHECK(why.find("--size=big") != std::string::npos);
}

}  // namespace

TEST(a_broadcast_is_named_by_its_node) {
  cl::Args a;
  std::string why;
  CHECK(parse_words({"-tv", "tv.example.org:28000"}, a, why));
  CHECK(a.tv == "tv.example.org:28000");
  cl::Args b;
  CHECK(parse_words({"--tv", "10.0.0.2"}, b, why));
  CHECK(b.tv == "10.0.0.2");
}

TEST(help_asks_for_the_usage_instead_of_being_refused) {
  for (const char* word : {"--help", "-help", "-h"}) {
    cl::Args a;
    std::string why;
    CHECK_MSG(parse_words({word}, a, why), why);
    CHECK(a.help);
  }
  cl::Args b;
  std::string why;
  CHECK(parse_words({"+set", "fs_basegame", "q2"}, b, why));
  CHECK(!b.help);
}
