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
#include "hub/content_files.hpp"
#include "hub/http.hpp"
#include "temp_dir.hpp"
#include "web/file_list.hpp"
#include "web/lock.hpp"

using namespace ge::hub;
namespace gn = ge::net;
namespace gw = ge::web;
namespace fs = std::filesystem;

namespace {

struct Page {
  gn::Key secret{}, mine{}, key{};
  std::string number;
  gw::KeyRing ring;

  bool open(Lock& lock, uint8_t seed, int64_t now) {
    gn::Key s{};
    s[0] = seed;
    secret = gn::box_secret(s);
    mine = gn::box_public(secret);
    Answer a;
    CHECK(lock.answer("/unlock/visit", {gn::key_to_hex(mine), true}, "", now, a));
    gn::Key hub{};
    if (a.code != 200 || !gw::read_visit(a.body, number, hub)) return false;
    key = gw::visit_key(secret, hub, mine, hub);
    return true;
  }
  int ask(Lock& lock, const std::string& of, const std::string& dir, int64_t now) {
    Answer a;
    CHECK(lock.answer(gw::keys_url(number, of), {"", true}, dir, now, a));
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

}  // namespace

TEST(a_locked_file_opens_on_every_visit_and_after_a_restart) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-lock-test";
  ge::test::clear_dir(dir);
  std::string error, kept;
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
    CHECK(one.ask(lock, kSha, "", 100) == 200 && opens(kept, one.ring, "the map"));
    // An hour later that visit is over; a new one's key opens the file the browser kept.
    CHECK(one.ask(lock, kSha, "", 100 + kVisitS) == 401);
    Page two;
    CHECK(two.open(lock, 2, 4000));
    CHECK(two.ask(lock, kSha, "", 4000) == 200 && opens(kept, two.ring, "the map"));
  }
  Lock again;
  CHECK(again.open(dir.string(), error));
  Page later;
  CHECK(later.open(again, 3, 0));
  CHECK(later.ask(again, kSha, "", 0) == 200 && opens(kept, later.ring, "the map"));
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
  CHECK(!lock.answer("/content/x", {}, "", 0, a));
  CHECK(lock.answer("/unlock/visit", {kSha, false}, "", 0, a) && a.code == 403);
  CHECK(lock.answer("/unlock/visit", {"no key", true}, "", 0, a) && a.code == 400);
  CHECK(http_response(a, false).find("Access-Control") == std::string::npos);
  CHECK(lock.visits() == 0);
  HttpRequest r;
  CHECK(http_parse("GET /unlock/visit HTTP/1.1\r\nX-Ge-Visit: abc\r\nSec-Fetch-Site: same-origin"
                   "\r\n\r\n",
                   r) == HttpParse::ok);
  CHECK(r.visitor == "abc" && r.same_origin);
  CHECK(http_parse("GET / HTTP/1.1\r\nSec-Fetch-Site: cross-site\r\n\r\n", r) == HttpParse::ok);
  CHECK(!r.same_origin && r.visitor.empty());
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
