// LAB `se-q3-demo`: QUAKE III ARENA'S RECORDINGS READ. Each recording (the scripted one of
// q3/client/q3_demo_script.hpp, and every one `--demo` names or `--pack` holds) is read block by
// block into a client's stream (q3/client/q3_demo_dm68.hpp): its map, its snapshots and how many
// had to be thrown away, its server commands, its length, the digest of everything it held. Every
// message is then WRITTEN AGAIN by our own writers from what the reader holds and compared with
// the bytes in the file: a recording another program made is that program's writer against ours,
// byte for byte, on every game state and snapshot it holds. One kind of message cannot come out
// the same and is counted apart: one whose delta sent a field that changed nothing, because its
// sender's record held what the wire does not carry (a negative zero, bits past the field's
// width), so the reader never learns the two values differed. (A message whose bits end on a
// byte's edge is one byte longer than its bits, a byte nobody wrote: it is left out of the
// comparison.)
//
// The pictures are of the first recording: the bytes of each message and the entities of each
// snapshot along the match's clock, and the recording player's path from above.
//
// The scripted recording's numbers are deterministic; a recording of the player's own is theirs
// (measured).
//
// ge:summary Lab: Quake III Arena recordings read whole, each message written again and compared
// ge:keywords lab se-q3-demo q3 dm_68 recording demo snapshots rewrite byte-for-byte digest pack
// ge:keywords pk3 path-from-above bytes-per-snapshot
// ge:skill net shooter replay labs
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/client/q3_demo_script.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
using ge::core::num::to_fixed;

struct Recording {
  std::string name;
  std::vector<uint8_t> bytes;
};

// What one recording's walk found, beside its facts.
struct Walk {
  cl::Q3DemoFacts facts;
  int rewritten = 0, same = 0;  // messages written again, and how many came out as the file's
  int excused = 0;              // different, and holding a field sent that changed nothing
  int first_different = -1;     // the block of the first that differs with no such field
  std::vector<double> time_s, message_bytes, entities;  // by valid snapshot
  std::vector<double> x, y;                             // the player's place in each
};

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  out.assign(std::istreambuf_iterator<char>(f), {});
  return true;
}

bool is_recording_name(const std::string& name) {
  const size_t dot = name.rfind(".dm_");
  return dot != std::string::npos && name.size() - dot == 6 && name[dot + 4] == '6' &&
         name[dot + 5] >= '6' && name[dot + 5] <= '8';
}

bool walk(const Recording& rec, Walk& out, std::string& error) {
  if (!cl::q3_demo_facts(rec.bytes, out.facts, error)) return false;
  cl::Q3DemoReader d;
  d.file = rec.bytes;
  std::vector<uint8_t> buffer(cn::kQ3MaxMessage);
  for (size_t at = d.at; cl::q3_demo_next(d, error) == cl::Q3DemoRead::message; at = d.at) {
    cn::Q3BitWriter w{buffer};
    if (cn::q3_rewrite_server_message(d.stream, d.news, w)) {
      out.rewritten++;
      const std::span<const uint8_t> file =
          std::span<const uint8_t>(rec.bytes).subspan(at + 8, d.message_bytes);
      // A message's length counts the byte its last bit would fall in: when the bits end on a
      // byte's edge, that last byte was never written, and the file holds whatever the sender's
      // buffer held there.
      if (w.size() == file.size() && std::memcmp(buffer.data(), file.data(), (w.bit + 7) / 8) == 0)
        out.same++;
      else if (d.news.unchanged_sends > 0)
        out.excused++;
      else if (out.first_different < 0)
        out.first_different = d.blocks - 1;
    }
    if (!d.news.snapshot_valid) continue;
    const cn::Q3Snapshot& snap = d.stream.newest;
    out.time_s.push_back((snap.server_time - out.facts.first_time) / 1000.0);
    out.message_bytes.push_back(double(d.message_bytes));
    out.entities.push_back(double(snap.entity_count));
    out.x.push_back(double(snap.player.origin[0]));
    out.y.push_back(double(snap.player.origin[1]));
  }
  return true;
}

void run(gl::Lab& lab) {
  std::string error;
  std::vector<Recording> recordings;
  recordings.push_back({"the scripted recording", cl::write_q3_demo({})});
  for (std::string rest = lab.arg("demo"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string path = rest.substr(0, comma);
    rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
    Recording rec{path.substr(path.find_last_of("/\\") + 1), {}};
    if (!read_whole(path, rec.bytes)) {
      lab.fail("se-q3-demo: " + path + " does not open",
               "next: pass --demo=<a .dm_68 file on this machine>");
      return;
    }
    recordings.push_back(std::move(rec));
  }
  for (std::string rest = lab.arg("pack"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string path = rest.substr(0, comma);
    rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
    std::vector<uint8_t> pack;
    ge::vfs::Zip zip;
    if (!read_whole(path, pack) || !ge::vfs::read_zip(pack, &zip, &error)) {
      lab.fail("se-q3-demo: the pack " + path + " does not read" +
                   (error.empty() ? std::string() : ": " + error),
               "next: pass --pack=<one of the game's .pk3 files>");
      return;
    }
    const std::string pack_name = path.substr(path.find_last_of("/\\") + 1);
    for (const ge::vfs::ZipEntry& entry : zip.entries) {
      if (!is_recording_name(entry.name)) continue;
      Recording rec{pack_name + ": " + entry.name, {}};
      if (!ge::vfs::zip_unpack(pack, entry, &rec.bytes, &error)) {
        lab.fail("se-q3-demo: " + rec.name + " does not unpack: " + error,
                 "next: check the pack against its checksum");
        return;
      }
      recordings.push_back(std::move(rec));
    }
  }
  const bool own = recordings.size() > 1;  // the pictures are of the first of the player's

  gl::LabTable table{"each recording read whole, and each of its messages written again",
                     {"recording", "map", "KB", "messages", "snapshots", "thrown away", "commands",
                      "seconds", "entities a snapshot", "most", "written again", "same bytes",
                      "a field sent unchanged", "other", "cut", "digest"},
                     {}};
  int all_same = 0;
  for (size_t k = 0; k < recordings.size(); k++) {
    const Recording& rec = recordings[k];
    Walk w;
    if (!walk(rec, w, error)) {
      lab.fail("se-q3-demo: " + rec.name + ": " + error,
               "next: run tests/shooters_edge_q3_demo_test.cpp; skill: net");
      return;
    }
    const cl::Q3DemoFacts& f = w.facts;
    const int other = w.rewritten - w.same - w.excused;
    const gl::Det det = k == 0 ? gl::Det::deterministic : gl::Det::measured;
    char digest[20];
    std::snprintf(digest, sizeof digest, "%016llx", static_cast<unsigned long long>(f.digest));
    table.rows.push_back(
        {rec.name, f.map, to_fixed(double(rec.bytes.size()) / 1e3, 1), std::to_string(f.messages),
         std::to_string(f.snapshots), std::to_string(f.unusable), std::to_string(f.commands),
         to_fixed((f.last_time - f.first_time) / 1000.0, 1),
         to_fixed(double(f.entities) / std::max(1, f.snapshots), 1),
         std::to_string(f.most_entities), std::to_string(w.rewritten), std::to_string(w.same),
         std::to_string(w.excused), std::to_string(other), f.cut ? "yes" : "no", digest});
    if (other == 0) all_same++;
    if (other != 0)
      lab.fail("se-q3-demo: " + rec.name + ": " + std::to_string(other) + " of " +
                   std::to_string(w.rewritten) +
                   " messages written again differ from the file's with no field to explain it, "
                   "the first in block " +
                   std::to_string(w.first_different),
               "next: read that block with the reader and the writer side by side "
               "(q3/server/q3_server_message.cpp, q3_delta.cpp); skill: net");
    if (k == 0) {
      lab.metric("script.messages", f.messages, "count");
      lab.metric("script.snapshots", f.snapshots, "count");
      lab.metric("script.bytes", double(rec.bytes.size()), "bytes");
      lab.metric("script.digest-low", double(f.digest & 0xFFFFFFFFu), "bits");
      lab.metric("script.digest-high", double(f.digest >> 32), "bits");
      lab.metric("script.same-bytes", w.same, "count");
    }
    if (k != (own ? 1u : 0u)) continue;

    const std::vector<std::pair<std::string, std::string>> args = {{"demo", lab.arg("demo")},
                                                                   {"pack", lab.arg("pack")}};
    const std::string of = rec.name + " (" + f.map + ")";
    gl::LineChart bytes;
    bytes.frame = {"BYTES A MESSAGE", of, "match time (s)", "bytes"};
    bytes.spikes = false;
    bytes.traces = {{"message bytes", w.time_s, w.message_bytes}};
    lab.shot({"bytes", bytes.frame.title,
              "Each snapshot's message as it lies in the recording, along the match's clock. "
              "A spike is a moment when much is new at once: the first snapshot, a new start "
              "somewhere else in the level, a fight coming into view.",
              "a band of small deltas with a few tall messages, never a row of tall ones", args},
             gl::to_picture(gl::line_chart(bytes).plot), det);
    gl::LineChart ents;
    ents.frame = {"ENTITIES A SNAPSHOT", of, "match time (s)", "entities"};
    ents.spikes = false;
    ents.traces = {{"entities in the snapshot", w.time_s, w.entities}};
    lab.shot({"entities", ents.frame.title,
              "How many entities each snapshot holds once its delta is applied: what the "
              "recording player could see at that moment.",
              "a count that moves by a few between snapshots, never a jump to nothing", args},
             gl::to_picture(gl::line_chart(ents).plot), det);
    gl::LineChart path;
    path.frame = {"THE PLAYER'S PATH FROM ABOVE", of, "x (units)", "y (units)"};
    path.frame.height = 720;
    path.points = true;
    path.spikes = false;
    path.traces = {{"the recording player's origin, each snapshot", w.x, w.y}};
    lab.shot({"path", path.frame.title,
              "The recording player's place in every snapshot, seen from above: the shape of the "
              "level's floors as the player ran them.",
              "unbroken runs of dots (a broken run is a death and a new start)", args},
             gl::to_picture(gl::line_chart(path).plot), det);
  }
  lab.table(table, own ? gl::Det::measured : gl::Det::deterministic);
  lab.metric("recordings", double(recordings.size()), "count",
             own ? gl::Det::measured : gl::Det::deterministic);
  lab.metric("recordings-all-same", all_same, "count",
             own ? gl::Det::measured : gl::Det::deterministic);
}

const gl::LabSpec kSpec{
    "se-q3-demo",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/q3 (the server messages' reader and writers, the recording's reader): "
    "Quake III Arena recordings read whole and written again",
    "net",
    "Does a Quake III Arena recording read whole into its snapshots, and do our writers make the "
    "same bytes for every message it holds?",
    {
        {"demo", "", "recordings to read too (comma-separated paths to .dm_68 files)"},
        {"pack", "", "packs whose recordings to read too (comma-separated paths to .pk3 files)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
