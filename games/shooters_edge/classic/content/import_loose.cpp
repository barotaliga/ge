// The files of a game's own that go by no number: the ones it keeps loose beside its packs
// (`Profile::loose_files`) and the packs its releases name (`Profile::releases`, "mp_bin.pk3").
// Told from a player's own, and brought into a copy that was taken in before they were known
// (import.hpp `take_missed_files`).
//
// ge:summary A game's files named by its row: matched, and added to a copy taken in earlier
// ge:keywords import loose-files take_missed_files named-packs translation taken-before top-up
// ge:skill classic vfs shooter
// ge:test tests/classic_content_import_test.cpp
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "shooters_edge/classic/content/import.hpp"
#include "shooters_edge/classic/content/import_internal.hpp"

namespace ge::classic::content {

using namespace detail::content_import;

namespace detail::content_import {

bool loose_file(const Profile& game, std::string_view path) {
  return std::find(game.loose_files.begin(), game.loose_files.end(), path) !=
         game.loose_files.end();
}

std::string loose_line(const Profile& game) {
  std::string line;
  for (const std::string_view f : game.loose_files) line += " " + std::string(f);
  return line.empty() ? line : "loose" + line;
}

std::string named_line(const Profile& game) {
  Profile unnamed = game;
  unnamed.releases = {};
  std::string line;
  for (const ReleasePack& r : game.releases)
    if (!game_pack(unnamed, r.name)) line += " " + std::string(r.name);
  return line.empty() ? line : "named" + line;
}

}  // namespace detail::content_import

std::vector<std::string> take_missed_files(const std::string& game_dir, const Profile* game) {
  const fs::path dir = game_dir;
  if (game == nullptr) game = find_profile(dir.filename().string());
  if (game == nullptr) return {};
  const std::string loose = loose_line(*game), named = named_line(*game);
  bool loose_due = !loose.empty(), named_due = !named.empty();
  if (!loose_due && !named_due) return {};
  std::ifstream in(dir / kTakenFile);
  std::string text, source;
  for (std::string line; std::getline(in, line);) {
    if (line == loose) loose_due = false;
    if (line == named) named_due = false;
    if (line.starts_with("source ")) source = line.substr(7);
    if (!line.starts_with("loose ") && !line.starts_with("named ")) text += line + "\n";
  }
  in.close();
  if (!loose_due && !named_due) return {};
  std::error_code ec;
  if (source.empty() || !fs::is_directory(source, ec) || fs::equivalent(source, dir, ec)) return {};
  Tree tree;
  std::string error, prefix;
  if (!open_tree(source, &tree, &error) || find_game(tree, &prefix) != game) return {};
  const std::string base = lower(prefix) + lower(game->base_dir) + "/";
  std::vector<std::string> copied;
  if (!loose.empty()) text += loose + "\n";
  if (!named.empty()) text += named + "\n";
  const std::string names = named + " ";  // " a b ": each name between blanks
  for (const TreeFile& f : tree.files) {
    const std::string l = lower(f.path);
    if (!l.starts_with(base)) continue;
    const std::string name = l.substr(base.size());
    const bool own = loose_file(*game, name)
                         ? loose_due
                         : named_due && name.find(' ') == std::string::npos &&
                               names.find(" " + name + " ") != std::string::npos;
    if (!own) continue;
    const std::string rel = std::string(game->base_dir) + "/" + name;
    // One the player put there by hand stays as it is.
    if (!fs::exists(dir / rel, ec)) {
      std::vector<uint8_t> bytes;
      if (!f.read(&bytes, &error) || !write_whole(dir / rel, bytes, &error)) return copied;
      copied.push_back(rel);
    }
    const uint64_t size = fs::file_size(dir / rel, ec);
    if (!ec) text += "file " + std::to_string(size) + " " + rel + "\n";
  }
  write_whole(dir / kTakenFile,
              std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()), &error);
  return copied;
}

}  // namespace ge::classic::content
