// See packing_fetch.hpp.
//
// ge:summary The files a packed recording needs: each address tried, checked by SHA-256, put away
// ge:keywords packing-fetch packing_fetch_step packing_question add_packing_cvars sha256 sources
// ge:skill shooter net
// ge:test tests/shooters_edge_packing_fetch_test.cpp
#include "shooters_edge/client/demos/packing_fetch.hpp"

#include <algorithm>
#include <string>

#include "assets/sha256.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace gn = ge::net;

namespace {

// Far over any of these archives, far under what would hurt.
constexpr size_t kMostBytes = size_t{16} << 20;
// What fits beside a game's plaque.
constexpr size_t kLineChars = 28;

std::vector<std::string> split(std::string_view text) {
  std::vector<std::string> out;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find(' ', at), text.size());
    if (end > at) out.emplace_back(text.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

// What is wrong with the answer of the address tried now; "" when its files are in place.
std::string took(PackingFetch& f) {
  if (f.http.state != gn::HttpState::done) return f.http.error;
  if (f.http.status != 200) return gn::http_status_text(f.http.status);
  if (ge::assets::sha256_hex(f.http.body) != f.files->sha256)
    return std::string("what it gives is not ") + f.files->what + "'s own archive";
  std::string error;
  return f.files->take(f.http.body, f.where, error) ? std::string() : error;
}

}  // namespace

void packing_fetch_start(PackingFetch& f, const PackingFiles& files, std::string_view sources,
                         const std::string& proxy, double now_s) {
  f = PackingFetch{};
  f.files = &files;
  f.sources = split(sources.empty() ? std::string_view(files.sources) : sources);
  f.options.proxy = proxy;
  f.options.most_bytes = kMostBytes;
  f.options.stall_s = 8;
  if (f.sources.empty())
    f.error = std::string(files.setting) + " names no address";
  else
    gn::http_start(f.http, f.sources.front(), f.options, now_s);
}

bool packing_fetch_step(PackingFetch& f, double now_s) {
  if (!f.where.empty() || f.at >= f.sources.size()) return true;
  if (!gn::http_step(f.http, now_s)) return false;
  const std::string why = took(f);
  if (why.empty()) {
    f.error.clear();
    return true;
  }
  gn::HttpUrl url;
  const bool named = gn::read_http_url(f.sources[f.at], url);
  f.error += (f.error.empty() ? "" : "; ") + (named ? url.host : f.sources[f.at]) + ": " + why;
  if (++f.at >= f.sources.size()) return true;
  gn::http_start(f.http, f.sources[f.at], f.options, now_s);
  return false;
}

// The pages' lines are short: a game's letters are large, and its plaque stands beside them.
menu::Question packing_question(const PackingFiles& files) {
  const std::string what = files.what;
  return {.title = "Download " + what + "?",
          .lines = {"This recording was packed by", what + ", an old program, and",
                    "needs two of its files.", "", "They are fetched once, from", "a web archive."},
          .answers = {{"yes", "Yes, download"}, {"no", "No"}},
          .back = "no"};
}

menu::Question packing_by_hand(const PackingFiles& files, const std::string& folder) {
  menu::Question q{
      .title = std::string("Copy ") + files.what + "'s files",
      .lines = {"They could not be downloaded", "just now. To play this, put", "", files.files, "",
                std::string("from ") + files.version, "in this folder:", ""},
      .answers = {{"yes", "Play it now"}, {"no", "Close"}},
      .back = "no"};
  // The folder in as many lines as it takes, broken at its slashes.
  std::string line;
  for (size_t at = 0; at < folder.size();) {
    const size_t end = std::min(folder.find_first_of("/\\", at), folder.size() - 1) + 1;
    if (!line.empty() && line.size() + (end - at) > kLineChars) {
      q.lines.push_back(line);
      line.clear();
    }
    line += folder.substr(at, end - at);
    at = end;
  }
  q.lines.push_back(line);
  return q;
}

void add_packing_cvars(ge::console::Cvars& cvars) {
  for (const ClientModule* m : client_modules())
    for (const DemoPacking& p : m->packings) {
      if (p.files == nullptr) continue;
      const std::string help = std::string("Where the game downloads ") + p.files->what +
                               ", when a recording packed by it needs its files and you say yes.";
      cvars.add({.name = p.files->setting,
                 .fallback = p.files->sources,
                 .flags = ge::console::kArchive,
                 .help = help,
                 .kind = ge::console::CvarKind::text,
                 .values = "web addresses of its own archive, a space between; each is tried "
                           "when the one before it fails"});
    }
}

}  // namespace shooters_edge::client
