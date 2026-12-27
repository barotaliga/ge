// LAB `stream`: A CAPTURE SENT TO A VIDEO SERVICE (engine/broadcast), tried against the lab's own
// ingest and nothing else. A pretend camera's pictures and sound go out over a pretend line that
// follows a schedule, and the ingest at its far end says what came: every picture or not, how late
// a viewer saw each, how far the bitrate stepped down when the line narrowed and how long it took
// to come back. The same schedule without the control is run beside it, which is what the control
// is worth. Then a cut line, a wrong key and a service that repeats the key in its refusal.
//
// Last, THE WHOLE PATH FOR REAL (`measured`): a stream over TCP and TLS to the ingest on this
// machine's loopback, its socket read slowly for a while.
//
// THE KEY IS LOOKED FOR IN EVERYTHING THE LAB SAYS: its metrics, tables, notes, failures and
// files. Finding it fails the lab. Everything but the loopback run is on one simulated clock, so
// the lab is a determinism test too.
//
// ge:summary Lab: a stream to the lab's own ingest through a narrowed, a cut line; the key hidden
// ge:keywords lab stream broadcast rtmp ingest narrow bitrate queue reconnect stream-key secret flv
// ge:skill replay net labs
// ge:test tests/broadcast_stream_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "broadcast/ingest_server.hpp"
#include "broadcast/stream.hpp"
#include "broadcast/trial.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"

namespace {

namespace gl = ge::lab;
namespace gb = ge::broadcast;

// Random enough that nothing else says it by chance; it opens nothing anywhere.
constexpr std::string_view kKey = "lab-key-7Qm2xV-not-a-real-one";

std::string fmt(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

std::string mbit(int64_t bits) { return fmt(static_cast<double>(bits) / 1e6, 2); }

struct Case {
  std::string name;
  gb::TrialOptions o;
};

gl::Trace trace_of(const std::string& label, const gb::TrialResult& r, int64_t gb::TrialRow::*value,
                   double scale) {
  gl::Trace t;
  t.label = label;
  t.x.reserve(r.rows.size());
  t.y.reserve(r.rows.size());
  for (const gb::TrialRow& row : r.rows) {
    t.x.push_back(static_cast<double>(row.ms) / 1000.0);
    t.y.push_back(static_cast<double>(row.*value) * scale);
  }
  return t;
}

// When the bitrate was back at 95 % of the setting after `from_ms`, seconds later; -1: never.
double back_after(const gb::TrialResult& r, int64_t from_ms, int64_t most) {
  for (const gb::TrialRow& row : r.rows) {
    if (row.ms > from_ms && row.bitrate >= most * 95 / 100) {
      return static_cast<double>(row.ms - from_ms) / 1000.0;
    }
  }
  return -1;
}

// A stream over loopback TCP and TLS for `seconds`, its middle third read slowly.
void loopback(gl::Lab& lab, double seconds) {
  gb::IngestRules rules;
  rules.key = gb::StreamKey(kKey);
  gb::IngestServer server;
  std::string error;
  if (!server.open(rules, true, error)) {
    lab.fail("the ingest did not listen on 127.0.0.1: " + error,
             "next: run make test T=broadcast_stream; skill: net.");
    return;
  }
  gb::StreamOptions o;
  o.to = server.address();
  o.key = rules.key;
  o.bitrate.most = 8'000'000;
  o.bitrate.sound = 0;
  ge::capture::VideoTrack v;
  v.codec = "V_MPEG4/ISO/AVC";
  v.width = 1280;
  v.height = 720;
  v.codec_private = {1, 0x64, 0, 0x1f, 0xff, 0xe0, 0};
  o.tracks.video = v;
  ge::net::TlsOptions trust;
  trust.ca_pem = server.certificate();
  gb::Stream s;
  if (!s.open(o, [&] { return std::make_unique<gb::TcpLink>(trust); }, error)) {
    lab.fail("the loopback stream did not open: " + error,
             "next: run make test T=broadcast_stream; skill: replay.");
    return;
  }
  const auto length = static_cast<int64_t>(seconds * 1000);
  const auto begin = std::chrono::steady_clock::now();
  std::vector<uint8_t> packet;
  int64_t given = 0, low = INT64_MAX;
  int64_t live_at = -1;
  for (;;) {
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - begin)
                            .count();
    if (s.over() || now > length + 15'000) break;
    if (live_at < 0 && s.state() == gb::StreamState::kLive) live_at = now;
    const int64_t t = live_at < 0 ? -1 : now - live_at;
    if (t >= length) s.finish();
    while (t >= 0 && t < length && given * 1000 / 60 <= t) {
      packet.assign(static_cast<size_t>(s.bitrate() / 8 / 60), static_cast<uint8_t>(given));
      s.video(now, given % 120 == 0, packet);
      given++;
    }
    s.step(now);
    // About 2 Mbit/s while the line is slow.
    const bool slow = t > length / 3 && t < length * 2 / 3;
    server.step(now, slow ? size_t{500} : SIZE_MAX);
    low = std::min(low, s.bitrate());
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  const auto came = static_cast<int64_t>(server.record().pictures.size());
  lab.metric("loopback.lowest-mbit", static_cast<double>(low) / 1e6, "Mbit/s", gl::Det::measured);
  lab.metric("loopback.queue-ms-max", static_cast<double>(s.stats().queue_ms_max), "ms",
             gl::Det::measured);
  lab.metric("loopback.pictures-missing", static_cast<double>(given - came), "pictures",
             gl::Det::measured);
  if (came != given || !server.record().goodbye) {
    lab.fail("over TLS on loopback " + std::to_string(came) + " of " + std::to_string(given) +
                 " pictures arrived (" + s.why() + ")",
             "next: run make test T=broadcast_stream and read Stream::feed; skill: replay.");
  }
}

// Everything the lab has said and kept, looked through for the key.
int key_seen(const gl::Lab& lab, std::string& where) {
  int seen = 0;
  const auto look = [&](std::string_view text, const char* in) {
    // The key without its first letters too: a piece of it is as bad.
    if (text.find(kKey.substr(4, 10)) == std::string_view::npos) return;
    where = in;
    seen++;
  };
  for (const gl::LabTable& t : lab.tables()) {
    for (const auto& row : t.rows) {
      for (const std::string& cell : row) look(cell, "a table");
    }
  }
  for (const std::string& n : lab.notes()) look(n, "a note");
  for (const std::string& f : lab.failures()) look(f, "a failure");
  for (const std::string& l : lab.ledger()) look(l, "the digest's ledger");
  for (const gl::Lab::File& f : lab.files()) {
    look({reinterpret_cast<const char*>(f.bytes.data()), f.bytes.size()}, "a file");
  }
  return seen;
}

void run(gl::Lab& lab) {
  gb::TrialOptions base;
  base.seconds = static_cast<int64_t>(lab.arg_num("seconds"));
  base.bitrate = static_cast<int64_t>(lab.arg_num("bitrate")) * 1000;
  base.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  base.key = gb::StreamKey(kKey);
  base.rules.key = base.key;
  const auto wide = static_cast<int64_t>(lab.arg_num("line")) * 1000;
  const auto narrow = static_cast<int64_t>(lab.arg_num("narrow")) * 1000;
  const int64_t third = base.seconds * 1000 / 4;
  std::vector<Case> cases;
  cases.push_back({"a wide line", base});
  cases.back().o.line = {{0, wide}};
  cases.push_back({"narrowed", base});
  cases.back().o.line = {{0, wide}, {third, narrow}, {2 * third, wide}};
  cases.push_back({"narrowed, no control", cases.back().o});
  cases.back().o.steady = true;
  cases.push_back({"cut and back", base});
  cases.back().o.line = {{0, wide}, {third, 0}, {third + 5000, wide}};
  cases.push_back({"a wrong key", base});
  cases.back().o.line = {{0, wide}};
  cases.back().o.rules.key = gb::StreamKey("another");
  cases.push_back({"refused, the key repeated", base});
  cases.back().o.line = {{0, wide}};
  cases.back().o.rules.refuse = true;

  gl::LabTable table{"each line, a stream of " + std::to_string(base.seconds) + " s",
                     {"line", "ended", "given", "arrived", "dropped", "latest ms", "at the end ms",
                      "lowest Mbit/s", "back after s", "connections", "said"},
                     {}};
  std::vector<gb::TrialResult> results;
  results.reserve(cases.size());
  for (const Case& c : cases) {
    results.push_back(gb::run_trial(c.o));
    const gb::TrialResult& r = results.back();
    int64_t low = r.stats.bitrate;
    for (const gb::TrialRow& row : r.rows) low = std::min(low, row.bitrate);
    const double back = back_after(r, 2 * third, base.bitrate);
    table.rows.push_back({c.name, r.state == gb::StreamState::kEnded ? "in order" : "refused",
                          std::to_string(r.given), std::to_string(r.record.pictures.size()),
                          std::to_string(r.stats.dropped_pictures), std::to_string(r.late_ms_max),
                          std::to_string(r.late_ms_end), mbit(low), back < 0 ? "-" : fmt(back, 0),
                          std::to_string(r.record.connections), r.why.empty() ? "-" : r.why});
  }
  lab.table(table);
  const gb::TrialResult& narrowed = results[1];
  const auto missing = narrowed.given - static_cast<int64_t>(narrowed.record.pictures.size());
  lab.metric("narrowed.pictures-missing", static_cast<double>(missing), "pictures");
  lab.metric("narrowed.latest-ms", static_cast<double>(narrowed.late_ms_max), "ms");
  lab.metric("no-control.latest-ms", static_cast<double>(results[2].late_ms_max), "ms");
  lab.metric("cut.connections", results[3].record.connections, "connections");
  lab.attach("narrowed.flv", narrowed.record.file.bytes());

  gl::LineChart chart;
  chart.frame = {"THE BITRATE THROUGH A NARROWED LINE",
                 "a " + mbit(base.bitrate) + " Mbit/s stream; the line " + mbit(wide) + ", then " +
                     mbit(narrow) + ", then " + mbit(wide) + " Mbit/s",
                 "t (s)", "Mbit/s, and seconds waiting"};
  chart.traces = {trace_of("asked of the encoder (Mbit/s)", narrowed, &gb::TrialRow::bitrate, 1e-6),
                  trace_of("carried (Mbit/s)", narrowed, &gb::TrialRow::throughput, 1e-6),
                  trace_of("queue (s)", narrowed, &gb::TrialRow::queue_ms, 1e-3),
                  trace_of("queue with no control (s)", results[2], &gb::TrialRow::queue_ms, 1e-3)};
  chart.bands = {
      {static_cast<double>(third) / 1000, static_cast<double>(2 * third) / 1000, "narrow"}};
  chart.spikes = false;
  lab.shot({"narrowed",
            chart.frame.title,
            "What the encoder is asked for and what the line carries, a second at a time, with how "
            "long the oldest packet has waited, with the control and without it.",
            "the bitrate under the narrow line within a few seconds, the queue back at nothing, "
            "and the bitrate back at its setting after the line widens",
            {{"seed", lab.arg("seed")}}},
           gl::to_picture(gl::line_chart(chart).plot));

  if (missing != 0 || !narrowed.in_order || !narrowed.record.goodbye) {
    lab.fail("the narrowed line lost " + std::to_string(missing) + " pictures",
             "next: read Stream::feed and BitrateControl::update; skill: replay.");
  }
  if (back_after(narrowed, 2 * third, base.bitrate) < 0 && base.seconds >= 80) {
    lab.fail("the bitrate never came back after the line widened",
             "next: read BitrateControl::update's step up; skill: replay.");
  }
  if (results[3].record.connections != 2 || !results[3].in_order) {
    lab.fail("the stream did not come back from a cut line",
             "next: read Stream::lost and Stream::start_sending; skill: replay.");
  }
  if (lab.arg("loopback") != "0") loopback(lab, lab.arg_num("loopback"));

  std::string where;
  const int seen = key_seen(lab, where);
  lab.metric("key-seen", seen, "places");
  if (seen > 0) {
    lab.fail("the stream key is in " + where + " the lab wrote",
             "next: pass that text through broadcast::redact; skill: replay.");
  }
}

const gl::LabSpec kSpec{
    "stream",
    gl::LabKind::sim,
    "engine",
    "engine/broadcast (a stream to a video service)",
    "replay",
    "Sent to the lab's own ingest over a line that narrows, is cut or refuses, does a stream keep "
    "every picture, stay close to now, come back, and never show its key?",
    {
        {"seconds", "120", "how long each stream lasts; the line changes at a quarter and a half"},
        {"bitrate", "6000", "the pictures' setting, kbit/s"},
        {"line", "20000", "the line, kbit/s"},
        {"narrow", "2500", "the line while it is narrow, kbit/s"},
        {"seed", "1", "the pretend camera's stream"},
        {"loopback", "6", "seconds of a real stream over TLS on 127.0.0.1; 0: none"},
    },
    "--seconds=40 --loopback=0",
    run,
};
GE_LAB(kSpec);

}  // namespace
