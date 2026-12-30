// THE WINDOW'S LAST WORDS: the line an uncaught exception ends the window with, written to stderr
// and kept in `crash.txt` in the game's settings folder (with the time), because a window started
// from a desktop has no terminal to read it in.
//
// ge:summary An uncaught exception's line on stderr and in crash.txt in the settings folder
// ge:keywords crash crash-txt uncaught-exception say_crash exception-text settings-folder
// ge:keywords guarded_main program-exit background-threads
// ge:skill platform shooter
#pragma once

#include <string>

namespace shooters_edge::client {

// `what` ("an uncaught exception: <its text>") said as the window's last line and kept.
void say_crash(const std::string& what);

// `run(argc, argv)` with whatever it throws caught and said (say_crash); 1 then. The program's own
// background threads end before it returns, whatever way the run did: a static such a thread was
// the first to use is gone before one made earlier could wait for the thread.
int guarded_main(int argc, char** argv, int (*run)(int, char**));

}  // namespace shooters_edge::client
