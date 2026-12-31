// The date a recording began, inside the games' own formats (recorded_start.hpp).
//
// ge:summary The recording's date as a comment line, and at the end of a game state's block
// ge:keywords recorded_start_line read_recorded_start utc-date civil-date message-limit
// ge:skill classic replay
// ge:test tests/classic_recorded_start_test.cpp
#include "shooters_edge/classic/recorded_start.hpp"

#include <chrono>
#include <cstdio>

namespace ge::classic {

namespace {

constexpr std::string_view kShape = "dddd-dd-ddTdd:dd:ddZ";
static_assert(kShape.size() == kRecordedDate);
constexpr size_t kMessageMost = 16384;  // a client's message buffer, bytes

}  // namespace

std::string recorded_start_line(int64_t unix_s) {
  using namespace std::chrono;  // NOLINT(google-build-using-namespace): the calendar's names
  const sys_seconds at{seconds{unix_s}};
  const sys_days day = floor<days>(at);
  const year_month_day d{day};
  const hh_mm_ss<seconds> t{at - day};
  char out[64];
  std::snprintf(out, sizeof out, "//start %04d-%02u-%02uT%02d:%02d:%02dZ\n", int(d.year()),
                unsigned(d.month()), unsigned(d.day()), int(t.hours().count()),
                int(t.minutes().count()), int(t.seconds().count()));
  return out;
}

std::string recorded_start_now() {
  return recorded_start_line(std::chrono::duration_cast<std::chrono::seconds>(
                                 std::chrono::system_clock::now().time_since_epoch())
                                 .count());
}

bool read_recorded_start(std::string_view line, std::string& date) {
  if (!line.starts_with(kRecordedStart)) return false;
  line = line.substr(kRecordedStart.size());
  if (line.ends_with('\n')) line.remove_suffix(1);
  if (line.size() != kShape.size()) return false;
  for (size_t i = 0; i < line.size(); i++) {
    const bool digit = line[i] >= '0' && line[i] <= '9';
    if (kShape[i] == 'd' ? !digit : line[i] != kShape[i]) return false;
  }
  date = line;
  return true;
}

void mark_game_state_start(std::vector<uint8_t>& file, size_t at, std::string_view line) {
  if (at > file.size() || file.size() - at < 8) return;
  uint32_t size = 0;
  for (size_t k = 0; k < 4; k++) size |= uint32_t{file[at + 4 + k]} << (8 * k);
  const size_t from = at + 8;
  if (size > file.size() - from || size + line.size() > kMessageMost) return;
  file.insert(file.begin() + static_cast<std::ptrdiff_t>(from + size), line.begin(), line.end());
  size += static_cast<uint32_t>(line.size());
  for (size_t k = 0; k < 4; k++) file[at + 4 + k] = static_cast<uint8_t>(size >> (8 * k));
}

size_t find_recorded_start(std::string_view file) {
  std::string date;
  for (size_t at = 0; (at = file.find(kRecordedStart, at)) != file.npos; at++)
    if (read_recorded_start(file.substr(at, kRecordedStart.size() + kShape.size()), date))
      return at + kRecordedStart.size();
  return file.size();
}

bool read_game_state_start(std::string_view message, std::string& date) {
  const size_t n = kRecordedStart.size() + kShape.size() + 1;
  return message.size() > n && read_recorded_start(message.substr(message.size() - n), date);
}

}  // namespace ge::classic
