// The browser's side of the finer files' fetch (finer.hpp's `page_finer_io`): promises the page
// runs while the game draws, their results picked up by a poll. Built only for Emscripten.
//
// ge:summary The finer files' fetch in the browser: promises, the store, hashes off the frame
// ge:keywords web finer page_finer_io fetch cache-storage subtle-crypto priority-low promises
// ge:skill net
#include <emscripten/emscripten.h>

#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "web/browser.hpp"
#include "web/finer.hpp"
#include "web/unlock.hpp"

namespace {

// The job in hand: `Module.geFinerJob`. Dropping it leaves its promises to end unheard.
EM_JS(void, ge_finer_drop, (), {
  const j = Module.geFinerJob;
  if (j) {
    j.over = true;
    j.stop.abort();
  }
  Module.geFinerJob = null;
});

EM_JS(void, ge_finer_list, (const char* url), {
  const j = {over : false, status : 0, text : "", asks : [], come : [], at_work : 0};
  j.stop = new AbortController();
  Module.geFinerJob = j;
  fetch(UTF8ToString(url), {cache : "no-store", signal : j.stop.signal})
      .then(function(r) {
        return r.text().then(function(t) {
          j.text = t;
          j.status = r.status;
        });
      })
      .catch(function() { j.status = -1; });
});

// 0 while it is coming; else the status, with the text malloc'd.
EM_JS(int, ge_finer_list_come, (char** out), {
  const j = Module.geFinerJob;
  if (!j) return -1;
  if (!j.status) return 0;
  const n = lengthBytesUTF8(j.text) + 1;
  const p = _malloc(n);
  stringToUTF8(j.text, p, n);
  HEAPU32[out >> 2] = p;
  return j.status;
});

// `asks`: a line each, `<index> <sha> <url>` of a file looked for in the browser's store, or with
// `pak` `<index> - <url>` of a pak asked of the hub. Three at a time, at the lowest priority, so
// the match's own traffic goes first; no more than eight files or two paks wait to be picked up, so
// a tab in the background does not hold them twice.
EM_JS(void, ge_finer_ask, (const char* asks, int pak, const char* kept_in), {
  const j = Module.geFinerJob;
  if (!j) return;
  const kept = UTF8ToString(kept_in);
  UTF8ToString(asks).split(String.fromCharCode(10)).forEach(function(l) {
    const w = l.split(" ");
    if (w.length == 3) j.asks.push({index : +w[0], pak : pak, sha : w[1], url : w[2]});
  });
  async function one(a) {
    const got = {index : a.index, status : 200, kept : !a.pak, checked : false, bytes : null};
    try {
      if (!a.pak && globalThis.isSecureContext && globalThis.caches) {
        const store = await caches.open(kept);
        const r = await store.match(a.url);
        if (r) got.bytes = new Uint8Array(await r.arrayBuffer());
      }
    } catch (e) {
      got.bytes = null;
    }
    if (!a.pak && !got.bytes) {
      got.status = 404;
      got.bytes = new Uint8Array(0);
      if (!j.over) j.come.push(got);
      return;
    }
    try {
      if (a.pak) {
        const r = await fetch(a.url, {priority : "low", signal : j.stop.signal});
        got.status = r.status;
        got.bytes = new Uint8Array(await r.arrayBuffer());
      }
      if (!a.pak && globalThis.crypto && crypto.subtle) {
        const d = new Uint8Array(await crypto.subtle.digest("SHA-256", got.bytes));
        let hex = "";
        for (const b of d) hex += (b < 16 ? "0" : "") + b.toString(16);
        got.checked = hex == a.sha;
      }
    } catch (e) {
      got.status = -1;
      got.bytes = new Uint8Array(0);
    }
    if (!j.over) j.come.push(got);
  }
  async function worker() {
    while (!j.over && j.asks.length) {
      if (j.come.length >= (j.asks[0].pak ? 2 : 8)) {
        await new Promise(function(done) { setTimeout(done, 100); });
        continue;
      }
      await one(j.asks.shift());
    }
    j.at_work--;
  }
  // No more than there are asks: one with nothing to do ends at once, and would be started again
  // for ever.
  for (let k = Math.min(3 - j.at_work, j.asks.length); k > 0; k--) {
    j.at_work++;
    worker();
  }
});

// The size of the next file that came, -1 none; its index, status and flags beside it.
EM_JS(int, ge_finer_peek, (int* four), {
  const j = Module.geFinerJob;
  if (!j || !j.come.length) return -1;
  const g = j.come[0];
  HEAP32[four >> 2] = g.index;
  HEAP32[(four >> 2) + 1] = g.status;
  HEAP32[(four >> 2) + 2] = g.kept ? 1 : 0;
  HEAP32[(four >> 2) + 3] = g.checked ? 1 : 0;
  return g.bytes.length;
});
EM_JS(void, ge_finer_take, (uint8_t * to),
      { HEAPU8.set(Module.geFinerJob.come.shift().bytes, to); });

EM_JS(void, ge_finer_keep, (const char* url, const uint8_t* data, int len, const char* kept_in), {
  if (!globalThis.isSecureContext || !globalThis.caches) return;
  const u = UTF8ToString(url);
  const b = HEAPU8.slice(data, data + len);
  caches.open(UTF8ToString(kept_in))
      .then(function(s) {
        return s.put(u, new Response(b, {headers : {"Content-Type" : "application/octet-stream"}}));
      })
      .catch(function(){});  // a full store: fetched again next time
});

// Whether the browser's store holds every url (one a line): asked before any is read.
EM_ASYNC_JS(int, ge_finer_all_kept, (const char* urls, const char* kept_in), {
  try {
    if (!globalThis.isSecureContext || !globalThis.caches) return 0;
    const store = await caches.open(UTF8ToString(kept_in));
    const list =
        UTF8ToString(urls).split(String.fromCharCode(10)).filter(function(u) { return u; });
    const has = await Promise.all(list.map(function(u) { return store.match(u); }));
    return has.every(function(r) { return r; }) ? 1 : 0;
  } catch (e) {
    return 0;
  }
});
EM_ASYNC_JS(int, ge_finer_kept, (const char* url, uint8_t** out, const char* kept_in), {
  try {
    const r = await(await caches.open(UTF8ToString(kept_in))).match(UTF8ToString(url));
    if (!r) return -1;
    const b = new Uint8Array(await r.arrayBuffer());
    const p = _malloc(b.length || 1);
    HEAPU8.set(b, p);
    HEAPU32[out >> 2] = p;
    return b.length;
  } catch (e) {
    return -1;
  }
});

}  // namespace

namespace ge::web {

namespace {

bool locks() { return std::string_view(browser_store()) == "ge-locked"; }
// `/content/<sha>.finer` -> `<sha>.finer`.
std::string list_name(const std::string& url) { return url.substr(url.rfind('/') + 1); }

}  // namespace

FinerIo page_finer_io() {
  FinerIo io;
  io.drop = [] { ge_finer_drop(); };
  // On a hub that locks its files the list's keys are fetched with it: it has come when both have.
  struct Listing {
    std::string url, text;
    int status = 0;  // the list's, once it is here and its keys are not
    KeyAsk keys;
  };
  const auto at = std::make_shared<Listing>();
  io.ask_list = [at](const std::string& url) {
    *at = {};
    at->url = url;
    ge_finer_drop();
    ge_finer_list(url.c_str());
  };
  io.list_come = [at](std::string& text) {
    if (at->status != 0) {
      const int come = at->keys.step();
      if (come == 0) return 0;
      text = std::move(at->text);
      return come > 0 ? at->status : -1;
    }
    char* p = nullptr;
    const int status = ge_finer_list_come(&p);
    if (p != nullptr) text = p;
    std::free(p);
    if (status == 200 && locks()) {
      at->text = std::move(text);
      at->status = status;
      at->keys.start(list_name(at->url));
      return 0;
    }
    return status;
  };
  io.ask_browser = [](const std::vector<FinerAsk>& asks) {
    std::string lines;
    for (const FinerAsk& a : asks)
      lines += std::to_string(a.index) + " " + a.sha + " " + a.url + "\n";
    ge_finer_ask(lines.c_str(), 0, browser_store());
  };
  io.ask_paks = [](const std::vector<std::string>& urls) {
    std::string lines;
    for (size_t i = 0; i < urls.size(); i++) lines += std::to_string(i) + " - " + urls[i] + "\n";
    ge_finer_ask(lines.c_str(), 1, browser_store());
  };
  // One that does not open stays as it is, and is not the file its hash names.
  io.open = [](std::vector<uint8_t>& bytes) {
    std::string why;
    unlock(bytes, why);
  };
  io.come = [](FinerGot& out) {
    int four[4] = {};
    const int size = ge_finer_peek(four);
    if (size < 0) return false;
    out.index = static_cast<size_t>(four[0]);
    out.status = four[1];
    out.from_browser = four[2] != 0;
    out.checked = four[3] != 0;
    out.bytes.resize(static_cast<size_t>(size));
    ge_finer_take(out.bytes.data());
    std::string why;
    if (out.from_browser && out.status == 200) unlock(out.bytes, why);
    return true;
  };
  io.keep = [](const std::string& url, const std::vector<uint8_t>& bytes) {
    const std::vector<uint8_t> keep = for_store(url, bytes);
    ge_finer_keep(url.c_str(), keep.data(), static_cast<int>(keep.size()), browser_store());
  };
  io.read_list = [](const std::string& url, std::string& text) {
    std::vector<uint8_t> bytes;
    std::string error;
    if (!fetch_bytes(url, bytes, error)) return false;
    text.assign(bytes.begin(), bytes.end());
    ListWait wait;  // the hub is making the first: there is no list, and no keys of one
    if (text.empty() || read_list_wait(text, wait)) return false;
    return !locks() || ask_keys(list_name(url), error);
  };
  io.all_kept = [](const std::vector<std::string>& urls, std::vector<std::vector<uint8_t>>& out) {
    std::string lines;
    for (const std::string& u : urls) lines += u + "\n";
    if (ge_finer_all_kept(lines.c_str(), browser_store()) == 0) return false;
    for (const std::string& u : urls) {
      uint8_t* p = nullptr;
      const int n = ge_finer_kept(u.c_str(), &p, browser_store());
      if (n < 0) return false;
      out.emplace_back(p, p + n);
      std::free(p);
      std::string why;
      if (!unlock(out.back(), why)) return false;
    }
    return true;
  };
  io.now_s = [] { return emscripten_get_now() / 1000; };
  return io;
}

}  // namespace ge::web
