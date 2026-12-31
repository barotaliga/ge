// WHAT LIES BESIDE A DEMO AND TELLS OF IT, so DEMOS need not play it through: its own metadata file
// (`duel.mvd.json`), else an entry of a folder's index (`demos.json`, in the demo's folder or one
// above it). docs/demo-metadata/README.md is the standard of both.
//
// Either is believed only about these very bytes: its SHA-256 is the file's, or, in an index, the
// file's size and time are as they were. An entry that was read in part, or names no game this
// build plays, is passed over. A demo that describes itself is not asked about here: that is
// believed first (client/demos/demo_facts.cpp).
//
// An index is read once and kept while its file stays as it is, whichever thread asks.
//
// ge:summary The metadata file beside a demo, or its folder's index, read for the DEMOS list
// ge:keywords demo-beside facts_beside sidecar folder-index metadata-beside
// ge:keywords beside_number demo-metadata
// ge:skill replay classic
// ge:test tests/shooters_edge_demo_library_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>

#include "replay/library_rows.hpp"

namespace shooters_edge::client {

// By the file's size and time alone, before it is opened: an index's entry that is as the file is.
std::optional<ge::replay::RecordingFacts> facts_beside(const std::filesystem::path& demo);
// By the file's own `bytes`: the file beside it, else an index's entry.
std::optional<ge::replay::RecordingFacts> facts_beside(const std::filesystem::path& demo,
                                                       std::span<const uint8_t> bytes);
// A number for what could be read there now (`RecordingLibrary::set_beside`): the same until one of
// the files comes, goes or is written. 0: nothing, or a replay file, which tells its own.
uint64_t beside_number(const std::string& demo);

}  // namespace shooters_edge::client
