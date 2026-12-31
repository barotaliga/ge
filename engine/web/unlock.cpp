// The page's half of the lock, defined (unlock.hpp). Built only for Emscripten.
//
// ge:summary The page's keys defined: the visit's exchange, jobs polled or waited for, the ring
// ge:keywords web unlock visit key-ring fetch x25519
// ge:skill net
#include "web/unlock.hpp"

#include <emscripten/emscripten.h>

#include <cstdlib>
#include <cstring>
#include <span>
#include <string_view>

#include "net/crypto.hpp"
#include "net/token.hpp"
#include "web/lock.hpp"

namespace {

// A request under way, by number: `Module.geAsks`. With a header, a visit's opening.
EM_JS(int, ge_unlock_ask, (const char* url, const char* visitor), {
  if (!Module.geAsks) Module.geAsks = [];
  const j = {status : 0, bytes : new Uint8Array(0)};
  const v = UTF8ToString(visitor);
  j.over = fetch(UTF8ToString(url), {cache : "no-store", headers : v ? {"X-Ge-Visit" : v} : {}})
               .then(function(r) {
                 return r.arrayBuffer().then(function(b) {
                   j.bytes = new Uint8Array(b);
                   j.status = r.status;
                 });
               })
               .catch(function() { j.status = -1; });
  Module.geAsks.push(j);
  return Module.geAsks.length - 1;
});
// Its status, 0 while it is on its way; its size beside it.
EM_JS(int, ge_unlock_status, (int job, int* size), {
  const j = Module.geAsks[job];
  HEAP32[size >> 2] = j.bytes.length;
  return j.status;
});
EM_JS(void, ge_unlock_take, (int job, uint8_t* to), {
  HEAPU8.set(Module.geAsks[job].bytes, to);
  Module.geAsks[job] = null;
});
EM_ASYNC_JS(void, ge_unlock_wait, (int job), { await Module.geAsks[job].over; });
// What was kept plain before this hub locked its files.
EM_JS(void, ge_unlock_forget_plain, (), {
  if (typeof caches != "undefined") caches.delete("ge-content").catch(function(){});
});
EM_JS(int, ge_unlock_locked, (), { return Module.geLocked ? 1 : 0; });

struct Visit {
  ge::net::Key key{};
  std::string number;  // "": none open
};
Visit g_visit;
ge::web::KeyRing g_ring;
constexpr int kMostTries = 3;  // a visit forgotten between its opening and the ask: once more

}  // namespace

namespace ge::web {

void KeyAsk::start(const std::string& of) {
  of_ = of;
  why_.clear();
  tries_ = 0;
  ask();
}

void KeyAsk::ask() {
  opening_ = g_visit.number.empty();
  if (!opening_) {
    on_ = g_visit.number;
    job_ = ge_unlock_ask(keys_url(g_visit.number, of_).c_str(), "");
    return;
  }
  net::Key seed;
  net::os_random_bytes(seed.data(), seed.size());
  secret_ = net::box_secret(seed);
  open_ = net::box_public(secret_);
  job_ = ge_unlock_ask(visit_url().c_str(), net::key_to_hex(open_).c_str());
}

int KeyAsk::step() {
  if (job_ < 0) return why_.empty() ? 1 : -1;
  int size = 0;
  const int status = ge_unlock_status(job_, &size);
  if (status == 0) return 0;
  std::string text(static_cast<size_t>(size), '\0');
  ge_unlock_take(job_, reinterpret_cast<uint8_t*>(text.data()));
  job_ = -1;
  const auto refuse = [&](const std::string& why) {
    why_ = why;
    return -1;
  };
  if (status < 0) return refuse("the hub did not answer for the files' keys");
  if (opening_) {
    net::Key hub;
    // Another ask may have opened one meanwhile: that one is used, and this one left to end.
    if (g_visit.number.empty()) {
      if (status != 200 || !read_visit(text, g_visit.number, hub))
        return refuse("the hub gives this page no keys: " + text.substr(0, 120));
      g_visit.key = visit_key(secret_, hub, open_, hub);
    }
    ask();
    return 0;
  }
  if (status == 200 && open_keys(text, g_visit.key, on_, g_ring)) return 1;
  if (status == 401 && ++tries_ < kMostTries) {  // the hub has forgotten the visit
    if (g_visit.number == on_) g_visit.number.clear();
    ask();
    return 0;
  }
  if (status == 200 && on_ != g_visit.number && ++tries_ < kMostTries) {  // one has replaced it
    ask();
    return 0;
  }
  return refuse("the hub gave no keys for " + of_.substr(0, 12) + ": " +
                (status == 200 ? "its answer does not open" : text.substr(0, 120)));
}

bool ask_keys(const std::string& of, std::string& error) {
  KeyAsk a;
  a.start(of);
  for (;;) {
    const int s = a.step();
    if (s == 0) {
      ge_unlock_wait(a.job());
      continue;
    }
    if (s < 0) error = a.why();
    return s > 0;
  }
}

bool unlock(uint8_t* data, size_t& at, size_t& size, std::string& error) {
  at = 0;
  LockId id;
  if (!locked_id({data, size}, id)) return true;
  if (g_ring.count(id) == 0 && !ask_keys(net::key_to_hex(id), error)) return false;
  std::span<uint8_t> plain;
  const auto key = g_ring.find(id);
  if (key == g_ring.end() || !open_locked({data, size}, key->second, plain)) {
    error = "a file from the hub does not open with its key; next: load the page again";
    return false;
  }
  at = static_cast<size_t>(plain.data() - data);
  size = plain.size();
  return true;
}

bool unlock(std::vector<uint8_t>& bytes, std::string& error) {
  size_t at = 0, size = bytes.size();
  if (!unlock(bytes.data(), at, size, error)) return false;
  if (at > 0) std::memmove(bytes.data(), bytes.data() + at, size);
  bytes.resize(size);
  return true;
}

const char* browser_store() {
  static const bool locked = [] {
    if (ge_unlock_locked() == 0) return false;
    ge_unlock_forget_plain();
    return true;
  }();
  return locked ? "ge-locked" : "ge-content";
}

std::vector<uint8_t> for_store(const std::string& url, const std::vector<uint8_t>& plain) {
  constexpr size_t kEnd = 4;  // ".zst"
  LockId id;
  if (url.size() < 64 + kEnd || !lock_id(url.substr(url.size() - kEnd - 64, 64), id)) return plain;
  const auto key = g_ring.find(id);
  if (key == g_ring.end()) return plain;
  uint8_t nonce[net::kNonceBytes];
  net::os_random_bytes(nonce, sizeof nonce);
  const std::string locked = lock_file({reinterpret_cast<const char*>(plain.data()), plain.size()},
                                       id, key->second, nonce);
  return {locked.begin(), locked.end()};
}

}  // namespace ge::web
