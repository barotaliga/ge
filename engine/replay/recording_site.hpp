// A SITE WITH RECORDINGS ON THE NET, told by an address a player types, and what the sites of each
// kind answer when asked for their list. Nothing here goes on the net: net_recordings.hpp asks.
//
// THE ADDRESS begins with a word for the kind, and these words stand in players' saved settings:
//
//   hub:<host>[:port]                a community's hub (docs/hub.md), http unless it says https://
//   relay:<host>:<port>              a relay that lists the matches it recorded
//   archive:<item>[/<folder>]        an item of the Internet Archive
//   github:<owner>/<repo>[@<ref>][/<folder>]   a repository
//
// A game may have words of its own for sites that are asked a question (`AskedSiteKind`): one
// too large to list whole is asked for what the player looks for, in his own search words.
//
// An item's own page and a repository's own page are taken as they stand in a web browser, and an
// address with no word is a hub.
//
// THE FILE a recording becomes: `<site>/<folder>/<file>` in the folder the game keeps for them. The
// site is a hub's host, a relay's host and port, the item, or the owner and the repository. The
// folder is the one the recording is in at the site, as one name; an archive's path stands before
// the folders inside it; for a hub it is the server. The file has the site's own name for it; a
// hub's, which has none, is named by when it was played (UTC), mode and map. A second one that
// would get a name taken in the same list has eight digits of its own after it. An archive that
// comes whole (below) is a folder by its own name, with its recordings in it.
//
// AN ARCHIVE AT AN ITEM is looked into where it lies when it is a zip. One that is none, or a zip
// too large to have its directory read, is listed by a page of the site's own, and what is in it
// fetched by itself. What is a zip there cannot be looked into first: it is a row under its own
// name, and its recordings come out when it is here.
//
// ge:summary A site with recordings: its address read, its lists read, each recording's file named
// ge:keywords demo_sources hub relay internet-archive github demo-list net-demos site address
// ge:keywords demo_filenames read_site site_questions read_site_list demos-from-the-net
// ge:keywords tar view-archive read_archive_page
// ge:skill replay net
// ge:test tests/replay_recording_site_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "replay/library_rows.hpp"
#include "vfs/zip.hpp"

namespace ge::replay {

enum class SiteKind : uint8_t { hub, relay, archive, github, own };

struct RecordingSite {
  SiteKind kind = SiteKind::hub;
  std::string words;   // as the setting keeps it, its kind before it
  std::string shown;   // for the player: the same without the kind
  std::string host;    // a hub's or a relay's, with its port
  std::string scheme;  // a hub's, when the address says one: "http" or "https"
  std::string item;    // an item, or "owner/repo"; of a game's own kind, all after its word
  std::string ref;     // a repository's branch, tag or commit; "" its default branch
  std::string folder;  // only what lies in it; "" everything
  std::string keeps;   // the folder its recordings are kept in
  size_t own = 0;      // of a game's own kind: which, in `SiteReading::own`
};

struct SiteReading;
// `typed` as a site; false with `why`, a line for the player. `how`: with the game's own words.
bool read_site(std::string_view typed, RecordingSite& out, std::string& why,
               const SiteReading* how = nullptr);
// The setting parted at its semicolons, empty parts left out.
std::vector<std::string> site_words(std::string_view setting);

// One recording an archive holds. `own` is the reader's: what its listing learnt and its taking
// needs.
struct ArchivedRecording {
  std::string name;  // folders and all
  uint64_t bytes = 0;
  std::array<uint64_t, 4> own{};
};
// A kind of archive read where it lies. Both functions run beside the game, where `from` may wait
// for the net; it answers false when the bytes do not come, and then so do they.
struct ArchiveKind {
  std::string ending;  // ".zip"
  std::function<bool(const vfs::BytesAt& from, uint64_t size, std::vector<ArchivedRecording>& out,
                     std::string& why)>
      list;
  std::function<bool(const vfs::BytesAt& from, uint64_t size, const ArchivedRecording& which,
                     std::vector<uint8_t>& out, std::string& why)>
      take;
};
ArchiveKind zip_archives();

// One request, as a site's kind makes it, and its answer waited for. False with `why`. The headers
// go with that request alone: to no other address a site points on to, and into no line, file or
// error.
using SiteGet = std::function<bool(const std::string& url,
                                   const std::vector<std::pair<std::string, std::string>>& headers,
                                   std::string& body, std::string& why)>;
struct SiteListing;
// A site that is asked for what the player looks for.
struct AskedSiteKind {
  std::string word;  // before its address, its colon with it: "league:"
  // The recordings that answer `words`, the search as the player typed it; an empty list is an
  // answer too. Beside the game. Of `out`, its recordings alone are read.
  std::function<bool(const SiteGet& get, const RecordingSite& site, std::string_view words,
                     SiteListing& out, std::string& why)>
      find;
};
// A site worth adding: its address, and a line for the player.
struct KnownSite {
  std::string words, what;
};

// What a game says of its recordings. Used on several threads at once.
struct SiteReading {
  std::vector<std::string> endings;  // as vfs::named_as takes them
  std::string plays;                 // the game, as a hub names it; "" every one's
  // What a file's name tells of the match, into the reader's fields.
  std::function<void(const std::string& file_name, RecordingFacts& out)> by_name;
  std::vector<ArchiveKind> archives;
  std::vector<AskedSiteKind> own{};
  std::vector<KnownSite> known{};  // offered where a site is added; none is asked before it is
  // The two sites with one address each.
  std::string archive_org = "https://archive.org", github = "https://api.github.com",
              github_files = "https://raw.githubusercontent.com";
};

struct SiteRecording {
  RecordingFacts facts;  // `path` tells it from every other; `name` is the file it becomes
  std::string folder;    // below the site's; "" none
  std::string url;       // of the file, or of the archive it is in
  std::string sha256;    // what it must come to, in lower-case digits; "" not told
  std::string sha1;      //
  bool blob = false;     // `sha1` is of the bytes with a repository's own head before them
  int archive = -1;      // the kind of archive, in `SiteReading::archives`
  uint64_t archive_bytes = 0;
  ArchivedRecording inside;
  // The file is an archive of this kind, and comes whole: it may have several recordings, or none.
  int opens = -1;
  bool slow = false;  // the site makes it while it is waited for: a minute may pass without a byte
};
constexpr int kListedByPage = -1;  // a SiteArchive's kind: `archive_page` lists it
// An archive whose recordings are not known yet.
struct SiteArchive {
  std::string url, path;  // its place at the site
  uint64_t bytes = 0;
  int64_t written_s = 0;
  int kind = 0;
  std::string sha1;
  bool blob = false;
};
struct SiteListing {
  std::vector<SiteRecording> recordings;
  std::vector<SiteArchive> archives;
  std::string next;  // the list's next page; "" that was all
};

// One way to ask a site; the next is tried when one gives no list.
struct SiteQuestion {
  std::string url;
  SiteKind answers = SiteKind::hub;
};
std::vector<SiteQuestion> site_questions(const RecordingSite& site, const SiteReading& how);
// The answer's recordings after those in `out`. False with `why` when it is no list.
bool read_site_list(const RecordingSite& site, const SiteQuestion& asked, std::string_view body,
                    const SiteReading& how, SiteListing& out, std::string& why);
// The page that lists a `kListedByPage` archive, and its recordings after those in `out`. False
// with `why` when it is no such page.
std::string archive_page(const SiteArchive& archive);
bool read_archive_page(const SiteArchive& archive, std::string_view body, const SiteReading& how,
                       SiteListing& out, std::string& why);
// An archive as one row, where its kind is a recording to the game; else nothing.
void add_whole(const SiteArchive& archive, const SiteReading& how, SiteListing& out);
// What `kind` found in `archive`, among the rest.
void add_archived(const SiteArchive& archive, const std::vector<ArchivedRecording>& inside,
                  const SiteReading& how, SiteListing& out);

// The names in a relay's list that `takes` takes: a line is a name, or a digest and a name.
std::vector<std::string> relay_list_names(std::string_view body,
                                          const std::function<bool(std::string_view)>& takes,
                                          size_t most);

// Recordings that would become the same file told apart: the first keeps its name.
void part_names(std::vector<SiteRecording>& all);
// `<site>/<folder>/<file>` of it, with '/' between; of an archive that comes whole, its folder.
std::string kept_at(const RecordingSite& site, const SiteRecording& r);
// A name as a file may have on every system.
std::string file_name_of(std::string_view name);

}  // namespace ge::replay
