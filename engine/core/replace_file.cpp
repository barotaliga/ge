// A file replaced whole or left as it was (replace_file.hpp).
//
// ge:summary replace_file defined: the file beside, the checked close, permissions, the rename
// ge:keywords replace-file atomic-write rename temp-file permissions symlink
// ge:skill write-code
// ge:test tests/core_replace_file_test.cpp
#include "core/replace_file.hpp"

#include <atomic>
#include <chrono>
#include <fstream>
#include <system_error>
#include <thread>

namespace ge::core {

namespace fs = std::filesystem;

namespace {

bool no(std::string* why, std::string words) {
  if (why != nullptr) *why = std::move(words);
  return false;
}

// Two programs, or two threads of one, may save the same file at once, so each writes a file of its
// own: the clock tells programs apart, the count threads that ask within one tick of it.
fs::path beside(const fs::path& path) {
  static std::atomic<uint32_t> count{0};
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  fs::path out = path;
  out += ".part" + std::to_string(now) + "-" + std::to_string(count.fetch_add(1));
  return out;
}

// `part` renamed over `target`. Windows refuses while another writer is taking the same place or a
// scanner is reading the old file, both over in moments, so there it is asked again for a second.
void take_place(const fs::path& part, const fs::path& target, std::error_code& ec) {
  fs::rename(part, target, ec);
#ifdef _WIN32
  for (int tries = 0; ec && tries < 100; ++tries) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    fs::rename(part, target, ec);
  }
#endif
}

}  // namespace

bool replace_file(const fs::path& path, std::span<const uint8_t> bytes, std::string* why,
                  FileGuard guard) {
  std::error_code ec;
  fs::path target = path;
  if (fs::is_symlink(path, ec)) {
    const fs::path named = fs::weakly_canonical(path, ec);
    if (!ec) target = named;
  }
  const fs::file_status old = fs::status(target, ec);
  const bool had = fs::is_regular_file(old);
  if (fs::is_directory(old)) return no(why, target.string() + " is a folder");
  if (fs::exists(old) && !had) {  // a device or a pipe: nothing to replace, so written to
    std::ofstream out(target, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    out.close();
    return !out.fail() || no(why, "could not write all of " + target.string());
  }
  const fs::path part = beside(target);
  bool written = false;
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    if (!out)
      return no(why, "could not make a file beside " + target.string() +
                         "; check that its folder exists and can be written");
    if (guard == FileGuard::kOwnerOnly)
      fs::permissions(part, fs::perms::owner_read | fs::perms::owner_write, ec);
    else if (had)
      fs::permissions(part, old.permissions(), ec);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    out.close();  // the last bytes go out here, so this is where a full disk shows
    written = !out.fail();
  }
  if (!written) {
    fs::remove(part, ec);
    return no(why, "could not write all of " + target.string() + "; check that the disk has room");
  }
  take_place(part, target, ec);
  if (ec) {
    const std::string what = ec.message();
    fs::remove(part, ec);
    return no(why, "could not replace " + target.string() + " (" + what +
                       "); check that nothing holds it open");
  }
  return true;
}

bool replace_file(const fs::path& path, std::string_view text, std::string* why, FileGuard guard) {
  return replace_file(path, std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()),
                      why, guard);
}

}  // namespace ge::core
