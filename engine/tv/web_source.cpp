// Where a node finds recordings online (web_source.hpp): an address in one of three forms turned
// into the urls it is read from, which names count as recordings, and the keys they go by.
//
// ge:summary Online recording addresses turned into urls; which names are recordings; their keys
// ge:keywords tv web-recordings online-address archive repository hub-feed file-ending stable-key
// ge:skill net
// ge:test tests/tv_web_source_test.cpp
#include "tv/web_source.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

#include "console/cvar.hpp"
#include "mod/sha256.hpp"
#include "net/http_fetch.hpp"

namespace ge::tv {

namespace {

std::string_view without_trailing_slashes(std::string_view s) {
  while (!s.empty() && s.back() == '/') s.remove_suffix(1);
  return s;
}

std::string_view trimmed(std::string_view s) {
  const auto blank = [](char c) { return c == ' ' || c == '\t'; };
  while (!s.empty() && blank(s.front())) s.remove_prefix(1);
  while (!s.empty() && blank(s.back())) s.remove_suffix(1);
  return s;
}

// Letters, digits and "-._" make up an archive item's id; anything else refuses the address.
bool in_item_id(char c) {
  constexpr std::string_view kMarks = "-._";
  const auto lower = static_cast<char>(c | 0x20);
  const bool alpha = lower >= 'a' && lower <= 'z';
  return alpha || (c >= '0' && c <= '9') || kMarks.find(c) != std::string_view::npos;
}

bool read_hub(std::string_view rest, WebSource& out) {
  const std::string_view bare = without_trailing_slashes(trimmed(rest));
  const bool has_scheme = bare.find("://") != std::string_view::npos;
  const std::string root = (has_scheme ? "" : "http://") + std::string(bare);
  net::HttpUrl parsed;
  const bool site_root = net::read_http_url(root, parsed) && parsed.path == "/";
  if (!site_root) return false;
  out.page = root + "/demos";
  out.listing = root + "/v1/demos?per=500&page=";
  out.files = root + "/";
  out.item = parsed.host;
  out.kind = WebKind::hub;
  return true;
}

constexpr std::string_view kArchiveSite = "https://archive.org/";

bool read_archive(std::string_view rest, WebSource& out) {
  const std::string_view trimmed_rest = without_trailing_slashes(rest);
  const std::string_view id = trimmed_rest.substr(0, trimmed_rest.find('/'));
  const bool usable = !id.empty() && std::ranges::all_of(id, in_item_id);
  if (!usable) return false;
  const std::string_view below = trimmed_rest.substr(std::min(id.size() + 1, trimmed_rest.size()));
  out.path = std::string(below);
  out.item = std::string(id);
  out.kind = WebKind::archive;
  const auto at = [&](std::string_view section) {
    return std::string(kArchiveSite) + std::string(section) + "/" + out.item;
  };
  out.page = at("details");
  out.listing = at("metadata");
  out.files = at("download") + "/";
  return true;
}

// The text up to the next slash, taken off the front of `left` together with that slash.
std::string_view take_piece(std::string_view& left) {
  const size_t cut = left.find('/');
  const std::string_view piece = left.substr(0, cut);
  left = cut == std::string_view::npos ? std::string_view{} : left.substr(cut + 1);
  return piece;
}

// A repository address after its prefix: who owns it, its name, the commit or branch, the folder.
struct RepoAt {
  std::string owner, name, ref = "HEAD", folder;
};

// Owner, then the name (an "@ref" may follow it; ".git" is dropped), then in the page form an
// optional "tree/<ref>", and whatever is left is the folder.
std::optional<RepoAt> read_repo(std::string_view rest, bool page_form) {
  std::string_view left = without_trailing_slashes(rest);
  if (left.find('/') == std::string_view::npos) return std::nullopt;
  RepoAt r;
  r.owner = take_piece(left);
  std::string_view name = take_piece(left);
  const size_t pin = name.find('@');
  if (pin != std::string_view::npos) {
    r.ref = name.substr(pin + 1);
    name = name.substr(0, pin);
  }
  if (name.size() > 4 && name.ends_with(".git")) name.remove_suffix(4);
  r.name = name;
  if (page_form && left.starts_with("tree/")) {
    left.remove_prefix(5);
    r.ref = take_piece(left);
  }
  while (left.starts_with('/')) left.remove_prefix(1);
  r.folder = left;
  const bool whole = !r.owner.empty() && !r.name.empty() && !r.ref.empty();
  return whole ? std::optional<RepoAt>(std::move(r)) : std::nullopt;
}

// `folder` with a slash before it, or nothing when it is empty.
std::string under(const std::string& folder) { return folder.empty() ? "" : "/" + folder; }

bool read_github(std::string_view rest, bool page_form, WebSource& out) {
  std::optional<RepoAt> at = read_repo(rest, page_form);
  if (!at) return false;
  out.kind = WebKind::github;
  out.item = at->owner + "/" + at->name;
  out.page = "https://github.com/" + out.item + "/tree/" + at->ref + under(at->folder);
  out.files =
      "https://raw.githubusercontent.com/" + out.item + "/" + at->ref + under(at->folder) + "/";
  const std::string escaped = at->folder.empty() ? "" : net::url_escape(at->folder) + "/";
  out.listing = "https://api.github.com/repos/" + out.item + "/git/trees/" + at->ref + ":" +
                escaped + "?recursive=1";
  out.owner = std::move(at->owner);
  out.repo = std::move(at->name);
  out.ref = std::move(at->ref);
  out.path = std::move(at->folder);
  return true;
}

enum class Reader : uint8_t { hub, archive, github_short, github_page };

struct Form {
  std::string_view prefix;
  Reader reader;
};

constexpr std::array<Form, 9> kForms{{
    {.prefix = "hub:", .reader = Reader::hub},
    {.prefix = "archive:", .reader = Reader::archive},
    {.prefix = "https://archive.org/details/", .reader = Reader::archive},
    {.prefix = "https://archive.org/download/", .reader = Reader::archive},
    {.prefix = "http://archive.org/details/", .reader = Reader::archive},
    {.prefix = "http://archive.org/download/", .reader = Reader::archive},
    {.prefix = "github:", .reader = Reader::github_short},
    {.prefix = "https://github.com/", .reader = Reader::github_page},
    {.prefix = "http://github.com/", .reader = Reader::github_page},
}};

}  // namespace

bool read_web_source(std::string_view text, WebSource& out) {
  const std::string low = console::lower(text);
  for (const Form& f : kForms) {
    if (!low.starts_with(f.prefix)) continue;
    WebSource s;
    s.name = std::string(text);
    const std::string_view rest = text.substr(f.prefix.size());
    bool ok = false;
    switch (f.reader) {
      case Reader::hub:
        ok = read_hub(rest, s);
        break;
      case Reader::archive:
        ok = read_archive(rest, s);
        break;
      case Reader::github_short:
        ok = read_github(rest, false, s);
        break;
      case Reader::github_page:
        ok = read_github(rest, true, s);
        break;
    }
    if (ok) out = std::move(s);
    return ok;
  }
  return false;
}

std::string file_extension(std::string_view name) {
  const std::string_view leaf = name.substr(name.find_last_of('/') + 1);
  const size_t dot = leaf.find_last_of('.');
  return dot == std::string_view::npos ? std::string{} : console::lower(leaf.substr(dot + 1));
}

bool is_recording(const RecordingKinds& kinds, std::string_view name) {
  const std::string end = file_extension(name);
  return !end.empty() && std::ranges::find(kinds.endings, end) != kinds.endings.end();
}

int bundle_format_of(const RecordingKinds& kinds, std::string_view name) {
  const std::string end = file_extension(name);
  for (size_t i = 0; i < kinds.packed.size() && !end.empty(); ++i) {
    if (kinds.packed[i].ending == end) return static_cast<int>(i);
  }
  return -1;
}

std::string stable_id(std::string_view source_name, std::string_view path) {
  std::string text(source_name);
  text += '\n';
  text += path;
  return mod::sha256_hex(text.data(), text.size());
}

}  // namespace ge::tv
