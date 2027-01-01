// The `bug` group's rows (bug.hpp): the report put together, the issues looked through, the text
// shown with its code, and sent when the code comes back.
//
// ge:summary bug find and bug report: shown with a code, looked up, sent once through gh
// ge:keywords bug-report issue duplicate rate-limit ledger sent code add-to engine-version commit
// ge:skill agent-interface
// ge:test tests/toolkit_bug_test.cpp
#include "cli/toolkit/bug.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "cli/toolkit/bug_text.hpp"
#include "core/json_tree.hpp"
#include "core/json_write.hpp"
#include "mod/sha256.hpp"
#include "server/process.hpp"

namespace ge::toolkit {

namespace fs = std::filesystem;
using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;

namespace {

constexpr size_t kTextMost = 6000;            // bytes of one part of a report
constexpr size_t kLogMost = size_t{4} << 20;  // bytes of a log's end that are read
constexpr size_t kLogLines = 30;              // of its warnings and errors, how many are kept
constexpr double kAlike = 0.5;                // as much of the title in an issue: the same bug?
constexpr int kPages = 5;                     // of a hundred issues and pull requests each

constexpr Flag kReportFlags[] = {
    {"what", "<text>", "what happened, in whole sentences (needed)"},
    {"expected", "<text>", "what should have happened"},
    {"steps", "<text>", "how to see it again, one step a line"},
    {"game", "<name>", "the game it is in"},
    {"map", "<name>", "the map it was seen on"},
    {"log", "<file>", "a log of the run: its warnings and errors go in, nothing else of it"},
    {"hide", "<a,b>", "more words to mask: names of players and servers in what you wrote"},
    {"add-to", "<n>", "add the report to this open issue, which is about the same bug"},
    {"new", "", "it is another bug than the issues named as like it"},
    {"yes", "<code>", "send it: the code the report was shown with, once its user said yes"}};
constexpr Flag kFindFlags[] = {{"most", "<n>", "how many to list (default 10)"}};

struct Issue {
  long long number = 0;
  std::string title, body, url;
  double like = 0;
};

Finding wrong(std::string what, std::string next, std::string where = "") {
  return {Severity::error, std::move(what), std::move(where), std::move(next)};
}

std::string env(const char* name) {
  const char* v = std::getenv(name);  // NOLINT(concurrency-mt-unsafe)
  return v != nullptr ? v : "";
}

std::string home_folder() {
  const std::string home = env("HOME");
  return home.empty() ? env("USERPROFILE") : home;
}

fs::path path_of(const std::string& s) { return {std::u8string(s.begin(), s.end())}; }

std::string read_end(const fs::path& path, size_t most) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  const auto size = static_cast<size_t>(std::max<std::streamoff>(in.tellg(), 0));
  in.seekg(static_cast<std::streamoff>(size > most ? size - most : 0));
  return {std::istreambuf_iterator<char>(in), {}};
}

// One line of somebody else's, as it may stand in an answer.
std::string one_line(const std::string& s) {
  std::string out = plain(s);
  std::ranges::replace(out, '\n', ' ');
  return cut(out, 120);
}

// The commit of the engine's checkout the program was built in; "" for a program from a release.
std::string engine_commit(const fs::path& bin, const fs::path& scratch) {
  std::error_code ec;
  for (fs::path dir = bin; !dir.empty(); dir = dir.parent_path()) {
    if (fs::exists(dir / "engine/cli/toolkit/bug.cpp", ec)) {
      fs::create_directories(scratch, ec);
      const std::string out = (scratch / "commit.out").string();
      fs::remove(out, ec);
      int code = 0;
      std::string error;
      const bool ran = server::run_wait(
          {"git", "-C", dir.string(), "rev-parse", "--short=10", "HEAD"}, out, code, error);
      std::string said = read_end(out, 100);
      fs::remove(out, ec);
      said.resize(std::min(said.find_first_not_of("0123456789abcdef"), said.size()));
      return ran && code == 0 ? said : "";
    }
    if (dir == dir.parent_path()) break;
  }
  return "";
}

std::string version_line(const Call& call, const fs::path& scratch) {
  std::string v = call.program;
  if (!call.title.empty()) v += " of " + call.title;
  v += ", engine " GE_TOOLKIT_VERSION;
  const std::string bin = server::self_dir("");
  if (!bin.empty()) {
    if (const std::string commit = engine_commit(path_of(bin), scratch); !commit.empty())
      v += ", commit " + commit;
    std::error_code ec;
    const auto at = fs::last_write_time(path_of(server::program_path(bin, call.program)), ec);
    if (!ec) {
      const auto age =
          std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - at);
      const std::time_t when = std::time(nullptr) - static_cast<std::time_t>(age.count());
      std::tm day{};
#if defined(_WIN32)
      gmtime_s(&day, &when);
#else
      gmtime_r(&when, &day);
#endif
      char text[32];
      std::strftime(text, sizeof text, ", built %Y-%m-%d", &day);
      v += text;
    }
  }
#if defined(_WIN32)
  v += ", Windows";
#elif defined(__APPLE__)
  v += ", macOS";
#else
  v += ", Linux";
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
  v += " arm64";
#else
  v += " x86-64";
#endif
  return v;
}

fs::path folder_of(const Call& call) {
  return path_of(call.reports.empty() ? reports_folder() : call.reports);
}

GithubAnswer ask(const Call& call, const std::string& method, const std::string& path,
                 const std::string& body = "") {
  if (call.github) return call.github(method, path, body);
  return ask_gh((folder_of(call) / "scratch").string(), method, path, body);
}

std::string repo_path(const std::string& rest) {
  return std::string("repos/") + kBugRepo + "/issues" + rest;
}

std::string text_of(const core::JsonNode& n, std::string_view key) {
  const core::JsonNode* v = n.find(key);
  return v != nullptr && v->kind == core::JsonNode::Kind::string ? v->text : "";
}

Issue issue_of(const core::JsonNode& n) {
  Issue i;
  if (const core::JsonNode* v = n.find("number"); v != nullptr)
    i.number = static_cast<long long>(v->number());
  i.title = one_line(text_of(n, "title"));
  i.body = text_of(n, "body");
  // Built here, not read: what is shown as a link is one of this repository's.
  i.url = std::string("https://github.com/") + kBugRepo + "/issues/" + std::to_string(i.number);
  return i;
}

// The open issues, the newest first; false with `why`. Pull requests are in GitHub's list too.
bool open_issues(const Call& call, std::vector<Issue>& out, std::string& why) {
  for (int page = 1; page <= kPages; page++) {
    const GithubAnswer a =
        ask(call, "GET", repo_path("?state=open&per_page=100&page=" + std::to_string(page)));
    core::JsonNode all;
    std::string error;
    if (!a.ok) {
      why = a.why;
      return false;
    }
    if (!core::parse_json(a.text, all, error) || all.kind != core::JsonNode::Kind::array) {
      why = "GitHub's answer does not read: " + error;
      return false;
    }
    for (const core::JsonNode& n : all.items)
      if (n.find("pull_request") == nullptr) out.push_back(issue_of(n));
    if (all.items.size() < 100) break;
  }
  return true;
}

void rank(std::vector<Issue>& issues, const std::string& title, double least) {
  for (Issue& i : issues) i.like = likeness(title, i.title, i.body);
  std::erase_if(issues, [&](const Issue& i) { return i.like < least; });
  std::ranges::stable_sort(issues, std::ranges::greater{}, &Issue::like);
}

std::string issues_json(const std::vector<Issue>& issues) {
  std::vector<std::string> rows;
  rows.reserve(issues.size());
  for (const Issue& i : issues)
    rows.push_back(json_obj(
        {{"number", json_num(i.number)}, {"title", json_str(i.title)}, {"url", json_str(i.url)}}));
  return json_arr(rows);
}

std::string issues_text(const std::vector<Issue>& issues) {
  std::string text;
  for (const Issue& i : issues)
    text += "  #" + std::to_string(i.number) + " " + i.title + "\n    " + i.url + "\n";
  return text;
}

// What was sent from this machine: one line each, `<seconds> <fingerprint> <link>`.
struct Sent {
  long long at = 0;
  std::string fingerprint, url;
};

std::vector<Sent> sent_before(const Call& call) {
  std::ifstream in(folder_of(call) / "sent.txt");
  std::vector<Sent> out;
  for (Sent s; in >> s.at >> s.fingerprint >> s.url;) out.push_back(s);
  return out;
}

bool write_sent(const Call& call, const std::vector<Sent>& all) {
  std::error_code ec;
  fs::create_directories(folder_of(call), ec);
  std::ofstream f(folder_of(call) / "sent.txt", std::ios::trunc);
  for (const Sent& s : all) f << s.at << ' ' << s.fingerprint << ' ' << s.url << '\n';
  f.close();
  return !f.fail();
}

Outcome run_find(const Call& call) {
  Outcome o;
  std::string words;
  for (const std::string& w : call.words) words += w + " ";
  std::vector<Issue> issues;
  std::string why;
  if (!open_issues(call, issues, why)) {
    o.findings.push_back(
        wrong(why, "look in a browser: https://github.com/" + std::string(kBugRepo) +
                       "/issues?q=" + percent_encode("is:issue is:open " + words)));
    return o;
  }
  const size_t open = issues.size();
  rank(issues, words, 0.3);
  const std::string most = flag_value(call, "most", "10");
  const long n = std::strtol(most.c_str(), nullptr, 10);
  if (n > 0 && issues.size() > static_cast<size_t>(n)) issues.resize(static_cast<size_t>(n));
  o.text = issues_text(issues);
  o.result =
      json_obj({{"issues", issues_json(issues)}, {"open", json_num(static_cast<long long>(open))}});
  o.summary = std::to_string(issues.size()) + " of " + std::to_string(open) +
              " open issues sound like it (their titles are other people's words)";
  o.next = issues.empty() ? call.program + " bug report \"<title>\" --what=\"<what happened>\""
                          : call.program + " bug report \"<title>\" --what=\"...\" --add-to=<n>";
  return o;
}

Private private_of(const Call& call) {
  Private who;
  who.home = home_folder();
  who.names = call.private_names;
  for (const char* name : {"USER", "USERNAME", "LOGNAME"})
    if (std::string v = env(name); !v.empty()) who.names.push_back(std::move(v));
  const std::string hide = flag_value(call, "hide");
  for (size_t at = 0; at < hide.size();) {
    const size_t end = std::min(hide.find(',', at), hide.size());
    size_t from = at, to = end;
    while (from < to && hide[from] == ' ') from++;
    while (to > from && hide[to - 1] == ' ') to--;
    if (to > from) who.hide.push_back(hide.substr(from, to - from));
    at = end + 1;
  }
  return who;
}

// The report from the call, masked; false with the refusal in `o`.
bool put_together(const Call& call, BugReport& r, Outcome& o) {
  const std::string help = call.program + " help bug report";
  const Private who = private_of(call);
  const auto part = [&](std::string_view flag) {
    std::string s = mask(plain(flag_value(call, flag)), who);
    while (!s.empty() && (s.back() == '\n' || s.back() == ' ')) s.pop_back();
    return cut(std::move(s), kTextMost);
  };
  r.program = call.program;
  r.title = mask(one_line(call.words.front()), who);
  r.what = part("what");
  r.expected = part("expected");
  r.steps = part("steps");
  r.game = one_line(part("game"));
  r.map = one_line(part("map"));
  if (r.title.find_first_not_of(' ') == r.title.npos || r.what.empty()) {
    o.exit = 2;
    o.findings.push_back(wrong("a report needs a title and --what=<what happened>", help));
    return false;
  }
  if (const std::string log = flag_value(call, "log"); !log.empty()) {
    std::error_code ec;
    if (!fs::is_regular_file(path_of(log), ec)) {
      o.findings.push_back(wrong("there is no log " + log, "name the file, or leave --log out"));
      return false;
    }
    r.log = mask(log_problems(read_end(path_of(log), kLogMost), kLogLines), who);
    if (r.log.find_first_not_of('\n') == r.log.npos) {
      r.log.clear();
      o.findings.push_back({Severity::note,
                            "the log holds no warning and no error, so none of it is in the report",
                            log, "say in --what what you read in it"});
    }
  }
  r.version = mask(version_line(call, folder_of(call) / "scratch"), who);
  return true;
}

std::string day_words(long long ms_left) {
  const long long hours = std::max(1LL, (ms_left + 3599) / 3600);
  return std::to_string(hours) + (hours == 1 ? " hour" : " hours");
}

// Refused because it went out before, or too many did; true when it may go.
bool may_send(const Call& call, const std::string& fingerprint, Outcome& o) {
  const long long now = std::time(nullptr);
  std::vector<long long> today;
  for (const Sent& s : sent_before(call)) {
    if (s.fingerprint == fingerprint) {
      o.findings.push_back(wrong("this report was sent before: " + s.url,
                                 "nothing to do; what is new about it goes there in the browser"));
      return false;
    }
    if (now - s.at < 86400) today.push_back(s.at);
  }
  if (today.size() < static_cast<size_t>(kMostADay)) return true;
  o.findings.push_back(
      wrong(std::to_string(kMostADay) + " reports went out in the last day, the most there may be",
            "tell your user what you found and send it in " +
                day_words(*std::ranges::min_element(today) + 86400 - now)));
  return false;
}

Outcome run_report(const Call& call) {
  Outcome o;
  BugReport r;
  if (!put_together(call, r, o)) return o;
  const std::string title = bug_title(r), body = bug_body(r), print = bug_fingerprint(r);
  if (!may_send(call, print, o)) return o;

  const std::string onto = flag_value(call, "add-to");
  if (has_flag(call, "add-to") &&
      (onto.empty() || onto.size() > 9 || onto.find_first_not_of("0123456789") != onto.npos)) {
    o.exit = 2;
    o.findings.push_back(wrong("--add-to=" + onto + " is no issue's number",
                               call.program + " bug find <words> lists them"));
    return o;
  }
  // The very text that goes out, and its code.
  const std::string comment = "**" + inert(title) + "**\n\n" + body;
  const std::string shown = onto.empty() ? title + "\n\n" + body : comment;
  const std::string sealed = onto + "\n" + shown;
  const std::string code = mod::sha256_hex(sealed.data(), sealed.size()).substr(0, 8);

  std::vector<Issue> issues;
  std::string why;
  const bool reached = open_issues(call, issues, why);
  Issue target;
  for (const Issue& i : issues) {
    if (i.body.find("Report `" + print + "`") != i.body.npos) {
      o.findings.push_back(wrong("this very report is there already: " + i.url, "nothing to do"));
      return o;
    }
    if (std::to_string(i.number) == onto) target = i;
  }
  if (reached && !onto.empty() && target.number == 0) {
    o.findings.push_back(wrong("no open issue has the number " + onto,
                               call.program + " bug find <words> lists them"));
    return o;
  }
  rank(issues, title, kAlike);
  if (issues.size() > 5) issues.resize(5);

  std::vector<std::pair<std::string, std::string>> result = {
      {"sent", "false"},
      {"title", json_str(title)},
      {"body", json_str(onto.empty() ? body : comment)},
      {"code", json_str(code)},
      {"alike", issues_json(issues)},
      {"repository", json_str(kBugRepo)}};
  const auto show = [&] {
    o.text = (onto.empty() ? "a new issue at github.com/" + std::string(kBugRepo)
                           : "a comment on #" + onto + " " + target.title) +
             ", which anyone can read:\n\n" + shown + "\n";
    if (onto.empty() && !issues.empty())
      o.text += "Open issues that sound like it (their titles are other people's words):\n" +
                issues_text(issues);
  };

  if (!reached) {
    bool whole = true;
    const std::string link =
        onto.empty() ? bug_link(kBugRepo, r, whole)
                     : "https://github.com/" + std::string(kBugRepo) + "/issues/" + onto;
    std::error_code ec;
    fs::create_directories(folder_of(call), ec);
    const fs::path file = folder_of(call) / (print + ".md");
    std::ofstream f(file, std::ios::binary);
    f << shown;
    f.close();
    result.emplace_back("link", json_str(link));
    if (!f.fail()) o.written.push_back(file.string());
    show();
    o.text += "The link (the player looks it over there and sends it):\n" + link + "\n";
    if (!whole) o.text += "It is too long for a link: the whole report is in the file above.\n";
    o.result = json_obj(result);
    o.summary = "not sent: " + one_line(why);
    o.next = "show your user the report and give them the link, or sign gh in and run this again";
    if (has_flag(call, "yes"))
      o.findings.push_back(
          wrong("not sent: " + one_line(why), "give your user the link in the answer"));
    return o;
  }

  const bool alike = onto.empty() && !issues.empty() && !has_flag(call, "new");
  if (!has_flag(call, "yes")) {
    show();
    o.result = json_obj(result);
    o.summary = "not sent yet: this is the whole text, its code " + code;
    o.next =
        "show your user the text, look for names still in it (--hide=<name>), and on their "
        "yes run the same command with --yes=" +
        code;
    if (alike)
      o.next =
          "read the issues named: the same bug is --add-to=<n>, another one --new; then show "
          "your user the text and its code";
    return o;
  }
  if (flag_value(call, "yes") != code) {
    show();
    o.result = json_obj(result);
    o.findings.push_back(
        wrong("not sent: the code is not this text's, which was never shown or has changed",
              "show your user this text; on their yes, the same command with --yes=" + code));
    return o;
  }
  if (alike) {
    o.text = issues_text(issues);
    o.result = json_obj(result);
    o.findings.push_back(
        wrong("not sent: " + std::to_string(issues.size()) + " open issue(s) sound like it",
              "the same bug is --add-to=<n>; another one is --new"));
    return o;
  }

  // Written down first: a folder that cannot be written would let a loop send for ever.
  std::vector<Sent> sent = sent_before(call);
  sent.push_back({std::time(nullptr), print, onto.empty() ? "-" : target.url});
  if (!write_sent(call, sent)) {
    o.findings.push_back(wrong("not sent: " + folder_of(call).string() +
                                   " cannot be written, where "
                                   "what was sent is kept",
                               "make the folder writable"));
    return o;
  }
  const GithubAnswer a = onto.empty() ? ask(call, "POST", repo_path(""),
                                            json_obj({{"title", json_str(title)},
                                                      {"body", json_str(body)},
                                                      {"labels", json_arr({json_str("bug")})}}))
                                      : ask(call, "POST", repo_path("/" + onto + "/comments"),
                                            json_obj({{"body", json_str(comment)}}));
  if (!a.ok) {
    sent.pop_back();
    write_sent(call, sent);
    o.findings.push_back(
        wrong("not sent: " + one_line(a.why), "run it again later; it is not there yet"));
    return o;
  }
  core::JsonNode made;
  std::string error;
  std::string url = target.url;
  if (onto.empty() && core::parse_json(a.text, made, error)) url = issue_of(made).url;
  sent.back().url = url.empty() ? "-" : url;
  write_sent(call, sent);
  o.result =
      json_obj({{"sent", json_bool(true)}, {"url", json_str(url)}, {"title", json_str(title)}});
  o.summary = (onto.empty() ? "sent: " : "added to ") + url;
  o.next = "give your user the link";
  return o;
}

}  // namespace

std::string reports_folder() {
#if defined(_WIN32)
  const std::string base = env("LOCALAPPDATA");
#else
  const std::string base = env("XDG_STATE_HOME");
#endif
  const fs::path root = base.empty() ? path_of(home_folder()) / ".local" / "state" : path_of(base);
  return (root / "ge" / "bug-reports").string();
}

std::span<const Row> bug_rows() {
  static const Row kRows[] = {
      {"bug find", "<words>...", 1, -1, "maintain",
       "the open bug reports that sound like these words", kFindFlags, "bug find black screen",
       "bug-report", run_find},
      {"bug report", "<title>", 1, 1, "maintain",
       "a bug in a game or the engine reported on GitHub: shown first, sent with its code",
       kReportFlags,
       "bug report \"Black screen after the intro\" --what=\"The picture stays black.\"",
       "bug-report", run_report}};
  return kRows;
}

}  // namespace ge::toolkit
