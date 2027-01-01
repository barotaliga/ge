// THE HUB'S HALF OF THE LOCK (web/lock.hpp, docs/hub.md § The lock): the key every file's key is
// derived from, the visits that are open, and the answers under `/unlock/`.
//
// THE MASTER KEY is drawn once and kept in the archive (`lock.key`, its owner's to read alone), so
// a file's key is the same tomorrow and what a browser kept opens again; delete the file and every
// kept copy is fetched anew. Without an archive it lasts as long as the hub runs. The files on the
// hub's own disk stay plain: they are locked as they are sent, so `hub_lock 0` needs no other work.
//
// A TICKET is what a page that draws asks its own address for (HEAD, web/unlock.hpp): in the head
// of the answer (`X-Ge-Ticket`, http.cpp), signed with the master key, good for kTicketS and for
// one visit, and naming the pack the page draws from. The page's text is the same for everyone.
//
// A VISIT is opened with a ticket by the hub's own pages alone: a browser says where a request
// comes from (`Sec-Fetch-Site`), and the answers carry no CORS. It lasts kVisitS from its opening;
// past kMostVisits the oldest is forgotten, and its page opens another. It gives the keys of
// its page's pack at once and of its first kAtOnce packs (a server may play its own version of the
// page's map, known only once the page has joined), then of one every kPaceS (a match goes on to
// the next map), and one sender is given `maps_an_hour` packs in an hour.
//
// WHOEVER HAS NO TICKET of this hub's is answered all the same, with keys that open nothing: a
// program that takes the files finds out only as it tries them. A ticket that is this hub's and
// over is told so, so no page is ever answered that way.
//
//   lock.open(archive_dir, error)            the master key read or made
//   lock.lock(answer)                        an answer that names a file (`Answer::lock`) locked
//   lock.ticket(pack, now_s)                 a page's ticket; `pack` "" when it names none
//   lock.answer(path, ask, dir, now_s, out)  `/unlock/...` answered; false for another path
//
// ge:summary The hub's lock: the master key, a file's key, the visits, the answers under /unlock/
// ge:keywords hub lock locked content encrypted visit unlock lock-key hub_lock master-key expiry
// ge:keywords ticket one-time pace rate-limit maps-an-hour hub_lock_maps decoy honeypot fake-keys
// ge:skill net
// ge:test tests/hub_lock_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>

#include "hub/api.hpp"
#include "net/crypto.hpp"

namespace ge::hub {

inline constexpr int64_t kVisitS = int64_t{15} * 60;
inline constexpr size_t kMostVisits = 4096;
inline constexpr int64_t kTicketS = 60;
inline constexpr int64_t kPaceS = 20;
inline constexpr size_t kAtOnce = 2;
inline constexpr int64_t kHourS = 3600;
inline constexpr size_t kMostSenders = 4096;

// What a request to `/unlock/` says beside its path.
struct UnlockAsk {
  std::string visitor;       // the page's public half (web::kVisitHeader)
  bool same_origin = false;  // the browser says one of the hub's own pages asks
  std::string ticket;        // the page's (web::kTicketHeader)
  std::string from;          // the sender, as a throttle counts them; "" one that is not counted
};

class Lock {
 public:
  std::string viewer_dir;  // the packs beside the viewer: their keys are not counted
  int maps_an_hour = 40;   // 0: no limit

  bool open(const std::string& archive_dir, std::string& error);
  std::string ticket(std::string_view pack, int64_t now_s) const;
  net::Key key_of(const net::Key& id) const;
  void lock(Answer& a) const;  // sealed when it is one of the game's files, or a pak of them
  // `dir`: where the content is kept (content.hpp's `content_dir`), for a list's files.
  bool answer(std::string_view path, const UnlockAsk& ask, const std::string& dir, int64_t now_s,
              Answer& out);
  size_t visits() const { return visits_.size(); }

 private:
  void lock_pak(Answer& a) const;
  struct Visit {
    net::Key key{};
    int64_t opened_s = 0;
    int64_t last_s = 0;           // when the last pack's keys were given
    std::set<std::string> packs;  // given on it
    std::string own;              // the page's own pack
    bool decoy = false;
  };
  net::Key decoy_of(const net::Key& id) const;  // the same each time, and no file's
  enum class Ticket : uint8_t { good, over, none };
  Ticket take_ticket(const std::string& text, int64_t now_s, std::string& pack);
  std::string mac_of(std::string_view head) const;
  // Seconds until `pack`'s keys may be given on `v`; 0 at once, and it is noted as given.
  int64_t wait_for(Visit& v, const std::string& pack, const std::string& from, int64_t now_s,
                   bool& hour);
  bool beside_viewer(std::string_view sha) const;
  net::Key master_{};
  std::map<std::string, Visit, std::less<>> visits_;            // by number
  std::map<std::string, int64_t> used_;                         // tickets, until they are over
  std::map<std::string, std::map<std::string, int64_t>> sent_;  // by sender: a pack, when
};

}  // namespace ge::hub
