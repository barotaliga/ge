// engine/hub/lock.hpp: a game's file goes out locked and opens with the key a visit is handed; the
// key is the same on the next visit and after a restart, so a file a browser kept opens again; the
// hub's own pages alone get one, a visit ends, and nothing but a file or a list is asked for.
//
// ge:summary Test: the hub's lock: visits, keys handed out, refused, the same after a restart
// ge:keywords test hub lock visit unlock keys restart expiry same-origin
// ge:skill net testing
#include "hub/lock.hpp"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/content.hpp"
#include "hub/content_files.hpp"
#include "hub/http.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "web/file_list.hpp"
#include "web/file_pak.hpp"
#include "web/lock.hpp"

using namespace ge::hub;
namespace gn = ge::net;
namespace gw = ge::web;
namespace fs = std::filesystem;

namespace {

struct Page {
  gn::Key secret{}, mine{}, key{};
  std::string number, said;
  gw::KeyRing ring;

  // With a ticket of its own that names `pack`.
  bool open(Lock& lock, uint8_t seed, int64_t now, const std::string& pack = "") {
    return open_with(lock, seed, now, lock.ticket(pack, now)) == 200;
  }
  int open_with(Lock& lock, uint8_t seed, int64_t now, const std::string& ticket,
                bool same_origin = true) {
    gn::Key s{};
    s[0] = seed;
    secret = gn::box_secret(s);
    mine = gn::box_public(secret);
    Answer a;
    CHECK(
        lock.answer("/unlock/visit", {gn::key_to_hex(mine), same_origin, ticket, ""}, "", now, a));
    gn::Key hub{};
    if (a.code != 200 || !gw::read_visit(a.body, number, hub)) return a.code;
    key = gw::visit_key(secret, hub, mine, hub);
    return a.code;
  }
  int ask(Lock& lock, const std::string& of, const std::string& dir, int64_t now,
          const std::string& from = "") {
    Answer a;
    CHECK(lock.answer(gw::keys_url(number, of), {"", true, "", from}, dir, now, a));
    said = a.body;
    if (a.code == 200) CHECK(gw::open_keys(a.body, key, number, ring));
    return a.code;
  }
};

const std::string kSha(64, 'c');

bool opens(const std::string& body, const gw::KeyRing& ring, const std::string& plain) {
  std::vector<uint8_t> b(body.begin(), body.end());
  gw::LockId id;
  std::span<uint8_t> out;
  if (!gw::locked_id(b, id) || ring.count(id) == 0 || !gw::open_locked(b, ring.at(id), out))
    return false;
  return std::string(out.begin(), out.end()) == plain;
}

// A pack kept under `dir`, as the hub knows one by.
void keep_pack(const fs::path& dir, const std::string& sha) {
  const uint8_t b[1] = {0};
  CHECK(write_file(dir / content_path(sha), b));
}

}  // namespace

TEST(a_locked_file_opens_on_every_visit_and_after_a_restart) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-lock-test";
  ge::test::clear_dir(dir);
  std::string error, kept;
  const std::string at = dir.string();
  keep_pack(dir, kSha);
  {
    Lock lock;
    CHECK(lock.open(dir.string(), error));
    Answer a;
    a.lock = kSha;
    a.body = "the map";
    lock.lock(a);
    kept = a.body;
    CHECK(kept.find("the map") == std::string::npos);
    Page one;
    CHECK(one.open(lock, 1, 100));
    CHECK(one.ask(lock, kSha, at, 100) == 200 && opens(kept, one.ring, "the map"));
    // An hour later that visit is over; a new one's key opens the file the browser kept.
    CHECK(one.ask(lock, kSha, at, 100 + kVisitS) == 401);
    Page two;
    CHECK(two.open(lock, 2, 4000));
    CHECK(two.ask(lock, kSha, at, 4000) == 200 && opens(kept, two.ring, "the map"));
  }
  Lock again;
  CHECK(again.open(dir.string(), error));
  Page later;
  CHECK(later.open(again, 3, 0));
  CHECK(later.ask(again, kSha, at, 0) == 200 && opens(kept, later.ring, "the map"));
  ge::test::clear_dir(dir);
}

TEST(a_lists_keys_come_at_once) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-lock-list-test";
  ge::test::clear_dir(dir);
  gw::FileList list;
  list.pack = kSha;
  for (const char c : {'1', '2'}) {
    gw::ListedFile f;
    f.sha = std::string(64, c);
    f.bytes = 1;
    f.name = std::string("n") + c;
    list.files.push_back(f);
  }
  const std::string text = gw::write_file_list(list);
  CHECK(write_file(dir / "content" / (kSha + ".files"),
                   {reinterpret_cast<const uint8_t*>(text.data()), text.size()}));
  Lock lock;
  std::string error;
  CHECK(lock.open("", error));
  Page p;
  CHECK(p.open(lock, 1, 0));
  CHECK(p.ask(lock, kSha + ".files", dir.string(), 0) == 200);
  CHECK(p.ring.size() == 3);  // the pack's own and its two files'
  CHECK(p.ask(lock, kSha + ".finer", dir.string(), 0) == 404);
  CHECK(p.ask(lock, "../lock.key", dir.string(), 0) == 404);
  ge::test::clear_dir(dir);
}

TEST(only_the_hubs_own_pages_get_keys) {
  Lock lock;
  std::string error;
  CHECK(lock.open("", error));
  Answer a;
  CHECK(!lock.answer("/content/x", UnlockAsk{}, "", 0, a));
  CHECK(lock.answer("/unlock/visit", {"no key", true, "", ""}, "", 0, a) && a.code == 400);
  CHECK(http_response(a, false).find("Access-Control") == std::string::npos);
  CHECK(lock.visits() == 0);
  HttpRequest r;
  CHECK(http_parse("GET /unlock/visit HTTP/1.1\r\nX-Ge-Visit: abc\r\nX-Ge-Ticket: "
                   "12\r\nSec-Fetch-Site: same-origin"
                   "\r\n\r\n",
                   r) == HttpParse::ok);
  CHECK(r.visitor == "abc" && r.ticket == "12" && r.same_origin);
  CHECK(http_parse("GET / HTTP/1.1\r\nSec-Fetch-Site: cross-site\r\n\r\n", r) == HttpParse::ok);
  CHECK(!r.same_origin && r.visitor.empty() && r.ticket.empty());
}

TEST(who_has_no_ticket_gets_keys_that_open_nothing) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-lock-decoy-test";
  ge::test::clear_dir(dir);
  keep_pack(dir, kSha);
  Lock lock, other;
  std::string error;
  CHECK(lock.open("", error) && other.open("", error));
  Answer a;
  a.lock = kSha;
  a.body = "the map";
  lock.lock(a);
  std::string forged = lock.ticket(kSha, 0);
  forged[20] = forged[20] == '0' ? '1' : '0';
  uint8_t seed = 1;
  for (const std::string& t : {std::string(), forged, other.ticket(kSha, 0)}) {
    Page p;
    CHECK(p.open_with(lock, seed++, 0, t) == 200);
    CHECK(p.ask(lock, kSha, dir.string(), 0) == 200 && p.ring.size() == 1);
    CHECK(!opens(a.body, p.ring, "the map"));
  }
  Page elsewhere;  // another site's page, or no browser
  CHECK(elsewhere.open_with(lock, 9, 0, lock.ticket(kSha, 0), false) == 200);
  CHECK(elsewhere.ask(lock, kSha, dir.string(), 0) == 200);
  CHECK(!opens(a.body, elsewhere.ring, "the map"));
  ge::test::clear_dir(dir);
}

TEST(a_ticket_is_good_once_and_for_a_minute) {
  Lock lock;
  std::string error;
  CHECK(lock.open("", error));
  const std::string t = lock.ticket(kSha, 100);
  Page p;
  CHECK(p.open_with(lock, 1, 100 + kTicketS - 1, t) == 200);
  CHECK(p.open_with(lock, 2, 100 + kTicketS - 1, t) == 401);
  CHECK(p.open_with(lock, 3, 100 + kTicketS, lock.ticket(kSha, 100)) == 401);
  CHECK(lock.visits() == 1);
}

TEST(a_visit_gives_two_maps_at_once_then_one_at_a_time) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-lock-pace-test";
  ge::test::clear_dir(dir);
  std::vector<std::string> sha;
  for (const char c : {'1', '2', '3', '4'}) keep_pack(dir, sha.emplace_back(64, c));
  const std::string at = dir.string();
  Lock lock;
  std::string error;
  CHECK(lock.open("", error));
  Page p;
  CHECK(p.open(lock, 1, 0, sha[0]));
  CHECK(p.ask(lock, sha[0], at, 0) == 200 && p.ask(lock, sha[0], at, 1) == 200);
  CHECK(p.ask(lock, sha[1], at, 1) == 200);  // the server's own version of the page's map
  CHECK(p.ask(lock, sha[2], at, 1) == 429 && p.said == "wait 20\n");
  CHECK(p.ask(lock, sha[2], at, 1 + kPaceS) == 200);
  CHECK(p.ask(lock, sha[3], at, kPaceS + 5) == 429);
  CHECK(p.ask(lock, std::string(64, '9'), at, 100) == 404);  // a file's own, not a pack's
  Page live;                                                 // a page that names none
  CHECK(live.open(lock, 2, 0) && live.ask(lock, sha[3], at, 0) == 200);
  CHECK(live.ask(lock, sha[2], at, 0) == 200 && live.ask(lock, sha[1], at, 0) == 429);
  // Two maps an hour from one sender, on however many visits; those it has had stay open to it.
  lock.maps_an_hour = 2;
  for (uint8_t i = 0; i < 3; i++) {
    Page q;
    CHECK(q.open(lock, static_cast<uint8_t>(10 + i), 200, sha[i]));
    CHECK(q.ask(lock, sha[i], at, 200, "10.0.0.1") == (i < 2 ? 200 : 429));
    if (i == 2) CHECK(q.said.find("2 maps") != std::string::npos);
    if (i == 2) CHECK(q.ask(lock, sha[i], at, 200, "10.0.0.2") == 200);
  }
  Page back;
  CHECK(back.open(lock, 20, 300, sha[0]) && back.ask(lock, sha[0], at, 300, "10.0.0.1") == 200);
  Page later;
  CHECK(later.open(lock, 21, 200 + kHourS, sha[2]));
  CHECK(later.ask(lock, sha[2], at, 200 + kHourS, "10.0.0.1") == 200);
  ge::test::clear_dir(dir);
}

TEST(only_a_named_file_is_locked) {
  Lock lock;
  std::string error;
  CHECK(lock.open("", error));
  Answer a;
  a.body = "a page";
  lock.lock(a);
  CHECK(a.body == "a page");
  a.lock = kSha;
  a.code = 404;
  lock.lock(a);
  CHECK(a.body == "a page");
}

TEST(each_file_of_a_pak_is_locked_alone) {
  Lock lock;
  std::string error;
  CHECK(lock.open("", error));
  const std::string other(64, 'd');
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{ge::web::pak_name(kSha), {1, 2, 3}}, {ge::web::pak_name(other), {4}}},
                           &pak, &error));
  Answer a;
  a.body.assign(pak.begin(), pak.end());
  a.locks = {std::string(kSha), other};
  lock.lock(a);
  std::vector<uint8_t> sent(a.body.begin(), a.body.end());
  std::vector<std::span<const uint8_t>> files;
  CHECK_MSG(ge::web::split_pak(sent, a.locks, files, error), error);
  std::vector<uint8_t> one(files[0].begin(), files[0].end());
  ge::net::Key id, named;
  CHECK(ge::web::locked_id(one, id) && ge::web::lock_id(kSha, named) && id == named);
  std::span<uint8_t> plain;
  CHECK(ge::web::open_locked(one, lock.key_of(id), plain) && plain.size() == 3 && plain[2] == 3);
  // A body that is not the pak it says is never sent open.
  a.locks.pop_back();
  lock.lock(a);
  CHECK(a.code == 503 && a.locks.empty());
}
