// The conversion stream's calls and the whole-file conversion (demo_convert.hpp): the pair picked,
// the bytes fed, the steps taken; a file's format told by its name.
//
// ge:summary The demo conversion stream's calls, the whole-file conversion and format names
// ge:keywords demo-convert convert_begin convert_take convert_demo format_of_name format_words
// ge:keywords convert_set_pov convert_fork
// ge:skill shooter
// ge:test tests/shooters_edge_demo_convert_test.cpp
#include "shooters_edge/client/demos/demo_convert.hpp"

#include <algorithm>
#include <cctype>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

bool convert_supported(DemoFormat from, DemoFormat to) {
  for (const ClientModule* m : client_modules())  // the game modules' own pairs
    if (m->convert_stream != nullptr && m->convert_stream(from, to) != nullptr) return true;
  return false;
}

std::string format_words(DemoFormat f) {
  switch (f) {
    case DemoFormat::single:
      return "single-player demo (.dem)";
    case DemoFormat::client:
      return "client recording (" + plain_extension(DemoFormat::client) + ")";
    case DemoFormat::multiview:
      return "multiview recording (.mvd)";
    case DemoFormat::q2:
      return "Quake II recording (.dm2)";
    case DemoFormat::q2_multiview:
      return "Quake II multiview recording (.mvd2)";
    case DemoFormat::q3:
      return "Quake III Arena recording (.dm_68)";
    case DemoFormat::gen3:
      return "client recording of a game built on Quake III Arena's engine";
  }
  return "recording";
}

bool convert_begin(DemoConvert& c, DemoFormat from, DemoFormat to, const ConvertOptions& options,
                   std::string& error) {
  c = DemoConvert{};
  c.from = from;
  c.to = to;
  c.options = options;
  for (const ClientModule* m : client_modules())  // the game modules' own pairs
    if (m->convert_stream != nullptr)
      if (c.stream = m->convert_stream(from, to); c.stream) return true;
  error = "a " + format_words(from) + " does not convert to a " + format_words(to) + " yet";
  const char* sep = ": ";
  for (const ClientModule* m : client_modules())
    if (m->convert_words != nullptr) {
      error += std::string(sep) + m->convert_words;
      sep = "; ";
    }
  return false;
}

void convert_feed(DemoConvert& c, std::span<const uint8_t> bytes) {
  c.in.insert(c.in.end(), bytes.begin(), bytes.end());
}

void convert_end(DemoConvert& c) { c.ended = true; }

bool convert_take(DemoConvert& c, std::vector<uint8_t>& out, std::string& error) {
  if (c.failed) {
    error = c.error;
    return false;
  }
  if (!c.stream) {
    error = "the conversion was not begun";
    return false;
  }
  if (!c.stream->step(c, out, error)) {
    c.failed = true;
    c.error = error;
    return false;
  }
  return true;
}

bool convert_demo(std::vector<uint8_t> bytes, DemoFormat to, const ConvertOptions& options,
                  std::vector<uint8_t>& out, ConvertNotes& notes, std::string& error) {
  Demo d;
  if (!open_demo(std::move(bytes), d, error)) return false;
  // A multiview recording of Quake II converts from itself (the view `options.pov` asks for),
  // not from the view it opened as.
  const bool mvd2 = !d.multiview_source.empty();
  DemoConvert c;
  if (!convert_begin(c, mvd2 ? DemoFormat::q2_multiview : d.state.format, to, options, error))
    return false;
  convert_feed(c, mvd2 ? d.multiview_source : d.bytes);
  convert_end(c);
  out.clear();
  const bool ok = convert_take(c, out, error);
  notes = c.notes;
  return ok;
}

bool format_of_name(const std::string& path, DemoFormat& out) {
  std::string name = path.substr(path.find_last_of("/\\") + 1);
  std::transform(name.begin(), name.end(), name.begin(),
                 [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  if (name.ends_with(".gz")) name.resize(name.size() - 3);
  const size_t dot = name.rfind('.');
  if (dot == std::string::npos) return false;
  std::string ext = name.substr(dot + 1);
  if (ext.size() == 4 && ext.back() == 'z') ext.pop_back();  // a packed name: .mvdz
  if (ext == "dem")
    out = DemoFormat::single;
  else if ("." + ext == plain_extension(DemoFormat::client))
    out = DemoFormat::client;
  else if (ext == "mvd")
    out = DemoFormat::multiview;
  else if (ext == "dm2")
    out = DemoFormat::q2;
  else if (ext == "mvd2")
    out = DemoFormat::q2_multiview;
  else
    return false;
  return true;
}

// The view a conversion writes, and a copy of one midway (each game's stream clones itself).
void convert_set_pov(DemoConvert& c, int slot) { c.options.pov = slot; }

bool convert_fork(const DemoConvert& from, DemoConvert& to) {
  if (!from.stream) return false;
  std::unique_ptr<ConvertStream> copy = from.stream->clone();
  if (!copy) return false;
  to.from = from.from;
  to.to = from.to;
  to.options = from.options;
  to.notes = ConvertNotes{};
  to.in = from.in;
  to.recorder = from.recorder;
  to.ended = from.ended;
  to.failed = from.failed;
  to.error = from.error;
  to.stream = std::move(copy);
  return true;
}

}  // namespace shooters_edge::client
