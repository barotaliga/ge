// A content pack's files fetched by hash, defined (fetch_files.hpp). Built only for Emscripten.
//
// ge:summary A pack's files fetched by hash defined: the browser's store, the check, the pack
// ge:keywords web fetch_listed cache-storage caches by-hash
// ge:skill net
#include "web/fetch_files.hpp"

#include <emscripten/emscripten.h>

#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "mod/sha256.hpp"
#include "vfs/search.hpp"
#include "vfs/unpack.hpp"
#include "vfs/write_archive.hpp"
#include "web/browser.hpp"
#include "web/file_list.hpp"
#include "web/file_pak.hpp"
#include "web/finer.hpp"
#include "web/unlock.hpp"

namespace {

using ge::web::browser_store;
using ge::web::unlock;

// The URLs (one a line) the browser's store holds, read from it (`browser_store()`, a secure
// page's Cache Storage; nothing elsewhere), or with `hub` fetched from the hub six at a time. 0
// with one malloc'd block: each URL's 1 (its body follows: 4 bytes of length, little-endian, then
// the bytes) or 0 (not had), in order; the HTTP status of the first fetch that failed; -1 when one
// did not answer. With a label the status line counts the parts fetched.
EM_ASYNC_JS(
    int, ge_web_take_files,
    (const char* urls, int hub, uint8_t** out, int* len, const char* label, const char* kept_in), {
      const list = UTF8ToString(urls).split("\n").filter(function(u) { return u.length > 0; });
      const said = UTF8ToString(label);
      const line = document.getElementById("viewer-status");
      let store = null;
      try {
        if (!hub && globalThis.isSecureContext && globalThis.caches)
          store = await caches.open(UTF8ToString(kept_in));
      } catch (e) {
        store = null;
      }
      const bodies = new Array(list.length);
      let done = 0, failed = 0, next = 0;
      async function one(i) {
        const url = list[i];
        if (!hub) {
          if (!store) return;
          try {
            const r = await store.match(url);
            if (r) bodies[i] = new Uint8Array(await r.arrayBuffer());
          } catch (e) {
          }
          return;
        }
        let got;
        try {
          got = await fetch(url);
        } catch (e) {
          failed = failed || -1;
          return;
        }
        if (!got.ok) {
          failed = failed || got.status;
          return;
        }
        bodies[i] = new Uint8Array(await got.arrayBuffer());
        done++;
        if (said && line)
          line.textContent =
              said + " " + done + " of " + list.length + (list.length > 1 ? " parts" : " part");
      }
      async function worker() {
        while (!failed && next < list.length) await one(next++);
      }
      const workers = [];
      for (let w = 0; w < 6; w++) workers.push(worker());
      await Promise.all(workers);
      if (failed) return failed;
      let total = 0;
      for (const b of bodies) total += b ? 5 + b.length : 1;
      const p = _malloc(total || 1);
      let at = p;
      for (const b of bodies) {
        HEAPU8[at] = b ? 1 : 0;
        at++;
        if (!b) continue;
        HEAPU8[at] = b.length & 255;
        HEAPU8[at + 1] = (b.length >> 8) & 255;
        HEAPU8[at + 2] = (b.length >> 16) & 255;
        HEAPU8[at + 3] = (b.length >>> 24) & 255;
        HEAPU8.set(b, at + 4);
        at += 4 + b.length;
      }
      HEAPU32[out >> 2] = p;
      HEAP32[len >> 2] = total;
      return 0;
    });

// A checked file kept in the browser's store under its URL, for the next visit.
EM_ASYNC_JS(void, ge_web_keep_file,
            (const char* url, const uint8_t* data, int len, const char* kept_in), {
              try {
                if (!globalThis.isSecureContext || !globalThis.caches) return;
                const store = await caches.open(UTF8ToString(kept_in));
                const b = HEAPU8.slice(data, data + len);
                await store.put(
                    UTF8ToString(url),
                    new Response(b, {headers : {"Content-Type" : "application/octet-stream"}}));
              } catch (e) {
              }
            });

// What the visitor has to do, on the status line from here on in place of all the game says of it.
EM_JS(void, ge_web_instead, (const char* text), {
  Module.geInstead = UTF8ToString(text);
  const line = document.getElementById("viewer-status");
  if (line) line.textContent = Module.geInstead;
  const busy = document.querySelector("#viewer-bar + .run");
  if (busy) busy.style.display = "none";
});

// `ms` waited, `text` on the status line the while ("": the line left alone).
EM_ASYNC_JS(void, ge_web_wait, (const char* text, int ms), {
  const said = UTF8ToString(text);
  const line = document.getElementById("viewer-status");
  if (said && line) line.textContent = said;
  await new Promise(function(done) { setTimeout(done, ms); });
});

// A name as the visitor's packs are asked for it.
std::string folded(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

constexpr int kPollMs = 1000;
constexpr int kMostPolls = 600;  // a map is waited for ten minutes at most
constexpr int kQuietPolls = 60;  // ... and one minute with nothing new come

using Got = std::vector<std::optional<std::vector<uint8_t>>>;

// `urls` taken from the store (a file each) or the hub (a pak each), one entry each (none when not
// had).
bool take(const std::string& urls, size_t count, bool hub, Got& out, std::string& error,
          const std::string& progress) {
  uint8_t* data = nullptr;
  int len = 0;
  const int status =
      ge_web_take_files(urls.c_str(), hub ? 1 : 0, &data, &len, progress.c_str(), browser_store());
  if (status != 0) {
    error = status < 0 ? "the hub did not answer for a file"
                       : "the hub answered " + std::to_string(status) + " for a file";
    return false;
  }
  out.assign(count, std::nullopt);
  const size_t size = static_cast<size_t>(len);
  size_t at = 0;
  for (size_t i = 0; i < count && at < size; i++) {
    if (data[at++] == 0) continue;
    uint32_t n = 0;
    if (at + 4 <= size) std::memcpy(&n, data + at, 4);  // little-endian, as wasm is
    if (at + 4 + n > size) break;
    out[i].emplace(data + at + 4, data + at + 4 + n);
    at += 4 + n;
    // One the browser kept that does not open is fetched again; one from the hub is refused.
    if (!unlock(*out[i], error)) {
      if (hub) {
        std::free(data);
        return false;
      }
      out[i].reset();
    }
  }
  std::free(data);
  return true;
}

}  // namespace

namespace ge::web {

bool fetch_listed(const std::string& list_url, FileStore& store, std::vector<uint8_t>& pak,
                  size_t& files, std::string& error, const std::string& progress) {
  pak.clear();
  files = 0;
  std::vector<uint8_t> text;
  if (!fetch_bytes(list_url, text, error)) return false;
  // The hub is fetching the map itself: asked again until the list is there.
  ListWait wait;
  uint64_t come = 0;
  for (int polls = 0, quiet = 0;
       read_list_wait({reinterpret_cast<const char*>(text.data()), text.size()}, wait); polls++) {
    quiet = wait.bytes > come ? 0 : quiet + 1;
    come = wait.bytes;
    if (polls >= kMostPolls || quiet > kQuietPolls) {
      error = "the hub is still fetching the map" +
              (wait.source.empty() ? std::string() : " from " + wait.source) +
              " and nothing more has come";
      return false;
    }
    std::string said = progress;
    if (!said.empty() && !wait.source.empty()) said += " from " + wait.source;
    if (!said.empty() && wait.bytes > 0) {
      said += " " + std::to_string(wait.bytes / 1024);
      if (wait.total > 0) said += " of " + std::to_string(wait.total / 1024);
      said += " kB";
    }
    ge_web_wait(said.c_str(), kPollMs);
    if (!fetch_bytes(list_url, text, error)) return false;
  }
  FileList list;
  if (!read_file_list({reinterpret_cast<const char*>(text.data()), text.size()}, list, error)) {
    error = list_url + ": " + error;
    return false;
  }
  store.pack = list.pack;
  // The visitor's own copy of the game first (web/own_files.hpp).
  const vfs::SearchPath& own = page_own_files();
  std::vector<NamedFile> named;
  std::set<std::string> own_names;
  if (list.free && !take_own(own, store.own_walk, list, store.held, named, own_names, error)) {
    ge_web_instead(error.c_str());
    return false;
  }
  for (const auto& [name, bytes] : named) {
    store.held.insert(own_held(name));
    store.from_own += bytes.size();
  }
  std::vector<const ListedFile*> want;
  std::string urls;
  for (const ListedFile& f : list.files) {
    if (store.held.count(f.sha) != 0 || own_names.count(folded(f.name)) != 0) continue;
    std::vector<uint8_t> copy;
    if (!list.free && own_copy(own, f, copy)) {
      store.held.insert(f.sha);
      store.from_own += copy.size();
      named.emplace_back(f.name, std::move(copy));
      continue;
    }
    want.push_back(&f);
    urls += file_url(f.sha) + "\n";
  }
  const auto pack = [&] {
    files = named.size();
    return named.empty() || vfs::write_archive(named, &pak, &error);
  };
  if (want.empty()) return pack();
  // Every key at once, on a hub that locks its files; else each would be asked for alone.
  if (std::string_view(browser_store()) == "ge-locked" && !ask_keys(list.pack + ".files", error))
    return false;

  // What the browser kept, checked; a copy that is not its hash's is fetched again.
  Got kept;
  if (!take(urls, want.size(), false, kept, error, "")) return false;
  std::vector<std::vector<uint8_t>> bytes(want.size());
  std::vector<size_t> lack;
  uint64_t lack_bytes = 0, all_bytes = 0;
  for (size_t i = 0; i < want.size(); i++) {
    all_bytes += want[i]->bytes;
    if (kept[i] && is(*want[i], *kept[i])) {
      store.from_browser += kept[i]->size();
      bytes[i] = std::move(*kept[i]);
    } else {
      lack.push_back(i);
      lack_bytes += want[i]->bytes;
    }
  }

  // The rest from the hub: the whole pack when it lacks most of it (one pack packs smaller than
  // its files one by one), else only the files it lacks, in paks (web/file_pak.hpp).
  if (!lack.empty() && !list.pack.empty() && lack_bytes * 2 > all_bytes) {
    std::vector<uint8_t> packed;
    if (!fetch_bytes(pack_url(list.pack), packed, error, progress)) return false;
    store.from_hub += packed.size();
    // Its zstd layer alone: a pack with long paths is a zip (vfs::write_archive), read as it is.
    std::vector<uint8_t> plain;
    ge::vfs::SearchPath held;
    std::string why;
    if (!ge::vfs::unpack_layer(packed, plain, why) ||
        !ge::vfs::add_archive(&held, "pack", std::move(plain), "", &why)) {
      error = "the pack " + list.pack.substr(0, 12) + " does not read: " + why;
      return false;
    }
    for (size_t i : lack) {
      const ge::vfs::FileRef* f = ge::vfs::find(held, want[i]->name);
      if (f != nullptr) ge::vfs::read(held, *f, &bytes[i], &why);  // checked by its hash below
    }
  } else if (!lack.empty()) {
    std::vector<ListedFile> listed;  // as `want`, which a part names by place
    for (const ListedFile* f : want) listed.push_back(*f);
    const std::vector<PakAsk> paks = pak_asks(listed, lack);
    std::string lack_urls;
    for (const PakAsk& p : paks) lack_urls += p.url + "\n";
    Got got;
    if (!take(lack_urls, paks.size(), true, got, error, progress)) return false;
    for (size_t k = 0; k < paks.size(); k++) {
      std::vector<std::span<const uint8_t>> sent;
      if (!got[k]) continue;
      if (!split_pak(*got[k], paks[k].shas, sent, error)) return false;
      store.from_hub += got[k]->size();
      for (size_t n = 0; n < sent.size(); n++) {
        std::vector<uint8_t> one(sent[n].begin(), sent[n].end());
        const size_t i = paks[k].files[n];
        if (!unlock(one, error)) return false;
        plain_file(*want[i], std::move(one), bytes[i]);  // checked by its hash below
      }
      got[k].reset();
    }
  }
  for (size_t i : lack) {
    const ListedFile& f = *want[i];
    if (!is(f, bytes[i])) {
      error = f.name + " (" + f.sha.substr(0, 12) + ") from the hub is not the file its hash names";
      return false;
    }
    const std::string url = file_url(f.sha);
    const std::vector<uint8_t> keep = for_store(url, bytes[i]);
    ge_web_keep_file(url.c_str(), keep.data(), static_cast<int>(keep.size()), browser_store());
  }

  for (size_t i = 0; i < want.size(); i++) {
    store.held.insert(want[i]->sha);
    named.emplace_back(want[i]->name, std::move(bytes[i]));
  }
  store.fetched += lack.size();
  return pack();
}

}  // namespace ge::web
