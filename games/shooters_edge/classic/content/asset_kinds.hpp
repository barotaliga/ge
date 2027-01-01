// WHAT A GAME LOADS, KIND BY KIND: its walls, skins, models, weapons in the hand, sounds, music,
// pictures on the screen, skies, sprites, maps and the files beside them, each with the folder it
// lies in, the form a player's own must have and what to mind when one is replaced. An agent asks
// for the table and for the names of one kind instead of guessing at them (`secli files list`).
//
//   for (const FileKind& k : asset_kinds(q2_profile()))  ... k.word  // "sounds"
//   files_of(files, q2_profile(), *find_kind(q2_profile(), "sounds"))  // sound/weapons/...
//
// - A name is of the first kind of the table it fits, so a weapon held in the hand is not counted
//   among the models.
// - A kind of `pictures` is listed by the places a player's picture takes (known_pictures.hpp),
//   every other by its files' own names.
// - `unfit` reads a player's file as the game will: a sound or a model that does not read is
//   refused before it is put in, and a model with fewer frames than the one it stands for, or whose
//   pictures are nowhere, is told.
//
// ge:summary Every kind of file a classic game loads: folder, form, names, and whether a file fits
// ge:keywords asset_kinds asset-table kind_of files_of unfit sounds models skins hud sprites skies
// ge:keywords music videos maps replace-model replace-sound frame-count model-check files-list
// ge:skill classic vfs agent-interface
// ge:test tests/classic_content_asset_kinds_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace ge::classic::content {

struct FileKind {
  std::string_view word;     // as it is asked for: "sounds"
  std::string_view what;     // what it is
  std::string_view starts;   // the places it has, apart by a space: what a name starts with
  std::string_view endings;  // its files' endings, apart by a space
  std::string_view form;     // what a player's own must be
  std::string_view mind;     // what to know when replacing one
  bool pictures = false;
};

std::span<const FileKind> asset_kinds(const Profile& content);
// The kind of that word ("sound" finds "sounds"); nullptr when there is none.
const FileKind* find_kind(const Profile& content, std::string_view word);
// The kind the file or the picture's place `name` is of; nullptr for none of them.
const FileKind* kind_of(const Profile& content, std::string_view name);

// The game's names of the kind, in order.
std::vector<std::string> files_of(const SearchPath& files, const Profile& content,
                                  const FileKind& kind);
// The game's files named `file` in any folder ("sgun1.wav").
std::vector<std::string> places_named(const SearchPath& files, std::string_view file);

// The maps each piece of music plays on, by the place the game asks for it ("music/track06.flac",
// "music/sonic5.wav"): read off every map's own words, so seconds for a whole game.
std::map<std::string, std::vector<std::string>> music_of_maps(const SearchPath& files,
                                                              const Profile& content);

// Why the file cannot stand at `to`, "" when it can. `mind`: what will look wrong though it reads.
std::string unfit(const SearchPath& files, std::string_view to, std::span<const uint8_t> bytes,
                  std::vector<std::string>* mind);
// The pictures a model is painted with, as its file and its skin files name them; empty for a model
// that carries its own.
std::vector<std::string> pictures_of(const SearchPath& files, std::string_view name,
                                     std::span<const uint8_t> bytes);

}  // namespace ge::classic::content
