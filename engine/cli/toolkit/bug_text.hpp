// A BUG REPORT'S TEXT: what an agent says went wrong, written as a public GitHub issue anyone may
// read and nothing in it can act. Pure text in, text out (bug.hpp asks, shows and sends).
//
// WHAT STAYS HOME (`mask`). The report is public, the player is not: home folders become `~`, and
// the player's names, servers' and people's addresses, e-mail addresses, links, passwords, keys and
// the names in an info line become a word in brackets. Masking is a net, not a proof: a name nobody
// told us stays, which is why the text is shown before it is sent and `hide` takes more words.
//
// WHAT A STRANGER WROTE IS ONLY READ. A line copied from a log, a server or a demo may hold
// anything. `plain` drops control and invisible characters and broken UTF-8; `inert` also takes the
// meaning from Markdown, mentions and issue numbers, so a text cannot leave its place in the
// report, call people or link other issues. A log goes in a code block longer than any run of
// backticks in it, and of a log only its own warnings and errors are kept (`log_problems`): chat
// and prints are not the program's.
//
// ge:summary A bug report as public text: private words masked, strangers' text inert, the issue
// ge:keywords bug-report issue mask redact privacy sanitize markdown mention escape fingerprint
// ge:keywords log_problems issue-link percent-encode
// ge:skill agent-interface
// ge:test tests/toolkit_bug_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::toolkit {

// What is the player's and must not be in a report.
struct Private {
  std::string home;                // the home folder, shown as `~`
  std::vector<std::string> names;  // account and player names; the shortest and commonest skipped
  std::vector<std::string> hide;   // words the caller names, whatever they are
};

// `text` without control characters, terminal colours, invisible characters and broken UTF-8.
std::string plain(std::string_view text);
// `text` with what is private masked, line by line.
std::string mask(std::string_view text, const Private& who);
// `text` as Markdown that shows it and does nothing else.
std::string inert(std::string_view text);
// At most `bytes` of it, cut between characters, "(cut)" said.
std::string cut(std::string text, size_t bytes);

// The warnings and errors of a log as the engine writes them, each once with how often it came, the
// last `most` of them.
std::string log_problems(std::string_view log, size_t most);

struct BugReport {
  std::string title, what, expected, steps;
  std::string game, map;  // "" not said
  std::string log;        // log_problems' lines
  std::string version;    // the program, its engine, the system
  std::string program;    // "secli"
};

// The issue's title and its body; `report` masked already. The body ends with the fingerprint.
std::string bug_title(const BugReport& report);
std::string bug_body(const BugReport& report);
// The same report told again has the same one: its title's and its story's words, no more.
std::string bug_fingerprint(const BugReport& report);

// How much of `report`'s title is in an issue, 0 to 1: its own title, or its title and text.
double likeness(std::string_view title, std::string_view issue_title, std::string_view issue_body);

// A link that opens GitHub's new-issue page filled in, for a player whose agent cannot send: the
// log, then the ends of long texts, are left out until it fits in what GitHub takes. `whole`: all
// of it fitted.
std::string bug_link(std::string_view repo, BugReport report, bool& whole);
std::string percent_encode(std::string_view text);

}  // namespace ge::toolkit
