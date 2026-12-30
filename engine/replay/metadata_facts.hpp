// A DEMO'S METADATA AS THE LIBRARY'S FACTS: what the demo list and its scoreboard show
// (library_rows.hpp) taken from a `metadata::Demo`, so a game writes one reader of its demos and
// the list, the index and the player tell the same.
//
// The list has one line a recording: of several matches it shows the last that was played to its
// end, or else the last.
//
// ge:summary The demo list's facts taken from a demo's metadata
// ge:keywords demo-metadata recording-facts library scoreboard facts_of shown_match
// ge:skill replay
// ge:test tests/replay_metadata_facts_test.cpp
#pragma once

#include "replay/library_rows.hpp"
#include "replay/metadata.hpp"

namespace ge::replay::metadata {

// The match a line stands for, or null when there is none.
const Match* shown_match(const Demo& demo);

// The reader's half of the facts; the library fills its own (the path, the size).
RecordingFacts facts_of(const Demo& demo);

}  // namespace ge::replay::metadata
