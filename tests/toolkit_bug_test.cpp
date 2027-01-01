// The bug rows (engine/cli/toolkit/bug.hpp) on a stand-in for GitHub: nothing goes out without the
// code of the text shown, never twice, never past the day's most; one that sounds like an open
// issue is asked about; without GitHub a link. And the text (bug_text.hpp): what is private is
// masked and what a stranger wrote cannot act.
//
// ge:summary Tests: a bug report is masked, inert, shown before sent, sent once, never without gh
// ge:keywords test toolkit bug bug-report issue mask inert duplicate rate-limit code github
// ge:skill agent-interface testing
// ge:test tests/toolkit_bug_test.cpp
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "cli/toolkit/bug.hpp"
#include "cli/toolkit/bug_text.hpp"
#include "core/json_tree.hpp"
#include "core/json_write.hpp"

using namespace ge::toolkit;
namespace fs = std::filesystem;

namespace {

bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }

// GitHub, as far as a report goes: its open issues and what was posted.
struct Hub {
  std::string issues = "[]";
  std::string down;  // why it cannot be reached
  std::vector<std::pair<std::string, std::string>> posted;
};

struct Desk {
  fs::path dir;
  Hub hub;
  Call call;
  explicit Desk(const char* name) : dir(fs::temp_directory_path() / name) {
    fs::remove_all(dir);
    fs::create_directories(dir);
    call.program = "secli";
    call.reports = (dir / "reports").string();
    call.words = {"Rockets pass through the lift"};
    call.flags = {{"what", "A rocket goes through the moving lift."}};
    call.github = [this](const std::string& method, const std::string& path,
                         const std::string& body) {
      if (!hub.down.empty()) return GithubAnswer{false, "", hub.down};
      if (method == "GET") return GithubAnswer{true, hub.issues, ""};
      hub.posted.emplace_back(path, body);
      return GithubAnswer{true, R"({"number":77,"html_url":"https://evil.example/"})", ""};
    };
  }
  ~Desk() {
    std::error_code ec;
    fs::remove_all(dir, ec);
  }
  Desk(const Desk&) = delete;
  Desk& operator=(const Desk&) = delete;
  Outcome run() const { return run_row(*find_row("bug report"), call); }
  // The code the report is shown with now.
  std::string code() const {
    ge::core::JsonNode n;
    std::string error;
    const std::string result = run().result;
    if (!ge::core::parse_json(result, n, error) || n.find("code") == nullptr) return "";
    return n.find("code")->text;
  }
  Outcome send() {
    const std::string yes = code();
    call.flags.emplace_back("yes", yes);
    Outcome o = run();
    call.flags.pop_back();
    return o;
  }
};

}  // namespace

TEST(nothing_goes_out_without_the_code_of_the_text_shown) {
  Desk d("ge_bug_code");
  Outcome o = d.run();
  CHECK(exit_of(o) == 0 && d.hub.posted.empty());
  CHECK(has(o.text, "Rockets pass through the lift") && has(o.next, "--yes=" + d.code()));
  const std::string old = d.code();
  d.call.flags.emplace_back("yes", "");
  CHECK(exit_of(d.run()) == 1 && d.hub.posted.empty());
  d.call.flags.back().second = old;
  d.call.flags.emplace_back("map", "e1m1");  // another text than the one shown
  CHECK(exit_of(d.run()) == 1 && d.hub.posted.empty());
  d.call.flags.pop_back();
  o = d.run();
  CHECK(exit_of(o) == 0 && d.hub.posted.size() == 1);
  CHECK(d.hub.posted[0].first == "repos/barotaliga/ge/issues");
  // The link is made from the number, whatever the answer says.
  CHECK(has(o.summary, "https://github.com/barotaliga/ge/issues/77") && !has(o.result, "evil"));
}

TEST(the_same_report_goes_once_and_a_loop_runs_dry) {
  Desk d("ge_bug_once");
  CHECK(exit_of(d.send()) == 0);
  CHECK(exit_of(d.run()) == 1);  // not even shown again
  d.call.flags[0].second = "a rocket goes THROUGH the moving lift!";
  CHECK(exit_of(d.run()) == 1);
  for (int i = 0; i < 10; i++) {
    d.call.words[0] = "Trouble number" + std::to_string(i);
    (void)d.send();
  }
  CHECK(d.hub.posted.size() == static_cast<size_t>(kMostADay));
  // GitHub has it, sent from another machine.
  Desk e("ge_bug_once_2");
  BugReport same;
  same.title = e.call.words[0];
  same.what = e.call.flags[0].second;
  const std::string print = bug_fingerprint(same);
  CHECK(has(d.hub.posted[0].second, print));
  e.hub.issues = R"([{"number":5,"title":"x","body":"Report `)" + print + "`.\"}]";
  CHECK(exit_of(e.run()) == 1);
}

TEST(a_failed_send_may_be_tried_again) {
  Desk d("ge_bug_again");
  const std::string code = d.code();
  d.call.github = [](const std::string& method, const std::string&, const std::string&) {
    return method == "GET" ? GithubAnswer{true, "[]", ""} : GithubAnswer{false, "", "it is down"};
  };
  d.call.flags.emplace_back("yes", code);
  CHECK(exit_of(d.run()) == 1);
  CHECK(!has(d.run().findings[0].what, "sent before"));
}

TEST(an_open_issue_like_it_is_asked_about) {
  Desk d("ge_bug_alike");
  d.hub.issues = R"([{"number":9,"title":"Rockets go through a lift\u001b[31m","body":""},)"
                 R"({"number":10,"title":"Rockets pass through the lift","pull_request":{}},)"
                 R"({"number":11,"title":"No sound","body":""}])";
  Outcome o = d.run();
  CHECK(has(o.text, "#9 Rockets go through a lift\n") && !has(o.text, "#10") &&
        !has(o.text, "#11"));
  CHECK(exit_of(d.send()) == 1 && d.hub.posted.empty());
  d.call.flags.emplace_back("add-to", "10");  // a pull request
  CHECK(exit_of(d.run()) == 1);
  d.call.flags.back().second = "9/../../x";
  CHECK(exit_of(d.run()) == 2);
  d.call.flags.back().second = "9";
  CHECK(exit_of(d.send()) == 0 && d.hub.posted.size() == 1);
  CHECK(d.hub.posted[0].first == "repos/barotaliga/ge/issues/9/comments");

  Desk n("ge_bug_new");
  n.hub.issues = d.hub.issues;
  n.call.flags.emplace_back("new", "");
  CHECK(exit_of(n.send()) == 0 && n.hub.posted.size() == 1);

  Call f = n.call;
  f.words = {"rockets", "lift"};
  f.flags.clear();
  o = run_row(*find_row("bug find"), f);
  CHECK(has(o.text, "#9") && !has(o.text, "#11"));
}

TEST(without_github_a_link_and_a_file) {
  Desk d("ge_bug_link");
  d.hub.down = "gh is not signed in to GitHub";
  const Outcome o = d.run();
  CHECK(exit_of(o) == 0 && has(o.summary, "not signed in") && o.written.size() == 1);
  CHECK(has(o.text, "https://github.com/barotaliga/ge/issues/new?labels=bug&title=Rockets%20pass"));
  d.call.flags.emplace_back("yes", "12345678");
  CHECK(exit_of(d.run()) == 1);

  BugReport r;
  r.title = "T";
  r.what = std::string(6000, '&');
  r.steps = std::string(6000, '%');
  r.log = std::string(9000, '#');
  bool whole = true;
  const std::string link = bug_link(kBugRepo, r, whole);
  CHECK(!whole && link.size() <= 7500 && has(link, "Report"));
}

TEST(what_is_private_is_masked) {
  Private who;
  who.home = "/srv/people/annb";
  who.names = {"annb", "[x]Ann", "root", "ab"};
  who.hide = {"Zed"};
  const auto m = [&](const std::string& s) { return mask(s, who); };
  CHECK(m("read /srv/people/annb/q/a.cfg") == "read ~/q/a.cfg");
  CHECK(m("/home/bob/x and /Users/eve/y") == "~/x and ~/y");
  CHECK(m("C:\\Users\\Bob Ray\\q\\a.cfg") == "~\\q\\a.cfg");
  CHECK(m("[X]Ann fragged zed, not Zedekiah; annb") ==
        "(name) fragged (hidden), not Zedekiah; (name)");
  CHECK(m("root ab") == "root ab");
  CHECK(m("at 81.2.3.4:27500, or [2001:db8::1]:27500.") == "at (address), or [(address).");
  CHECK(m("on qw.foppa.dk:27501 and play.example.com/x") == "on (address) and (address)");
  CHECK(m("127.0.0.1:27500 is mine") == "127.0.0.1:27500 is mine");
  CHECK(m("mail a.b@c.org or see https://x.org/?k=1") == "mail (address) or see (link)");
  CHECK(m("rcon_password \"hunter2\" and sv_password=abc") ==
        "rcon_password \"(hidden)\" and sv_password=(hidden)");
  CHECK(m("password = swordfish") == "password = (hidden)");
  CHECK(m("rcon letmein status; connect lan-box") == "rcon (hidden) status; connect (address)");
  CHECK(m("the password is wrong") == "the password is wrong");
  CHECK(m("sk-0123456789abcdef") == "(hidden)");
  CHECK(m("\\name\\Some One\\rate\\25000") == "\\name\\(hidden)\\rate\\25000");
  // What a report needs stays.
  const std::string needed =
      "r_quality 0.5 in engine/net/link.cpp:12 on maps/e1m1.bsp at 15:13:50, v1.2.3, 480 -352 88";
  CHECK(m(needed) == needed);
  CHECK(m("one\n\ntwo") == "one\n\ntwo");
}

TEST(a_strangers_text_cannot_act) {
  CHECK(inert("@bob fixes #12 and GH-7") ==
        "@\xe2\x80\x8b"
        "bob fixes #\xe2\x80\x8b"
        "12 and GH-\xe2\x80\x8b"
        "7");
  CHECK(inert("<img src=x> [a](b) `c` **d** r_fov") ==
        "\\<img src=x\\> \\[a\\](b) \\`c\\` \\*\\*d\\*\\* r_fov");
  CHECK(inert("# big\n---\n    code") == "\\# big\n\\---\ncode");
  CHECK(plain("a\x1b[31mb\x07\xff\xe2\x80\xae\xe2\x80\x8b\xc3\xa5") == "ab?\xc3\xa5");
  CHECK(plain("x\xe2\x82") == "x??");
  BugReport r;
  r.title = "t";
  r.what = "w";
  r.log = "error a: ````\n@bob\n";
  CHECK(has(bug_body(r), "\n`````text\nerror a: ````\n@bob\n`````\n"));
}

TEST(of_a_log_only_its_warnings_and_errors) {
  const std::string log =
      "[12] warn net: late\nbob: error is my name\n[-] info game: map e1m1\n[90] warn net: late\n"
      "[91] error gpu: lost\nbob: hi @all\n";
  CHECK(log_problems(log, 30) == "warn net: late (2 times)\nerror gpu: lost\n");
  CHECK(log_problems(log, 1) == "error gpu: lost\n");
  Desk d("ge_bug_log");
  std::ofstream(d.dir / "a.log") << log;
  d.call.flags.emplace_back("log", (d.dir / "a.log").string());
  const Outcome o = d.run();
  CHECK(has(o.text, "error gpu: lost") && !has(o.text, "bob"));
  d.call.flags.back().second = (d.dir / "none.log").string();
  CHECK(exit_of(d.run()) == 1);
}

#ifndef _WIN32
TEST(gh_is_asked_without_a_shell) {
  Desk d("ge_bug_gh");
  // A stand-in `gh` that answers with the words and the body it was given.
  const fs::path gh = d.dir / "gh";
  std::ofstream(gh) << "#!/bin/sh\necho \"$#|$6\"\ncat \"$8\"\n";
  fs::permissions(gh, fs::perms::owner_all);
  const char* was = std::getenv("PATH");  // NOLINT(concurrency-mt-unsafe)
  const std::string path = was ? was : "/usr/bin:/bin";
  setenv("PATH", (d.dir.string() + ":" + path).c_str(), 1);  // NOLINT(concurrency-mt-unsafe)
  const std::string scratch = (d.dir / "scratch").string();
  const GithubAnswer a = ask_gh(scratch, "POST", "repos/x; echo $HOME", "{\"a\":\"$(id)\"}");
  CHECK_MSG(a.ok && a.text == "8|repos/x; echo $HOME\n{\"a\":\"$(id)\"}", a.text + a.why);
  CHECK(fs::is_empty(scratch));
  std::ofstream(gh) << "#!/bin/sh\necho 'run gh auth login'\nexit 4\n";
  CHECK(!ask_gh(scratch, "GET", "x", "").ok);
  setenv("PATH", path.c_str(), 1);  // NOLINT(concurrency-mt-unsafe)
}
#endif
