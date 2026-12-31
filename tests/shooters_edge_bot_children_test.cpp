// The window's bots as sebot child processes (games/shooters_edge/client/listen/bot_children.hpp):
// the arguments a child is given, lines that are not the window's (another word, a server that
// seats its own bots), sebot missing said in a player's words, and a stand-in program started by
// addbot (a count of them at once), ended by removebot (one or all) and stopped with the
// window.
//
// ge:summary Tests the window's bots: sebot's arguments, its absence, addbot, removebot and stop
// ge:keywords test addbot removebot sebot child-process stand-in bot_children
// ge:skill bots testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "check.hpp"
#include "server/process.hpp"
#include "shooters_edge/client/listen/bot_children.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;

namespace {

bool has(const std::vector<std::string>& argv, const std::string& arg) {
  for (const std::string& a : argv)
    if (a == arg) return true;
  return false;
}

#ifndef _WIN32
std::string text_of(const fs::path& file) {
  std::ifstream in(file);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
#endif

}  // namespace

TEST(a_child_joins_the_windows_server_as_one_bot_tied_to_the_window) {
  cl::BotChildren b;
  b.program = "/opt/se/sebot";
  b.basedir = "/games/install";
  b.started = 2;
  const std::vector<std::string> argv =
      cl::bot_child_args(b, {"10.0.0.5:27500", "q1", ""}, "expert", "red", 4242);
  CHECK(argv.size() >= 3 && argv[0] == "/opt/se/sebot" && argv[1] == "connect" &&
        argv[2] == "10.0.0.5:27500");
  CHECK(has(argv, "--game=q1") && has(argv, "--count=1") && has(argv, "--skills=expert"));
  CHECK(has(argv, "--team=red") && has(argv, "--parent=4242") && has(argv, "--seed=3"));
  CHECK(has(argv, "--basedir=/games/install"));
  b.basedir.clear();
  for (const std::string& a : cl::bot_child_args(b, {"h:1", "q2", ""}, "average", "bots", 1))
    CHECK_MSG(a.rfind("--basedir", 0) != 0, a);
}

TEST(other_words_and_a_server_with_its_own_bots_are_not_the_windows) {
  cl::BotChildren b;
  b.program = "/nowhere/sebot";
  std::string said;
  CHECK(!cl::bot_children_word(b, {"127.0.0.1:27500", "q1", ""}, "say hello", said));
  CHECK(!cl::bot_children_word(b, {"127.0.0.1:27500", "q1", ""}, "addbots", said));
  CHECK(!cl::bot_children_word(b, {"", "q3", ""}, "addbot sarge 4", said));
  CHECK(!cl::bot_children_word(b, {"", "q1", ""}, "removebot", said));
}

TEST(addbot_without_sebot_says_so_and_removebot_with_none_says_so) {
  cl::BotChildren b;
  b.program = (fs::temp_directory_path() / "ge_se_no_sebot" / "sebot").string();
  std::string said;
  CHECK(cl::bot_children_word(b, {"127.0.0.1:27500", "q1", ""}, "addbot", said));
  CHECK_MSG(said.find("not installed") != std::string::npos, said);
  CHECK(b.pids.empty() && b.started == 0);
  CHECK(cl::bot_children_word(b, {"127.0.0.1:27500", "q1", ""}, "removebot", said));
  CHECK_MSG(said == "There are no bots of yours to remove.", said);
  CHECK(!cl::bot_children_stop(b));
}

#ifndef _WIN32
TEST(addbot_starts_a_child_removebot_ends_the_newest_and_stop_ends_the_rest) {
  const fs::path root = fs::temp_directory_path() / "ge_se_bot_children";
  ge::test::clear_dir(root);
  fs::create_directories(root);
  const fs::path program = root / "sebot";
  std::ofstream(program) << "#!/bin/sh\necho \"joining $*\"\nexec sleep 600\n";
  fs::permissions(program, fs::perms::owner_all);
  cl::BotChildren b;
  b.program = program.string();
  b.logs = root.string();
  const cl::BotPlace place{"127.0.0.1:27500", "q2", ""};
  std::string said;
  CHECK(cl::bot_children_word(b, place, "addbot expert red", said));
  CHECK_MSG(said == "A bot (expert) is joining the game.", said);
  CHECK(cl::bot_children_word(b, place, "addbot", said));
  CHECK_MSG(said == "A bot (average) is joining the game.", said);
  CHECK(b.pids.size() == 2 && b.started == 2);
  const long first = b.pids[0], second = b.pids[1];
  CHECK(ge::server::process_alive(first) && ge::server::process_alive(second));
  // The first says its line before anything ends it: a system may take a quarter of a second to
  // start a script it has never run (macOS does). Read at the end, once it is stopped.
  const fs::path log = root / "sebot-0.log";
  for (int i = 0; i < 500 && text_of(log).find('\n') == std::string::npos; i++)
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

  CHECK(cl::bot_children_word(b, place, "removebot", said));
  CHECK_MSG(said.empty(), said);
  CHECK(b.pids.size() == 1 && b.pids[0] == first);
  CHECK(!ge::server::process_alive(second));

  CHECK(cl::bot_children_word(b, place, "addbot 3 novice", said));
  CHECK_MSG(said == "3 bots (novice) are joining the game.", said);
  CHECK(b.pids.size() == 4 && b.started == 5);
  CHECK(cl::bot_children_word(b, place, "removebot all", said));
  CHECK(b.pids.empty());

  CHECK(cl::bot_children_word(b, place, "addbot", said));
  const long first_again = b.pids[0];
  CHECK(cl::bot_children_stop(b));
  CHECK(b.pids.empty() && !ge::server::process_alive(first_again));
  CHECK(!ge::server::process_alive(first));
  const std::string text = text_of(log);
  CHECK_MSG(text.find("connect 127.0.0.1:27500 --game=q2") != std::string::npos, text);
  CHECK_MSG(text.find("--skills=expert --team=red") != std::string::npos, text);
  ge::test::clear_dir(root);
}
#endif
