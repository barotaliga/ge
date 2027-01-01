// The settings report and the running mark (settings_report.hpp).
//
// ge:summary The ask's lines run on the started console, the catalog written, the mark's place
// ge:keywords settings-report report_main answer_lines catalog running-mark
// ge:skill shooter console
// ge:test tests/shooters_edge_settings_report_test.cpp
#include "shooters_edge/client/window/settings_report.hpp"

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
  if (con_::answer_lines(con, file)) return 0;
  ge::core::output::error("shooters_edge: no settings were reported: " + file +
                          " is not there; next: name a file of console lines after -report");
  return 1;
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
