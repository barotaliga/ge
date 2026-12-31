// THE HUB'S HALF OF THE LOCK (web/lock.hpp, docs/hub.md § The lock): the key every file's key is
// derived from, the visits that are open, and the answers under `/unlock/`.
//
// THE MASTER KEY is drawn once and kept in the archive (`lock.key`, its owner's to read alone), so
// a file's key is the same tomorrow and what a browser kept opens again; delete the file and every
// kept copy is fetched anew. Without an archive it lasts as long as the hub runs. The files on the
// hub's own disk stay plain: they are locked as they are sent, so `hub_lock 0` needs no other work.
//
// A VISIT is opened by the hub's own pages alone: a browser says where a request comes from
// (`Sec-Fetch-Site`), another site's page is refused, and the answers carry no CORS. It lasts
// kVisitS from its opening; past kMostVisits the oldest is forgotten, and its page opens another.
//
//   lock.open(archive_dir, error)            the master key read or made
//   lock.lock(answer)                        an answer that names a file (`Answer::lock`) locked
//   lock.answer(path, ask, dir, now_s, out)  `/unlock/...` answered; false for another path
//
// ge:summary The hub's lock: the master key, a file's key, the visits, the answers under /unlock/
// ge:keywords hub lock locked content encrypted visit unlock lock-key hub_lock master-key expiry
// ge:skill net
// ge:test tests/hub_lock_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include "hub/api.hpp"
#include "net/crypto.hpp"

namespace ge::hub {

inline constexpr int64_t kVisitS = int64_t{15} * 60;
inline constexpr size_t kMostVisits = 4096;

// What a request to `/unlock/` says beside its path.
struct UnlockAsk {
  std::string visitor;       // the page's public half (web::kVisitHeader)
  bool same_origin = false;  // the browser says one of the hub's own pages asks
};

class Lock {
 public:
  bool open(const std::string& archive_dir, std::string& error);
  net::Key key_of(const net::Key& id) const;
  void lock(Answer& a) const;
  // `dir`: where the content is kept (content.hpp's `content_dir`), for a list's files.
  bool answer(std::string_view path, const UnlockAsk& ask, const std::string& dir, int64_t now_s,
              Answer& out);
  size_t visits() const { return visits_.size(); }

 private:
  struct Visit {
    net::Key key{};
    int64_t opened_s = 0;
  };
  net::Key master_{};
  std::map<std::string, Visit, std::less<>> visits_;  // by number
};

}  // namespace ge::hub
