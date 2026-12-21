// Recordings from an Internet Archive item: the index, a file fetched whole (archive_source.hpp).
//
// voice: agent
//
// ge:summary archive_files_of over an item's metadata, an archive's members; a blocking HTTP GET
// ge:keywords internet-archive metadata files download sha1 proxy tar zip members url links
// ge:skill agent-interface shooterbots
// ge:test tests/shooters_edge_cli_archive_source_test.cpp
#include "shooters_edge/cli/archive_source.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <utility>

#include "core/json_read.hpp"
#include "net/http_fetch.hpp"
#include "net/sha1.hpp"
#include "vfs/zip.hpp"

namespace shooters_edge::cli {

namespace {

namespace gn = ge::net;

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

bool ends_with(std::string_view s, std::string_view tail) {
  return s.size() >= tail.size() && s.substr(s.size() - tail.size()) == tail;
}

double seconds_now() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string hex_of(const std::array<uint8_t, 20>& d) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  for (uint8_t b : d) {
    out += kHex[b >> 4];
    out += kHex[b & 15];
  }
  return out;
}

bool is_recording(std::string_view name) {
  const std::string n = lower(name);
  return ends_with(n, ".qwd") || ends_with(n, ".ged");
}

// The listing page's names are HTML text: the five escapes it uses turned back.
std::string unescape_html(std::string_view s) {
  static constexpr std::pair<std::string_view, char> kEscapes[] = {
      {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&#039;", '\''}};
  std::string out;
  for (size_t i = 0; i < s.size();) {
    bool done = false;
    for (const auto& [code, ch] : kEscapes)
      if (s.substr(i, code.size()) == code) {
        out += ch;
        i += code.size();
        done = true;
        break;
      }
    if (!done) out += s[i++];
  }
  return out;
}

constexpr int64_t kWholeZipMost = int64_t{256} << 20;  // a bigger zip is listed, not fetched

}  // namespace

bool archive_wanted(std::string_view name) {
  return is_recording(name) || ends_with(lower(name), ".zip");
}

bool archive_files_of(std::string_view metadata, std::vector<ArchiveFile>& out,
                      std::vector<std::string>& containers, std::string& error) {
  out.clear();
  containers.clear();
  ge::core::FlatJson json;
  if (!ge::core::read_flat(metadata, json, error, true)) {
    error = "the item's metadata is not JSON (" + error + ")";
    return false;
  }
  if (json.count("files.0.name") == 0) {
    error = "the item lists no files: there is no such item, or it is dark or empty";
    return false;
  }
  for (int i = 0;; ++i) {
    const std::string at = "files." + std::to_string(i) + ".";
    const auto name = json.find(at + "name");
    if (name == json.end()) break;
    ArchiveFile f;
    f.name = name->second.text;
    if (const auto size = json.find(at + "size"); size != json.end())
      f.size = std::atoll(size->second.text.c_str());
    const std::string n = lower(f.name);
    if (ends_with(n, ".tar") || (ends_with(n, ".zip") && f.size > kWholeZipMost)) {
      containers.push_back(f.name);
      continue;
    }
    if (!archive_wanted(f.name)) continue;
    if (const auto sha = json.find(at + "sha1"); sha != json.end())
      f.sha1 = lower(sha->second.text);
    out.push_back(std::move(f));
  }
  std::sort(out.begin(), out.end(),
            [](const ArchiveFile& a, const ArchiveFile& b) { return a.name < b.name; });
  return true;
}

bool archive_in_folder(const ArchiveFile& f, std::string_view folder) {
  while (!folder.empty() && folder.back() == '/') folder.remove_suffix(1);
  if (folder.empty()) return true;
  const std::string dir = std::string(folder) + "/";
  const auto under = [&](const std::string& path) { return path.rfind(dir, 0) == 0; };
  if (f.container.empty()) return under(f.name);
  return f.container == folder || under(f.container) || under(f.name);
}

void archive_members_of(std::string_view page, const std::string& container,
                        std::vector<ArchiveFile>& out) {
  // Each member is a row: <a href="//archive.org/download/<item>/<archive>/<path>">path</a> and,
  // later in the row, <td id="size">bytes.
  const std::string link = "/" + gn::url_escape(container) + "/";
  std::vector<ArchiveFile> found;
  for (size_t at = page.find("<a href=\""); at != std::string_view::npos;
       at = page.find("<a href=\"", at + 1)) {
    const size_t href_end = page.find('"', at + 9);
    if (href_end == std::string_view::npos) break;
    if (page.substr(at + 9, href_end - at - 9).find(link) == std::string_view::npos) continue;
    const size_t text = page.find('>', href_end), text_end = page.find("</a>", href_end);
    if (text == std::string_view::npos || text_end == std::string_view::npos) break;
    ArchiveFile f;
    f.name = unescape_html(page.substr(text + 1, text_end - text - 1));
    f.container = container;
    const size_t row_end = page.find("<tr", text_end);
    const size_t size = page.find("id=\"size\">", text_end);
    if (size != std::string_view::npos && size < row_end)
      f.size = std::atoll(std::string(page.substr(size + 10, 20)).c_str());
    if (archive_wanted(f.name)) found.push_back(std::move(f));
  }
  std::sort(found.begin(), found.end(),
            [](const ArchiveFile& a, const ArchiveFile& b) { return a.name < b.name; });
  for (ArchiveFile& f : found) out.push_back(std::move(f));
}

std::string archive_file_url(const std::string& item, const std::string& name,
                             const std::string& container) {
  const std::string base = "https://archive.org/download/" + gn::url_escape(item) + "/";
  if (container.empty()) return base + gn::url_escape(name);
  std::string member;  // the archive's listing names a member with its folders escaped
  for (const char c : gn::url_escape(name))
    member += c == '/' ? std::string("%2F") : std::string(1, c);
  return base + gn::url_escape(container) + "/" + member;
}

bool recordings_in(const std::string& name, std::vector<uint8_t> bytes,
                   std::vector<ArchiveRecording>& out, std::string& error) {
  out.clear();
  const bool zip =
      bytes.size() >= 4 && bytes[0] == 'P' && bytes[1] == 'K' && bytes[2] == 3 && bytes[3] == 4;
  if (!zip) {
    out.push_back({name, std::move(bytes)});
    return true;
  }
  ge::vfs::Zip z;
  if (!ge::vfs::read_zip(bytes, &z, &error)) {
    error = name + ": " + error;
    return false;
  }
  for (const ge::vfs::ZipEntry& e : z.entries) {
    if (!is_recording(e.name)) continue;
    ArchiveRecording r;
    r.name = name + "#" + e.name;
    if (!ge::vfs::zip_unpack(bytes, e, &r.bytes, &error)) {
      error = std::string(r.name).append(": ").append(error);
      return false;
    }
    out.push_back(std::move(r));
  }
  return true;
}

namespace {

// A link's `%XX` escapes undone (a bad escape kept as it is).
std::string unescape_url(std::string_view s) {
  // Each "%hh" pair read as one byte by from_chars; a '%' not followed by two hex digits stays.
  std::string out;
  out.reserve(s.size());
  while (!s.empty()) {
    const size_t mark = s.find('%');
    out.append(s.substr(0, mark));
    if (mark == std::string_view::npos) break;
    unsigned byte = 0;
    const std::string_view pair = s.substr(mark + 1, 2);
    const auto [end, fault] = std::from_chars(pair.data(), pair.data() + pair.size(), byte, 16);
    if (pair.size() == 2 && fault == std::errc{} && end == pair.data() + 2) {
      out.push_back(static_cast<char>(byte));
      s.remove_prefix(mark + 3);
    } else {
      out.push_back('%');
      s.remove_prefix(mark + 1);
    }
  }
  return out;
}

// A path's `.` and `..` segments folded away (the leading `/` kept, never climbing above it).
std::string fold_dots(std::string_view path) {
  std::vector<std::string_view> kept;
  size_t at = 1;
  while (at <= path.size()) {
    size_t end = path.find('/', at);
    if (end == std::string_view::npos) end = path.size();
    const std::string_view part = path.substr(at, end - at);
    const bool last = end == path.size();
    if (part == "..") {
      if (!kept.empty()) kept.pop_back();
      if (last) kept.emplace_back();
    } else if (part == ".") {
      if (last) kept.emplace_back();
    } else {
      kept.push_back(part);
    }
    at = end + 1;
  }
  std::string out;
  for (const std::string_view k : kept) out.append("/").append(k);
  return out.empty() ? "/" : out;
}

// `link` read against the page's address `base`; "" for a link a run never follows (another
// scheme, an anchor alone).
std::string resolve_link(std::string link, const std::string& base) {
  if (const size_t hash = link.find('#'); hash != std::string::npos) link.resize(hash);
  if (link.empty()) return {};
  const size_t scheme_end = base.find("://");
  if (scheme_end == std::string::npos) return {};
  const size_t host_end = std::min(base.find_first_of("/?#", scheme_end + 3), base.size());
  const std::string origin = base.substr(0, host_end);
  if (link.find("://") != std::string::npos) {
    if (!url_source(link)) return {};
  } else if (link.rfind("//", 0) == 0) {
    link = base.substr(0, scheme_end + 1) + link;
  } else if (link[0] == '/') {
    link = origin + link;
  } else if (link.find(':') != std::string::npos && link.find(':') < link.find('/')) {
    return {};  // mailto:, javascript: and the like
  } else {
    std::string dir = base.substr(host_end);
    dir.resize(std::min(dir.find_first_of("?#"), dir.size()));
    dir.resize(dir.rfind('/') == std::string::npos ? 0 : dir.rfind('/') + 1);
    link = origin + (dir.empty() ? "/" : dir) + link;
  }
  // The path's dots folded; the host and the query left as they are.
  const size_t from = link.find("://") + 3;
  const size_t path_at = std::min(link.find('/', from), link.size());
  const size_t query_at = std::min(link.find('?', path_at), link.size());
  if (path_at == link.size()) return link + "/";
  return link.substr(0, path_at) + fold_dots(link.substr(path_at, query_at - path_at)) +
         link.substr(query_at);
}

}  // namespace

bool url_source(std::string_view word) {
  const std::string w = lower(word.substr(0, 8));
  return w.rfind("http://", 0) == 0 || w.rfind("https://", 0) == 0;
}

bool looks_like_page(const std::vector<uint8_t>& bytes) {
  size_t at = 0;
  while (at < bytes.size() &&
         (bytes[at] == ' ' || bytes[at] == '\t' || bytes[at] == '\r' || bytes[at] == '\n' ||
          bytes[at] == 0xEF || bytes[at] == 0xBB || bytes[at] == 0xBF))
    at++;
  if (at >= bytes.size() || bytes[at] != '<') return false;
  const std::string head = lower(std::string_view(reinterpret_cast<const char*>(bytes.data()) + at,
                                                  std::min<size_t>(bytes.size() - at, 4096)));
  return head.find("<!doctype html") != std::string::npos ||
         head.find("<html") != std::string::npos || head.find("<a ") != std::string::npos;
}

std::vector<std::string> page_links_of(std::string_view page, const std::string& base) {
  std::vector<std::string> out;
  const std::string text = lower(page);
  for (size_t at = text.find("href="); at != std::string::npos; at = text.find("href=", at + 5)) {
    size_t from = at + 5, to;
    if (from < page.size() && (page[from] == '"' || page[from] == '\'')) {
      to = page.find(page[from], from + 1);
      from++;
    } else {
      to = page.find_first_of(" \t\r\n>", from);
    }
    if (to == std::string_view::npos) break;
    const std::string url = resolve_link(unescape_html(page.substr(from, to - from)), base);
    if (url.empty()) continue;
    const size_t path_at = url.find('/', url.find("://") + 3);
    const std::string path = url.substr(path_at, url.find('?', path_at) - path_at);
    if (archive_wanted(unescape_url(path.substr(path.rfind('/') + 1)))) out.push_back(url);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

ArchiveNet archive_net(const std::string& proxy) {
  ArchiveNet n;
  n.proxy = proxy;
  if (n.proxy.empty())
    for (const char* var : {"https_proxy", "HTTPS_PROXY"})
      if (const char* v = std::getenv(var); v != nullptr && *v != 0) {
        n.proxy = v;
        break;
      }
  return n;
}

bool archive_fetch(const std::string& url, const ArchiveNet& net, size_t most,
                   std::vector<uint8_t>& out, std::string& error) {
  gn::HttpOptions o;
  o.user_agent = "secli-bots-train";
  o.proxy = net.proxy;
  o.stall_s = net.stall_s;
  o.most_bytes = most;
  gn::HttpFetch f;
  gn::http_start(f, url, o, seconds_now());
  while (!gn::http_step(f, seconds_now()))
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  if (f.state == gn::HttpState::failed) {
    error = url + ": " + f.error;
    return false;
  }
  if (f.status != 200) {
    error = url + ": " + gn::http_status_text(f.status);
    return false;
  }
  out = std::move(f.body);
  return true;
}

bool archive_index(const std::string& item, const ArchiveNet& net, std::vector<ArchiveFile>& out,
                   std::string& error) {
  std::vector<uint8_t> body;
  if (!archive_fetch("https://archive.org/metadata/" + gn::url_escape(item), net, size_t{64} << 20,
                     body, error))
    return false;
  std::vector<std::string> containers;
  if (!archive_files_of(std::string_view(reinterpret_cast<const char*>(body.data()), body.size()),
                        out, containers, error)) {
    error = item + ": " + error;
    return false;
  }
  for (const std::string& c : containers) {
    if (!archive_fetch(archive_file_url(item, c) + "/", net, size_t{256} << 20, body, error))
      return false;
    archive_members_of(std::string_view(reinterpret_cast<const char*>(body.data()), body.size()), c,
                       out);
  }
  return true;
}

bool archive_file(const std::string& item, const ArchiveFile& file, const ArchiveNet& net,
                  std::vector<uint8_t>& out, std::string& error) {
  const size_t most = file.size > 0 ? static_cast<size_t>(file.size) + 1 : size_t{1} << 30;
  const std::string url = archive_file_url(item, file.name, file.container);
  if (!archive_fetch(url, net, most, out, error)) return false;
  if (!file.sha1.empty() && hex_of(gn::sha1(out)) != file.sha1) {
    error = url + ": its SHA-1 is not the index's (a damaged fetch)";
    return false;
  }
  return true;
}

}  // namespace shooters_edge::cli
