// THE PAGE'S HALF OF THE LOCK (Emscripten builds only, GE_WEB; web/lock.hpp, docs/hub.md § The
// lock): the visit, the keys the hub handed out on it, in the program's memory and nowhere else,
// and the browser's store of what was downloaded, which keeps the files locked.
//
// - `unlock`: a file as it came, opened where it lies; one that is not locked is left as it is.
//   A key not held yet is asked for, which suspends the page.
// - `KeyAsk`: a list's keys asked for without waiting, for the background fetch.
// - `browser_store`: the Cache Storage a page of this hub keeps its files in, locked or plain
//   (`Module.geLocked`, which the page sets, hub/watch.cpp); `for_store` a plain file as it goes in
//   there.
//
// A visit is opened with the ticket in the page (`Module.geTicket`, hub/lock.hpp), good once; a
// page that needs another reads its own address again. A visit the hub has forgotten is opened
// again on its own; the new one's keys open what the browser kept on the old.
//
// ge:summary The page's keys: a visit opened, files unlocked in memory, kept locked in the browser
// ge:keywords web unlock visit keys key-ring key-ask ask_keys for_store browser_store ge-locked
// ge:skill net
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "net/crypto.hpp"

namespace ge::web {

// `of`: a file's hash or a list's name (web/lock.hpp's `keys_url`).
class KeyAsk {
 public:
  void start(const std::string& of);
  // 0 while it is on its way, 1 the keys are held, -1 refused (`why`).
  int step();
  const std::string& why() const { return why_; }
  int job() const { return job_; }

 private:
  void ask(int wait_s = 0);
  net::Key secret_{}, open_{};  // of a visit being opened
  std::string of_, why_, on_;   // `on_`: the visit asked on
  int job_ = -1, tries_ = 0;
  bool opening_ = false;
};
// The same, waited for.
bool ask_keys(const std::string& of, std::string& error);

// The locked file `data` (`size` bytes) opened in place: `at` and `size` its plain part. True and
// nothing changed when it is not locked. False with the reason.
bool unlock(uint8_t* data, size_t& at, size_t& size, std::string& error);
bool unlock(std::vector<uint8_t>& bytes, std::string& error);

const char* browser_store();
// The bytes to keep for the file at `url` (`/content/f/<hash>.zst`): locked when its key is held.
std::vector<uint8_t> for_store(const std::string& url, const std::vector<uint8_t>& plain);

}  // namespace ge::web
