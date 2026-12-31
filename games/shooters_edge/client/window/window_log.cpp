// The window's console log (window_log.hpp).
//
// ge:summary The window's console log: the engine's settings, each printed line written
// ge:keywords window-log console-log con_logfile
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_spellings_test.cpp
#include "shooters_edge/client/window/window_log.hpp"

#include <ctime>
#include <string>

#include "shooters_edge/client/window/cvar_layers.hpp"

namespace shooters_edge::client {

namespace {

std::tm local_now() {
  const std::time_t now = std::time(nullptr);
  std::tm parts{};
#if defined(_WIN32)
  localtime_s(&parts, &now);
#else
  localtime_r(&now, &parts);
#endif
  return parts;
}

}  // namespace

void add_window_log(ge::console::Console& c, WindowLog& log) {
  {
    ge::console::CvarLayer engine(c.cvars(), kLayerEngine);
    ge::server::add_window_log_settings(c, log.settings);
  }
  c.set_sink([&c, &log, before = c.sink()](std::string_view line) {
    if (log.settings.mode > 0 || log.file.file != nullptr) {  // its opening or closing shown first
      const std::string folder =
          c.search_path().empty() ? std::string(".") : c.search_path().front().string();
      const std::tm now = local_now();
      std::string said;
      ge::server::console_log_print(log.file, log.settings, folder, {}, now, said);
      for (size_t at = 0; at < said.size();) {
        const size_t end = said.find('\n', at);
        const std::string_view one(said.data() + at,
                                   (end == std::string::npos ? said.size() : end) - at);
        if (before) before(one);
        if (one != "Closing console log.")  // the closed file had it; the new one starts with this
          ge::server::console_log_line(log.file, log.settings.prefix, one, now);
        at = end == std::string::npos ? said.size() : end + 1;
      }
      ge::server::console_log_line(log.file, log.settings.prefix, line, now);
    }
    if (before) before(line);
  });
}

}  // namespace shooters_edge::client
