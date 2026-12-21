// RECORDINGS FROM AN INTERNET ARCHIVE ITEM, read one at a time into memory and never kept on disk,
// for `secli bots train archive:<item>` (bots_train.hpp): a store of thousands of recordings is
// read into training rows without the disk ever holding more than the rows.
//
// - THE INDEX: the item's file list from its metadata (`https://archive.org/metadata/<item>`, a
//   JSON object whose `files` array names each file with its size and SHA-1), kept to the files a
//   training run reads (`archive_wanted`: a QuakeWorld client recording, `.qwd`, or a server's own
//   recording, `.ged`), sorted by name so every run walks them in the same order.
// - ARCHIVES IN THE ITEM: a `.tar` (or a `.zip` over 256 MB) is listed member by member through the
//   archive's own listing page (`.../download/<item>/<archive>/`), so one member is fetched alone
//   and a 17 GB archive of thousands of zipped recordings is read a few at a time.
// - A FILE: fetched whole into memory (`https://archive.org/download/<item>/<name>`, the name's
//   bytes escaped; a member's path after its archive's with its folders escaped too), its SHA-1
//   held to the index's when the index gave one. A zipped recording is unpacked in memory
//   (`recordings_in`: every `.qwd` and `.ged` inside).
// - A FOLDER: `archive:<item>/<folder>` keeps the files under that folder of the item, at any
//   depth, or under that folder inside an archive in the item (`archive_in_folder`).
// - A WEB ADDRESS: `http://...` or `https://...` names a recording, a zip of them, or a web page
//   of links (a folder listing, a demo site's page): the page's links to files a run reads
//   (`page_links_of`, one level, no deeper) are fetched like the rest.
// - THE NETWORK: the proxy from `--proxy`, else the environment's `https_proxy` (`HTTPS_PROXY`);
//   the trusted roots are the system's (or the file `SSL_CERT_FILE` names, net/tls_stream.hpp).
//
// voice: agent (the answers land in secli's output for an agent or an operator)
//
// ge:summary Recordings from an Internet Archive item: the index from its metadata, a file fetched
// ge:keywords internet-archive archive-org metadata download stream recordings index bots-train
// ge:keywords qwd ged sha1 proxy url web-page listing links
// ge:skill agent-interface shooterbots
// ge:test tests/shooters_edge_cli_archive_source_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::cli {

struct ArchiveFile {
  std::string name;  // the path inside the item
  int64_t size = -1;
  std::string sha1;  // lower-case hex ("" when the index gave none)
  // "" a file of the item; else the archive in the item that holds it, `name` its path inside.
  std::string container;
};

// A recording found in a fetched file: the file itself, or each one a zip holds.
struct ArchiveRecording {
  std::string name;
  std::vector<uint8_t> bytes;
};

struct ArchiveNet {
  std::string proxy;    // "" straight
  double stall_s = 60;  // no byte for this long fails a fetch
};

// Whether a training run reads the file `name` (by its extension, any case): a recording that
// keeps its players' commands (`.qwd`, `.ged`) or a zip that may hold one.
bool archive_wanted(std::string_view name);
// An item's metadata (its JSON) read into the files a run reads, sorted by name, and the archives
// to list member by member (`containers`). False with the reason when it is not an item's metadata
// (an unknown item answers `{}`).
bool archive_files_of(std::string_view metadata, std::vector<ArchiveFile>& out,
                      std::vector<std::string>& containers, std::string& error);
// Whether `f` lies in `folder` of its item ("" every file): its path starts with the folder, or
// its archive's does, or its path inside the archive does, or the folder names its archive.
bool archive_in_folder(const ArchiveFile& f, std::string_view folder);
// An archive's listing page read into the members a run reads (sizes kept), sorted by name.
void archive_members_of(std::string_view page, const std::string& container,
                        std::vector<ArchiveFile>& out);
// A file's address inside an item (`container` "" for a file of the item itself).
std::string archive_file_url(const std::string& item, const std::string& name,
                             const std::string& container = {});
// The recordings in fetched bytes: a zip's `.qwd` and `.ged` entries unpacked (each named
// `<name>#<entry>`), else the bytes as the recording `name`. False with the reason for a damaged
// zip.
bool recordings_in(const std::string& name, std::vector<uint8_t> bytes,
                   std::vector<ArchiveRecording>& out, std::string& error);
// Whether `word` is a web address a run fetches (`http://` or `https://`, any case).
bool url_source(std::string_view word);
// Whether fetched bytes are a web page (HTML) rather than a recording or a zip.
bool looks_like_page(const std::vector<uint8_t>& bytes);
// A web page's links to files a run reads (archive_wanted on the link's last path segment, its
// escapes undone), each read against the page's own address `base` (absolute, `//host/...`,
// `/path` and relative links, `.` and `..` folded), without duplicates, sorted.
std::vector<std::string> page_links_of(std::string_view page, const std::string& base);

// The network setup: `proxy` when given, else the environment's.
ArchiveNet archive_net(const std::string& proxy);

// `url` fetched whole into `out`, at most `most` bytes. False with the reason.
bool archive_fetch(const std::string& url, const ArchiveNet& net, size_t most,
                   std::vector<uint8_t>& out, std::string& error);
// The item's index (archive_files_of over its fetched metadata, each archive's members added).
bool archive_index(const std::string& item, const ArchiveNet& net, std::vector<ArchiveFile>& out,
                   std::string& error);
// One file of the index fetched and held to its SHA-1.
bool archive_file(const std::string& item, const ArchiveFile& file, const ArchiveNet& net,
                  std::vector<uint8_t>& out, std::string& error);

}  // namespace shooters_edge::cli
