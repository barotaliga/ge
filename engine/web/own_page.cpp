// The visitor's own packs on the page (own_files.hpp's `page_own_files`): out of the browser's own
// storage (OPFS, `own/<game>/`), where the hub's Your files page put them (hub/files_page.hpp),
// read by place. Built only for Emscripten.
//
// ge:summary The visitor's own packs opened from the browser's storage, read a run at a time
// ge:keywords web own-files page_own_files opfs origin-private-file-system file-slice
// ge:skill net
#include <emscripten/emscripten.h>

#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "web/browser.hpp"
#include "web/own_files.hpp"

namespace {

// Opens every pack kept for `Module.geOwnGame`: a malloc'd line each, `<size> <name>`, their files
// in `Module.geOwn` in that order. 0 when there are none, or the browser keeps none.
EM_ASYNC_JS(char*, ge_own_open, (), {
  Module.geOwn = [];
  const lines = [];
  try {
    const root = await navigator.storage.getDirectory();
    const dir = await(await root.getDirectoryHandle("own")).getDirectoryHandle(Module.geOwnGame);
    for
      await(const h of dir.values()) {
        if (h.kind != "file") continue;
        const f = await h.getFile();
        Module.geOwn.push(f);
        lines.push(f.size + " " + h.name);
      }
  } catch (e) {
  }
  if (!lines.length) return 0;
  const t = lines.join(String.fromCharCode(10));
  const n = lengthBytesUTF8(t) + 1;
  const p = _malloc(n);
  stringToUTF8(t, p, n);
  return p;
});

EM_ASYNC_JS(int, ge_own_read, (int file, double at, uint8_t* to, int len), {
  try {
    const b = await Module.geOwn[file].slice(at, at + len).arrayBuffer();
    if (b.byteLength != len) return 0;
    HEAPU8.set(new Uint8Array(b), to);
    return 1;
  } catch (e) {
    return 0;
  }
});

}  // namespace

namespace ge::web {

const vfs::SearchPath& page_own_files() {
  static vfs::SearchPath files;
  static bool opened = false;
  if (opened) return files;
  opened = true;
  char* const p = ge_own_open();
  const std::string text = p != nullptr ? p : "";
  std::free(p);
  struct Kept {
    int file = 0;
    uint64_t size = 0;
  };
  std::map<std::string, Kept> packs;
  std::vector<std::string> names;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    const std::string name = line.substr(std::min(line.find(' ') + 1, line.size()));
    packs[name] = {static_cast<int>(names.size()), std::strtoull(line.c_str(), nullptr, 10)};
    names.push_back(name);
  }
  own_order(names);
  for (const std::string& n : names) {
    const Kept& k = packs[n];
    std::string error;
    const auto read = [file = k.file](uint64_t at, std::span<uint8_t> out) {
      return ge_own_read(file, static_cast<double>(at), out.data(), static_cast<int>(out.size())) !=
             0;
    };
    if (!vfs::add_archive_from(&files, n, read, k.size, "", &error)) say(error);
  }
  return files;
}

}  // namespace ge::web
