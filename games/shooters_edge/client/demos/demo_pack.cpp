// The packed formats' names and the archive pick (demo_pack.hpp).
//
// ge:summary The packed extensions and the document names an archive's pick leaves out
// ge:keywords packed_extension demo_name document readme nfo diz plain_extension
// ge:skill shooter
// ge:test tests/shooters_edge_demo_test.cpp
#include "shooters_edge/client/demos/demo_pack.hpp"

#include <algorithm>

namespace shooters_edge::client {

std::string packed_extension(DemoFormat base, bool voice) {
  if (base == DemoFormat::single) return ".demz";
  if (base == DemoFormat::q2) return ".dm2z";
  if (voice) return voice_extension(base) + "z";
  return base == DemoFormat::multiview ? ".mvdz" : ".qwdz";
}

std::string plain_extension(DemoFormat base) {
  if (base == DemoFormat::single) return ".dem";
  if (base == DemoFormat::multiview) return ".mvd";
  if (base == DemoFormat::q2) return ".dm2";
  if (base == DemoFormat::q2_multiview) return ".mvd2";
  const std::string voice = voice_extension(base);
  return voice.substr(0, voice.size() - 1);
}

std::vector<ge::vfs::FolderEntry> packed_demos(const ge::vfs::SearchPath& files,
                                               std::span<const std::string> extensions) {
  std::vector<ge::vfs::FolderEntry> out;
  for (const ge::vfs::Listed& f : ge::vfs::list(files)) {
    if (files.sources[f.ref.source].kind == ge::vfs::SourceKind::directory) continue;
    const bool ours = std::ranges::any_of(
        extensions, [&](const std::string& e) { return !e.empty() && f.name.ends_with(e); });
    if (!ours) continue;
    ge::vfs::FolderEntry row;
    row.path = std::string(f.name);
    row.name = row.path.substr(row.path.find_last_of('/') + 1);
    row.bytes = static_cast<decltype(row.bytes)>(f.ref.size);
    out.push_back(std::move(row));
  }
  return out;
}

bool demo_name(std::string_view name) {
  std::string n(name);
  for (char& c : n) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  const size_t slash = n.find_last_of('/');
  const std::string base = slash == std::string::npos ? n : n.substr(slash + 1);
  for (const std::string_view doc : {"readme", "license", "licence", "file_id.diz"})
    if (base.starts_with(doc)) return false;
  const size_t dot = base.find_last_of('.');
  if (dot == std::string::npos) return true;
  const std::string_view ext = std::string_view(base).substr(dot);
  for (const std::string_view doc :
       {".txt", ".md",   ".nfo", ".diz", ".htm",    ".html", ".pdf", ".cfg", ".ini",  ".url",
        ".jpg", ".jpeg", ".png", ".gif", ".sha256", ".md5",  ".sig", ".asc", ".json", ".xml"})
    if (ext == doc) return false;
  return true;
}

}  // namespace shooters_edge::client
