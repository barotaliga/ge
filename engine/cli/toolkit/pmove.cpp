// The pmove row and the reading of the shooter tool's answer (pmove.hpp).
//
// ge:summary The pmove row's flags and body, and the shooter tool's JSON read into an Outcome
// ge:keywords toolkit pmove shooter pmove_answer pmove_rows table chart tool
// ge:skill agent-interface shooter
// ge:test tests/toolkit_pmove_test.cpp
#include "cli/toolkit/pmove.hpp"

#include <string>
#include <vector>

#include "core/json_read.hpp"

namespace ge::toolkit {

namespace {

using core::FlatJson;

std::string text_at(const FlatJson& m, const std::string& key) {
  const auto it = m.find(key);
  return it == m.end() ? std::string() : it->second.text;
}

bool flag_at(const FlatJson& m, const std::string& key) {
  const auto it = m.find(key);
  return it != m.end() && it->second.boolean;
}

// A cell of the table, right-aligned to `width`.
std::string cell(const std::string& s, size_t width) {
  return s.size() >= width ? s : std::string(width - s.size(), ' ') + s;
}

Outcome run_pmove(const Call& call) {
  Outcome o;
  if (!call.tool) {
    o.exit = 2;
    o.findings.push_back({Severity::error, call.program + " runs no shooter tool", "",
                          call.program + " help (the commands it has)"});
    return o;
  }
  std::vector<std::string> args{"pmove"};
  for (const std::string& w : call.words) args.push_back(w);
  for (const auto& [name, value] : call.flags)
    args.push_back("--" + name + (value.empty() ? "" : "=" + value));
  const ToolRun r = call.tool(call.program, "shooter", args);
  if (r.code < 0) {
    o.findings = r.findings;
    return o;
  }
  return pmove_answer(call, r);
}

constexpr Flag kFlags[] = {
    {"recording", "<file>",
     "the recorded moves (default tests/golden/shooter_recording.txt, from the working folder)"},
    {"every", "<n>", "keep one line in n in the table (default: about 40 lines); the worst stay"},
    {"chart", "<prefix>",
     "draw the path from above and from the side and the errors by command, as <prefix>-top, "
     "-side and -error, SVG and PNG"}};

constexpr Row kRows[] = {
    {"pmove", "[<scenario>]", 0, 1, "see",
     "a recorded movement scenario run through the classic move and the engine's mover on the "
     "classic row: each line's recorded origin and velocity beside both errors, the worst of "
     "each against the recording's tolerance, and the path drawn; no scenario lists them",
     kFlags, "pmove strafe_jump --chart=build/pmove/strafe_jump", "debug", run_pmove, "shooter"},
};

}  // namespace

Outcome pmove_answer(const Call& call, const ToolRun& run) {
  Outcome out;
  std::string line;  // the answer is the last line that is a JSON object
  for (size_t end = run.output.size(); end > 0 && line.empty();) {
    const size_t start = run.output.rfind('\n', end - 1);
    const size_t from = start == std::string::npos ? 0 : start + 1;
    if (end > from && run.output[from] == '{') line = run.output.substr(from, end - from);
    end = start == std::string::npos ? 0 : start;
  }
  FlatJson m;
  std::string error;
  if (line.empty() || !core::read_flat(line, m, error, true)) {
    out.findings.push_back(
        {Severity::error, "the shooter tool gave no answer (exit " + std::to_string(run.code) + ")",
         run.log, "read its output; the shooter tool is the shooter plugin's (skill: shooter)"});
    return out;
  }
  out.result = line;
  if (const std::string why = text_at(m, "error"); !why.empty()) {
    const size_t at = why.find("; next: ");
    out.findings.push_back(
        {Severity::error, why.substr(0, at),
         call.words.empty() ? "the command line" : call.words[0],
         at == std::string::npos ? call.program + " help pmove" : why.substr(at + 8)});
    if (run.code == 2) out.exit = 2;
    return out;
  }
  if (!m.contains("scenario")) {  // the list
    int n = 0;
    for (;; n++) {
      const std::string k = "scenarios." + std::to_string(n) + ".";
      if (!m.contains(k + "name")) break;
      out.text += "  " + text_at(m, k + "name") + "  (" + text_at(m, k + "scene") + ", " +
                  text_at(m, k + "commands") + " commands" +
                  (flag_at(m, k + "row") ? "" : ", not on the engine's row") + ")\n";
    }
    out.summary = std::to_string(n) + " recorded scenarios in " + text_at(m, "recording");
    out.next = call.program + " pmove <scenario> --chart=build/pmove/<scenario> (one, drawn)";
    return out;
  }
  const std::string name = text_at(m, "scenario");
  out.text = "  " + cell("cmd", 5) + cell("origin x", 11) + cell("y", 10) + cell("z", 10) +
             cell("classic err", 13) + cell("row err", 11) + "\n";
  for (int i = 0;; i++) {
    const std::string k = "lines." + std::to_string(i) + ".";
    if (!m.contains(k + "cmd")) break;
    std::string row = "  " + cell(text_at(m, k + "cmd"), 5) + cell(text_at(m, k + "origin.0"), 11) +
                      cell(text_at(m, k + "origin.1"), 10) + cell(text_at(m, k + "origin.2"), 10) +
                      cell(text_at(m, k + "classic_position_error"), 13) +
                      cell(text_at(m, k + "row_position_error"), 11);
    if (m.contains(k + "row_ok") && !flag_at(m, k + "row_ok")) row += "  row out";
    if (m.contains(k + "classic_ok") && !flag_at(m, k + "classic_ok")) row += "  classic out";
    out.text += row + "\n";
  }
  for (int i = 0;; i++) {
    const std::string f = text_at(m, "charts." + std::to_string(i));
    if (f.empty()) break;
    out.written.push_back(f);
  }
  const int classic_failed = std::stoi("0" + text_at(m, "classic.failed"));
  const int row_failed = std::stoi("0" + text_at(m, "row_run.failed"));
  out.summary = name + ", " + text_at(m, "commands") + " commands: the classic move's worst " +
                text_at(m, "classic.worst_position") + " u (" +
                (classic_failed == 0 ? "every line within tolerance"
                                     : std::to_string(classic_failed) + " lines out") +
                "), the engine row's run worst " + text_at(m, "row_run.worst_position") + " u (" +
                (!flag_at(m, "row_covers") ? std::string("not a scenario the row carries")
                 : row_failed == 0         ? std::string("every line within tolerance")
                                           : std::to_string(row_failed) + " lines out") +
                ")";
  if (classic_failed > 0 || (flag_at(m, "row_covers") && row_failed > 0))
    out.findings.push_back(
        {Severity::warn,
         name + " leaves the recording's tolerance (" + text_at(m, "tolerance.position") + " u)",
         text_at(m, "recording"),
         "the pmove lab draws every scenario (" + call.program +
             " lab pmove); the move is the shooter skill's"});
  out.next = out.written.empty()
                 ? call.program + " pmove " + name + " --chart=build/pmove/" + name + " (drawn)"
                 : call.program + " pmove " + name + " --every=1 (every line)";
  return out;
}

std::span<const Row> pmove_rows() { return kRows; }

}  // namespace ge::toolkit
