// THE `bug` GROUP: a bug an agent meets in a game or the engine, told to the people who can fix it,
// as an issue at github.com/barotaliga/ge (docs/gamecli.md § Reporting a bug):
//
//   bug find <words>     the open issues about it
//   bug report <title>   the report as it would stand there; with --yes=<code> it is sent
//
// WHO SENDS. The player, through GitHub's own `gh` signed in as them: this program holds no key
// and asks for none. Without `gh` the answer is a link that opens GitHub's page filled in.
//
// SHOWN BEFORE SENT. `bug report` sends nothing: it prints the whole public text and a code made
// of that text. Only the same report with `--yes=<that code>` goes out, so nobody can send a
// text that was not shown, and a log that grew since is shown again.
//
// NOT TWICE. An open issue that sounds the same is offered first (`--add-to=<n>` adds the report to
// it, `--new` says it is another bug); the same report is never sent a second time, and at most
// `kMostADay` go out in a day, whatever a program in a loop asks. What was sent is kept in one
// folder for every program of ours on the machine (`reports_folder`).
//
// ge:summary The bug group: a bug reported as a GitHub issue, shown first, never sent twice
// ge:keywords toolkit bug bug-report issue github gh report duplicate rate-limit confirm code
// ge:keywords bug_rows github-ask secli
// ge:skill agent-interface
// ge:test tests/toolkit_bug_test.cpp
#pragma once

#include <span>
#include <string>

#include "cli/toolkit/call.hpp"

namespace ge::toolkit {

inline constexpr const char* kBugRepo = "barotaliga/ge";
inline constexpr int kMostADay = 5;

std::span<const Row> bug_rows();

// The folder what was sent is kept in: the system's for a program's state, `ge/bug-reports`.
std::string reports_folder();

// GitHub asked through `gh api`, the one way out (github.cpp): `method` on `path`, `body` JSON or
// "". `scratch`: a folder for what goes in and comes out, taken away after.
GithubAnswer ask_gh(const std::string& scratch, const std::string& method, const std::string& path,
                    const std::string& body);

}  // namespace ge::toolkit
