// engine/web/lock.hpp: a file locked and opened, what is refused, a visit's key on both ends, the
// keys sent on it, and what a browser kept opened by a later visit.
//
// ge:summary Test: the lock on the hub's content: seal, open, refusals, a visit's keys
// ge:keywords test web lock encrypted content key visit second-visit
// ge:skill net testing
#include "web/lock.hpp"

#include <string>
#include <vector>

#include "check.hpp"

namespace gw = ge::web;
namespace gn = ge::net;

namespace {

gn::Key key_of(uint8_t v) {
  gn::Key k{};
  k.fill(v);
  return k;
}

const uint8_t kNonce[gn::kNonceBytes] = {1, 2, 3};

std::vector<uint8_t> block(const std::string& s) { return {s.begin(), s.end()}; }

std::string text(std::span<const uint8_t> b) { return {b.begin(), b.end()}; }

// The two ends of a visit with the hub's secret `hub`.
struct Visit {
  gn::Key page = gn::box_secret(key_of(7)), page_public = gn::box_public(page);
  gn::Key hub, key;
  std::string number = std::string(gw::kVisitNumber, 'a');

  explicit Visit(uint8_t seed) : hub(gn::box_secret(key_of(seed))) {
    std::string back;
    gn::Key hub_public;
    CHECK(gw::read_visit(gw::write_visit(number, gn::box_public(hub)), back, hub_public));
    CHECK(back == number);
    key = gw::visit_key(page, hub_public, page_public, hub_public);
    CHECK(key == gw::visit_key(hub, page_public, page_public, hub_public));
  }
};

}  // namespace

TEST(a_locked_file_shows_nothing_and_opens_with_its_key) {
  gw::LockId id;
  CHECK(gw::lock_id(std::string(64, 'c'), id));
  const std::string plain = "PACK the walls of the tower",
                    locked = gw::lock_file(plain, id, key_of(9), kNonce);
  CHECK(locked.size() == plain.size() + gw::kLockBytes);
  CHECK(locked.find("PACK") == std::string::npos && locked.find("tower") == std::string::npos);
  std::vector<uint8_t> b = block(locked);
  gw::LockId said;
  CHECK(gw::locked_id(b, said) && said == id);
  std::span<uint8_t> out;
  CHECK(!gw::open_locked(b, key_of(8), out));  // another file's key: nothing changed
  CHECK(gw::open_locked(b, key_of(9), out) && text(out) == plain);
  // A byte of the file or of its id changed.
  for (const size_t at : {size_t{10}, locked.size() - 1}) {
    b = block(locked);
    b[at] ^= 1;
    CHECK(!gw::open_locked(b, key_of(9), out));
  }
  CHECK(!gw::locked_id(block("PACK"), said) && !gw::locked_id(block(plain + locked), said));
  CHECK(!gw::lock_id("abc", id) && !gw::lock_id(std::string(64, 'g'), id));
}

TEST(what_a_browser_kept_opens_with_the_next_visits_keys) {
  gw::LockId id;
  CHECK(gw::lock_id(std::string(64, 'c'), id));
  const std::string kept = gw::lock_file("a wall", id, key_of(9), kNonce);
  const std::vector<std::pair<gw::LockId, gn::Key>> keys = {{id, key_of(9)}};
  std::string first;
  for (const uint8_t seed : {uint8_t{1}, uint8_t{2}}) {
    const Visit v(seed);
    gw::KeyRing ring;
    const std::string sent = gw::seal_keys(keys, v.key, v.number, kNonce);
    CHECK(sent != first);
    // The first visit's answer opens nothing on the second.
    if (!first.empty()) CHECK(!gw::open_keys(first, v.key, v.number, ring) && ring.empty());
    first = sent;
    CHECK(gw::open_keys(sent, v.key, v.number, ring) && ring.size() == 1);
    CHECK(!gw::open_keys(sent, v.key, std::string(gw::kVisitNumber, 'b'), ring));
    std::vector<uint8_t> b = block(kept);
    std::span<uint8_t> out;
    CHECK(gw::open_locked(b, ring.at(id), out) && text(out) == "a wall");
  }
  std::string number;
  gn::Key pub;
  CHECK(!gw::read_visit("ge-visit 1 abc", number, pub) && !gw::read_visit("", number, pub));
  CHECK(gw::keys_url("12", "ab.files") == "/unlock/12/ab.files");
}
