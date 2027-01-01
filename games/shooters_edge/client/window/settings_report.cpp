// The settings report and the running mark (settings_report.hpp).
//
// ge:summary The ask's lines run on the started console, the catalog written, the mark's place
// ge:keywords settings-report report_main answer_lines catalog running-mark commands_text
// ge:skill shooter console
// ge:test tests/shooters_edge_settings_report_test.cpp
#include "shooters_edge/client/window/settings_report.hpp"

#include <algorithm>
#include <system_error>

#include "console/catalog.hpp"
#include "console/report.hpp"
#include "core/output.hpp"
#include "shooters_edge/client/content/installs.hpp"

namespace shooters_edge::client {

namespace con_ = ge::console;

int report_main(con_::Console& con, const std::string& file) {
  // Before the ask, whose lines may load another config.
  con.write_file(con_::kCatalogFile, con_::catalog_text(con.cvars()));
  con.write_file(kCommandsFile, commands_text(con));
  if (con_::answer_lines(con, file)) return 0;
  ge::core::output::error("shooters_edge: no settings were reported: " + file +
                          " is not there; next: name a file of console lines after -report");
  return 1;
}

std::string commands_text(const con_::Console& con) {
  std::string out;
  for (const auto& [name, command] : con.commands()) {
    std::string help = command.help;
    std::ranges::replace_if(help, [](char c) { return c == '\n' || c == '\t'; }, ' ');
    out.append(name).append("\t").append(help).append("\n");
  }
  return out;
}

void add_told_commands(con_::Console& con, std::string_view text) {
  while (!text.empty()) {
    const size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    const size_t tab = line.find('\t');
    if (tab == std::string_view::npos || tab == 0) continue;
    const std::string_view name = line.substr(0, tab);
    if (con.has_command(name) || con.cvars().find(name) != nullptr) continue;
    con.add_command(name, line.substr(tab + 1), [](con_::Console&, const con_::Args&) {});
  }
}

std::vector<std::string> without_game_words(const std::vector<std::string>& plus) {
  std::vector<std::string> out;
  for (size_t i = 0; i < plus.size();) {
    if (plus[i] == "+set" && i + 2 < plus.size() && game_setup_setting(plus[i + 1]))
      i += 3;
    else
      out.push_back(plus[i++]);
  }
  return out;
}

std::filesystem::path running_mark_file(std::span<const std::filesystem::path> series) {
  if (series.empty()) return {};
  return series.back().parent_path() / ge::core::kRunningFile;
}

ge::core::RunningMark hold_running_mark(const con_::Console& con,
                                        std::span<const std::filesystem::path> series) {
  const std::filesystem::path file = running_mark_file(series);
  if (file.empty() || !con.config_file().empty()) return {};
  std::error_code ec;
  std::filesystem::create_directories(file.parent_path(), ec);
  return ge::core::RunningMark(file);
}

}  // namespace shooters_edge::client
