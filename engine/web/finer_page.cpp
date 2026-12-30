// The browser's side of the finer files' fetch (finer.hpp's `page_finer_io`): promises the page
// runs while the game draws, their results picked up by a poll. Built only for Emscripten.
//
// ge:summary The finer files' fetch in the browser: promises, the store, hashes off the frame
// ge:keywords web finer page_finer_io fetch cache-storage subtle-crypto priority-low promises
// ge:skill net
#include <emscripten/emscripten.h>

#include <cstdlib>

#include "web/browser.hpp"
#include "web/finer.hpp"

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

// `asks`: a line each, `<index> <hub only 0|1> <sha> <url>`. Three at a time, at the lowest
// priority, so the match's own traffic goes first; no more than eight wait to be picked up, so a
// tab in the background does not hold them twice.
EM_JS(void, ge_finer_files, (const char* asks), {
  const j = Module.geFinerJob;
  if (!j) return;
  UTF8ToString(asks).split(String.fromCharCode(10)).forEach(function(l) {
    const w = l.split(" ");
    if (w.length == 4) j.asks.push({index : +w[0], hub : w[1] == "1", sha : w[2], url : w[3]});
  });
  async function one(a) {
    const got = {index : a.index, status : 200, kept : false, checked : false, bytes : null};
    try {
      if (!a.hub && globalThis.isSecureContext && globalThis.caches) {
        const store = await caches.open("ge-content");
        const r = await store.match(a.url);
        if (r) {
          got.bytes = new Uint8Array(await r.arrayBuffer());
          got.kept = true;
        }
      }
    } catch (e) {
      got.bytes = null;
      got.kept = false;
    }
    try {
      if (!got.bytes) {
        const r = await fetch(a.url, {priority : "low", signal : j.stop.signal});
        got.status = r.status;
        got.bytes = new Uint8Array(await r.arrayBuffer());
      }
      if (globalThis.crypto && crypto.subtle) {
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
      if (j.come.length >= 8) {
        await new Promise(function(done) { setTimeout(done, 100); });
        continue;
      }
      await one(j.asks.shift());
    }
    j.at_work--;
  }
  while (j.at_work < 3) {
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

EM_JS(void, ge_finer_keep, (const char* url, const uint8_t* data, int len), {
  if (!globalThis.isSecureContext || !globalThis.caches) return;
  const u = UTF8ToString(url);
  const b = HEAPU8.slice(data, data + len);
  caches.open("ge-content")
      .then(function(s) {
        return s.put(u, new Response(b, {headers : {"Content-Type" : "application/octet-stream"}}));
      })
      .catch(function(){});  // a full store: fetched again next time
});

// Whether the browser's store holds every url (one a line): asked before any is read.
EM_ASYNC_JS(int, ge_finer_all_kept, (const char* urls), {
  try {
    if (!globalThis.isSecureContext || !globalThis.caches) return 0;
    const store = await caches.open("ge-content");
    const list =
        UTF8ToString(urls).split(String.fromCharCode(10)).filter(function(u) { return u; });
    const has = await Promise.all(list.map(function(u) { return store.match(u); }));
    return has.every(function(r) { return r; }) ? 1 : 0;
  } catch (e) {
    return 0;
  }
});
EM_ASYNC_JS(int, ge_finer_kept, (const char* url, uint8_t** out), {
  try {
    const r = await(await caches.open("ge-content")).match(UTF8ToString(url));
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

FinerIo page_finer_io() {
  FinerIo io;
  io.drop = [] { ge_finer_drop(); };
  io.ask_list = [](const std::string& url) {
    ge_finer_drop();
    ge_finer_list(url.c_str());
  };
  io.list_come = [](std::string& text) {
    char* p = nullptr;
    const int status = ge_finer_list_come(&p);
    if (p != nullptr) text = p;
    std::free(p);
    return status;
  };
  io.ask_files = [](const std::vector<FinerAsk>& asks) {
    std::string lines;
    for (const FinerAsk& a : asks)
      lines += std::to_string(a.index) + (a.hub_only ? " 1 " : " 0 ") + a.sha + " " + a.url + "\n";
    ge_finer_files(lines.c_str());
  };
  io.file_come = [](FinerGot& out) {
    int four[4] = {};
    const int size = ge_finer_peek(four);
    if (size < 0) return false;
    out.index = static_cast<size_t>(four[0]);
    out.status = four[1];
    out.from_browser = four[2] != 0;
    out.checked = four[3] != 0;
    out.bytes.resize(static_cast<size_t>(size));
    ge_finer_take(out.bytes.data());
    return true;
  };
  io.keep = [](const std::string& url, const std::vector<uint8_t>& bytes) {
    ge_finer_keep(url.c_str(), bytes.data(), static_cast<int>(bytes.size()));
  };
  io.read_list = [](const std::string& url, std::string& text) {
    std::vector<uint8_t> bytes;
    std::string error;
    if (!fetch_bytes(url, bytes, error)) return false;
    text.assign(bytes.begin(), bytes.end());
    return true;
  };
  io.all_kept = [](const std::vector<std::string>& urls, std::vector<std::vector<uint8_t>>& out) {
    std::string lines;
    for (const std::string& u : urls) lines += u + "\n";
    if (ge_finer_all_kept(lines.c_str()) == 0) return false;
    for (const std::string& u : urls) {
      uint8_t* p = nullptr;
      const int n = ge_finer_kept(u.c_str(), &p);
      if (n < 0) return false;
      out.emplace_back(p, p + n);
      std::free(p);
    }
    return true;
  };
  io.now_s = [] { return emscripten_get_now() / 1000; };
  return io;
}

}  // namespace ge::web
