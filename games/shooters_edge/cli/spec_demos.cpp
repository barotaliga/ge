// Shooter's Edge's player CLI's demos commands (spec.hpp): list and play, pack, timeline, convert,
// unpack, split, export and merge.
//
// ge:summary Shooter's Edge's player CLI's demos commands: play, pack, convert, split, export,
// ge:summary merge
// ge:keywords secli demos demos-play demos-pack demos-unpack ged replay-v2 demos-split demos-merge
// ge:keywords demos-show scoreboard geds demo-series demos-timeline demos-convert demos-export
// ge:keywords map-pack demos-pictures
// ge:skill shooter agent-interface
// ge:test tests/gamecli_cli_test.cpp
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/cli/spec.hpp"

#include "shooters_edge/cli/bots_train.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/cli/hotspots.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <thread>

#include "bsp/cli/commands.hpp"
#include "capture/screenshot.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#if SE_CLASSIC_ENHANCE
#include "shooters_edge/enhance/cli/commands.hpp"
#endif
#include "console/clock_macros.hpp"
#include "console/ruleset.hpp"
#include "console/view.hpp"
#include "core/json_write.hpp"
#include "quakec/cli/commands.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "server/process.hpp"
#include "shooters_edge/cli/map_pack.hpp"
#include "shooters_edge/cli/mod_run.hpp"
#include "shooters_edge/cli/spec_internal.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/client/demos/demo_export.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_radar.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/packing_fetch.hpp"
#include "shooters_edge/client/listen/coop_mode.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/view/hand.hpp"
#include "vfs/zstd.hpp"

namespace shooters_edge::cli {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
using ge::core::json_arr;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;

using namespace detail::spec;

namespace detail::spec {

int cmd_demos(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  const cl::Args a = folders(ctx);
  std::vector<std::string> rows;
  std::string text;
  for (const fs::path& f : demo_files(ctx, a)) {
    std::error_code ec;
    const auto bytes = fs::file_size(f, ec);
    rows.push_back(json_obj({{"name", json_str(f.stem().string())},
                             {"file", json_str(f.string())},
                             {"bytes", json_num(static_cast<long long>(bytes))}}));
    text += f.stem().string() + "  " + std::to_string(bytes / 1024) + " KiB  " + f.string() + "\n";
  }
  return gc::answer(ctx, json_obj({{"demos", json_arr(rows)}}), text,
                    std::to_string(rows.size()) + " recordings in " + a.basedir + "/" + a.game,
                    rows.empty() ? "secli demos find --here lists every game's, fetched ones too; "
                                   "record one in the game's "
                                   "console: record <name>"
                                 : "secli demos play <name> watches one; secli demos find --here "
                                   "lists every game's, fetched ones too");
}

fs::path find_demo_file(const gc::Ctx& ctx, const std::string& word) {
  for (const fs::path& f : demo_files(ctx, folders(ctx)))
    if (f.stem() == word || f.filename() == word) return f;
  std::error_code ec;
  return fs::is_regular_file(word, ec) ? fs::path(word) : fs::path();
}

// The pictures are drawn by the window's own program, which answers with a line a picture.
int cmd_demos_pictures(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos pictures takes one recording, or a folder of them",
                      "secli demos pictures ~/demos --out=~/pictures");
  if (!gc::need_places(ctx)) return 1;
  std::error_code ec;
  fs::path from = cl::expand_home(ctx.words[0]);
  if (!fs::is_directory(from, ec)) from = find_demo_file(ctx, from.string());
  if (from.empty())
    return gc::refuse(ctx, 1, "no recording or folder is called '" + ctx.words[0] + "'",
                      "secli demos");
  std::vector<std::string> argv = {ge::server::program_path(ctx.flag("bin", ctx.self_dir), "se")};
  for (std::string& word : game_words(ctx)) argv.push_back(std::move(word));
  for (const auto& [name, dir] : ctx.flags)  // a folder may hold the demos of several games
    if (name.starts_with("fs_basedir_")) argv.insert(argv.end(), {"+set", name, dir});
  argv.insert(argv.end(), {"-demopictures", fs::absolute(from, ec).string(),
                           "--format=" + ctx.flag("format", "jpeg")});
  if (ctx.has("out"))
    argv.push_back("--out=" + fs::absolute(cl::expand_home(ctx.flag("out")), ec).string());
  if (ctx.has("size")) argv.push_back("--size=" + ctx.flag("size"));
  if (ctx.has("again")) argv.emplace_back("-again");
  if (ctx.has("embed")) argv.emplace_back("-embed");
  if (!fs::exists(argv[0]))
    return gc::refuse(ctx, 1, argv[0] + " is not there",
                      "build it, or pass --bin=<the folder holding se>");
  const std::string log = (fs::path(ctx.places.logs) / "demo-pictures.log").string();
  fs::create_directories(ctx.places.logs, ec);
  fs::remove(log, ec);
  int code = 0;
  std::string error;
  if (!ge::server::run_wait(argv, log, code, error))
    return gc::refuse(ctx, 1, error, "read " + log);
  std::vector<std::string> made, filled, notes;
  constexpr std::string_view kInto = " into ";
  std::string text;
  constexpr std::string_view kSays = "demopictures: ", kMade = "made ", kPut = "put ";
  std::ifstream in(log);
  for (std::string line; std::getline(in, line);) {
    const size_t at = line.find(kSays);
    if (at == std::string::npos) continue;
    line.erase(0, at + kSays.size());
    text += line + "\n";
    if (line.starts_with(kMade))
      made.push_back(json_str(line.substr(kMade.size())));
    else if (line.starts_with(kPut) && line.find(kInto) != std::string::npos)
      filled.push_back(json_str(line.substr(line.find(kInto) + kInto.size())));
    else
      notes.push_back(json_str(line));
  }
  if (code != 0)
    return gc::refuse(ctx, 1, text.empty() ? "no picture was made" : text, "read " + log);
  return gc::answer(
      ctx,
      json_obj(
          {{"pictures", json_arr(made)}, {"filled", json_arr(filled)}, {"notes", json_arr(notes)}}),
      text, "", "--again makes the ones already there anew");
}

bool read_bytes(const fs::path& f, std::vector<uint8_t>& out) {
  std::ifstream in(f, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

bool write_bytes(const fs::path& f, std::span<const uint8_t> bytes) {
  std::ofstream o(f, std::ios::binary);
  o.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  return static_cast<bool>(o);
}

std::string kib(size_t bytes) { return std::to_string((bytes + 512) / 1024) + " KiB"; }

// What each recording is of and how it ended, as the DEMOS page lists it
// (client/demos/demo_facts.hpp).
int cmd_demos_show(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "demos show takes a recording's name or file, or several",
                      "secli demos (lists them)");
  if (!gc::need_places(ctx)) return 1;
  std::vector<std::string> rows;
  std::string text;
  for (const std::string& word : ctx.words) {
    const fs::path file = find_demo_file(ctx, word);
    if (file.empty())
      return gc::refuse(ctx, 1, "no recording is called '" + word + "'", "secli demos");
    ge::replay::RecordingFacts f;
    std::string why;
    if (cl::list_demo_file(file.string(), nullptr, f, why) != cl::ListedDemo::read) {
      rows.push_back(json_obj({{"file", json_str(file.string())}, {"error", json_str(why)}}));
      text += file.filename().string() + ": " + why + "\n";
      continue;
    }
    const auto plain = [](const std::string& s) { return ge::classic::plain_text(s); };
    const auto score = [](int32_t n, const char* unknown) {
      return n == ge::replay::kNoFigure ? std::string(unknown) : std::to_string(n);
    };
    const auto length = static_cast<long long>(std::max<int64_t>(0, f.duration_ms) / 1000);
    const std::string minutes = std::to_string(length / 60) + ":" + (length % 60 < 10 ? "0" : "") +
                                std::to_string(length % 60);
    std::vector<std::string> teams, players;
    text += file.filename().string() + "\n  " + f.map + "  " + f.mode + "  " + minutes +
            (f.server.empty() ? "" : "  " + f.server) + "\n";
    if (!f.recorder.empty()) text += "  seen by " + plain(f.recorder) + "\n";
    for (const ge::replay::RecordedTeam& t : f.teams) {
      teams.push_back(
          json_obj({{"name", json_str(plain(t.name))}, {"score", score(t.score, "null")}}));
      text += "  " + plain(t.name) + " " + score(t.score, "?") + "\n";
    }
    for (const ge::replay::RecordedPlayer& r : f.players) {
      players.push_back(json_obj({{"name", json_str(plain(r.name))},
                                  {"team", json_str(plain(r.team))},
                                  {"score", score(r.score, "null")},
                                  {"spectator", ge::core::json_bool(r.spectator)}}));
      text += "    " + (r.spectator ? std::string("watching") : score(r.score, "?")) + "  " +
              plain(r.name) + (r.team.empty() ? "" : "  (" + plain(r.team) + ")") + "\n";
    }
    rows.push_back(json_obj({{"file", json_str(file.string())},
                             {"game", json_str(f.game)},
                             {"map", json_str(f.map)},
                             {"title", json_str(plain(f.map_title))},
                             {"mode", json_str(f.mode)},
                             {"server", json_str(f.server)},
                             {"recorder", json_str(plain(f.recorder))},
                             {"start", json_num(static_cast<long long>(f.start_s))},
                             {"seconds", json_num(length)},
                             {"teams", json_arr(teams)},
                             {"players", json_arr(players)}}));
  }
  return gc::answer(ctx, json_obj({{"demos", json_arr(rows)}}), text,
                    std::to_string(rows.size()) + " read", "secli demos play <name> watches one");
}

int cmd_map_pack(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  const cl::Args a = folders(ctx);
  const cl::BaseGame base = base_game(ctx);
  const ge::classic::content::Profile* content = ge::classic::content::find_profile(base.game);
  return run_map_pack(ctx, a.basedir, a.game,
                      content != nullptr ? *content : ge::classic::content::q1_profile());
}

int cmd_demos_pack(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos pack takes one recording's name or file",
                      "secli demos (lists them)");
  if (!gc::need_places(ctx)) return 1;
  const fs::path file = find_demo_file(ctx, ctx.words[0]);
  if (file.empty())
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  std::vector<uint8_t> bytes;
  if (!read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "cannot read " + file.string(), "check the file's permissions");
  const size_t on_disk = bytes.size();
  std::string error;
  if (!client::unwrap_recording(bytes, error))
    return gc::refuse(ctx, 1, file.string() + " does not unpack: " + error,
                      "secli demos (pick another)");
  if (ge::replay::is_stream(bytes))
    return gc::refuse(ctx, 1, file.string() + " is already a replay file",
                      "secli demos unpack " + ctx.words[0]);
  const fs::path out = fs::path(file).replace_extension(".ged");
  if (fs::exists(out))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "delete or rename it, then pack again");
  std::vector<uint8_t> packed, back;
  client::DemoPackReport rep;
  client::DemoPackOptions options;
  options.name = file.filename().generic_string();
  if (!client::pack_demo(bytes, packed, error, options, &rep))
    return gc::refuse(ctx, 1, "the recording does not pack: " + error, "report it with the file");
  if (!client::unpack_demo(packed, back, error) || back != bytes)
    return gc::refuse(ctx, 1, "the packed file does not give back the recording's bytes",
                      "report it with the file; nothing was written");
  // A multiview recording also carries its radar, so a hub can draw the match as a map.
  bool radar = false;
  if (rep.format == "multiview") {
    std::vector<uint8_t> with;
    if (client::add_radar(bytes, packed, with, error)) {
      packed = std::move(with);
      radar = true;
    }
  }
  if (!write_bytes(out, packed))
    return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
  const double share =
      on_disk > 0 ? static_cast<double>(packed.size()) / static_cast<double>(on_disk) : 0;
  return gc::answer(
      ctx,
      json_obj({{"file", json_str(out.string())},
                {"from", json_str(file.string())},
                {"format", json_str(rep.format)},
                {"plain_bytes", json_num(static_cast<long long>(bytes.size()))},
                {"from_bytes", json_num(static_cast<long long>(on_disk))},
                {"bytes", json_num(static_cast<long long>(packed.size()))},
                {"blocks", json_num(static_cast<long long>(rep.blocks))},
                {"keyframes", json_num(static_cast<long long>(rep.keyframes))},
                {"radar", ge::core::json_bool(radar)}}),
      out.string() + "  " + kib(packed.size()) + " (" + file.filename().string() + " " +
          kib(on_disk) + ", plain " + kib(bytes.size()) + ")\n",
      "packed " + std::to_string(std::lround(share * 100)) + "% of " + file.filename().string(),
      "secli demos play " + out.filename().string());
}

// The slot of the player `who` names as a person types him (plain letters, any case, a part of the
// name; or the slot itself) in `file`, a replay file or a series. False with `error`, which names
// those who play in it.
bool slot_in(const std::vector<uint8_t>& file, const std::string& who, int& slot,
             std::string& error) {
  const auto easy = [](const std::string& name) {
    std::string s = ge::classic::plain_text(name);
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
  };
  if (!who.empty() && who.size() < 6 && who.find_first_not_of("0123456789") == std::string::npos) {
    slot = std::stoi(who);
    return true;
  }
  ge::replay::ExportAsk all;
  all.plan = true;
  ge::replay::ExportResult made;
  if (!ge::replay::export_demos(file, all, se_demo_formats(), made, error)) return false;
  std::string names;
  for (const ge::replay::ExportFile& f : made.files) {
    if (easy(f.player.name).find(easy(who)) != std::string::npos) {
      slot = f.player.id;
      return true;
    }
    names += (names.empty() ? "" : ", ") + ge::classic::plain_text(f.player.name);
  }
  error = "nobody in it is called " + who + "; its players: " + names;
  return false;
}

// The same for a recording of any format.
bool slot_of(std::vector<uint8_t> file, const std::string& who, int& slot, std::string& error) {
  if (slot_in(file, who, slot, error)) return true;
  std::vector<uint8_t> packed;
  client::DemoPackOptions options;
  options.describe = false;  // packed only to be looked into
  std::string why;
  return client::unwrap_recording(file, why) && client::pack_demo(file, packed, why, options) &&
         slot_in(packed, who, slot, error);
}

int module_convert(gc::Ctx& ctx, const fs::path& file, const fs::path& out) {
  std::string ext = out.extension().string();
  if (!ext.empty()) ext.erase(0, 1);
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  std::vector<uint8_t> bytes;
  bool read = false;
  for (const net::NetModule* m : net::net_modules()) {
    if (m->demo_convert == nullptr || (ext != "ged" && ext != m->record_ext)) continue;
    if (!read && !read_bytes(file, bytes))
      return gc::refuse(ctx, 1, "cannot read " + file.string(), "check the file's permissions");
    read = true;
    int pov = -1;
    std::vector<uint8_t> converted;
    std::string said, error;
    if (ctx.has("pov") && !slot_of(bytes, ctx.flag("pov"), pov, error))
      return gc::refuse(ctx, 1, error, "--pov=<one of those>");
    const int done = m->demo_convert(bytes, ext, pov, converted, said, error);
    if (done == 0) continue;
    if (done < 0)
      return gc::refuse(ctx, 1, file.filename().string() + " does not convert: " + error,
                        "secli demos convert <a ." + std::string(m->record_ext) +
                            "> <name>.ged   or   <a .ged> <name>." + m->record_ext +
                            " --pov=<player>");
    if (fs::exists(out))
      return gc::refuse(ctx, 1, out.string() + " is already there",
                        "delete or rename it, then convert again");
    if (!write_bytes(out, converted))
      return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
    return gc::answer(ctx,
                      json_obj({{"file", json_str(out.string())},
                                {"from", json_str(file.string())},
                                {"game", json_str(m->name)},
                                {"bytes", json_num(static_cast<long long>(converted.size()))},
                                {"said", json_str(said)}}),
                      out.string() + "  " + kib(converted.size()) + "\n  " + said + "\n",
                      std::string("converted (") + m->name + ")",
                      "secli demos play " + out.filename().string());
  }
  return -1;
}

// Why nothing converts `file` to the name `out`: a replay file is packed, not converted; a game
// module's own format is no other recording's (`.dm_68` from an older protocol's `.dm_48`); or the
// name ends in no format at all.
int refuse_format(gc::Ctx& ctx, const fs::path& file, const fs::path& out) {
  const std::string from = file.filename().string(), ext = out.extension().string();
  if (ext == ".ged")
    return gc::refuse(ctx, 1, from + " does not convert to a replay file (.ged)",
                      "secli demos pack " + from + " packs a recording this game plays as one");
  std::string all = ".dem, " + client::plain_extension(client::DemoFormat::client) +
                    ", .mvd, .dm2 or .mvd2 (a z after it packs it)";
  for (const net::NetModule* m : net::net_modules()) {
    if (m->demo_convert == nullptr || m->record_ext == nullptr) continue;
    const std::string own = "." + std::string(m->record_ext);
    if (ext == own) {
      std::string next = "a ";
      next.append(own).append(
          " is written from a replay file: secli demos convert <a .ged> <name>");
      next.append(own).append(" --pov=<player>");
      std::string what = from;
      what.append(" does not convert to a ").append(own);
      return gc::refuse(ctx, 1, what, next);
    }
    if (all.find(own) == std::string::npos) all.insert(0, own + ", ");
  }
  return gc::refuse(ctx, 2, out.filename().string() + " names no recording format",
                    "end the name in " + all);
}

int cmd_demos_timeline(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos timeline takes one player's recording",
                      "secli demos timeline final.dem --json");
  if (!gc::need_places(ctx)) return 1;
  const fs::path file = find_demo_file(ctx, ctx.words[0]);
  std::vector<uint8_t> bytes;
  if (file.empty() || !read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  std::vector<client::ViewMarks> lines;
  std::string error;
  if (!client::demo_timelines(std::move(bytes), lines, error))
    return gc::refuse(ctx, 1, file.filename().string() + " gives no timeline: " + error,
                      "secli demos timeline <a .dem or a .qwd of one player's view>");
  const auto num = [](int64_t v) { return json_num(static_cast<long long>(v)); };
  std::vector<std::string> rows;
  std::string text;
  for (const client::ViewMarks& l : lines) {
    std::vector<std::string> clock, events, paths;
    for (const client::TimelineClock& c : l.clock)
      clock.push_back(json_arr({num(c.local_ms), num(c.server_ms)}));
    for (const client::TimelineEvent& e : l.events)
      events.push_back(json_arr({num(e.local_ms), json_str(std::to_string(e.key))}));
    size_t points = 0;
    for (const client::TimelinePath& path : l.paths) {
      std::vector<std::string> at;
      at.reserve(path.points.size());
      for (const client::TimelinePoint& pt : path.points)
        at.push_back(json_arr({num(pt.local_ms), num(std::lround(pt.x * 8)),
                               num(std::lround(pt.y * 8)), num(std::lround(pt.z * 8))}));
      points += path.points.size();
      paths.push_back(json_obj({{"player", json_num(path.player)}, {"points", json_arr(at)}}));
    }
    rows.push_back(json_obj({{"map", json_str(l.map)},
                             {"format", json_str(client::format_words(l.format))},
                             {"player", json_num(l.player)},
                             {"start_ms", num(l.start_ms)},
                             {"end_ms", num(l.end_ms)},
                             {"step_eighths", num(std::lround(l.step * 8))},
                             {"clock", json_arr(clock)},
                             {"events", json_arr(events)},
                             {"paths", json_arr(paths)}}));
    text += l.map + "  player " + std::to_string(l.player) + "  " +
            std::to_string(l.end_ms / 1000) + " s  " + std::to_string(l.clock.size()) +
            " clock marks, " + std::to_string(l.events.size()) + " events, " +
            std::to_string(l.paths.size()) + " players' paths (" + std::to_string(points) +
            " points)\n";
  }
  return gc::answer(ctx, json_obj({{"levels", json_arr(rows)}}), text,
                    std::to_string(rows.size()) + (rows.size() == 1 ? " level" : " levels") +
                        " of " + file.filename().string(),
                    "secli demos timeline " + ctx.words[0] + " --json gives every mark");
}

// The recording in `file` when it is of format `to` already, byte for byte: out of its packing, or
// out of a replay file that holds one whole.
bool recording_as_is(std::vector<uint8_t> file, client::DemoFormat to, std::vector<uint8_t>& out) {
  std::string why;
  if (!client::unwrap_recording(file, why)) return false;
  if (ge::replay::is_stream(file)) {
    std::vector<uint8_t> plain;
    if (!client::unpack_demo(file, plain, why)) return false;
    file = std::move(plain);
  }
  client::Demo d;
  if (!client::open_demo(file, d, why) || d.state.format != to || !d.multiview_source.empty())
    return false;
  out = std::move(file);
  return true;
}

int cmd_demos_convert(gc::Ctx& ctx) {
  if (ctx.words.size() != 2)
    return gc::refuse(ctx, 2, "demos convert takes a recording and the file to write",
                      "secli demos convert demo1.dem demo1.mvd");
  if (!gc::need_places(ctx)) return 1;
  const fs::path file = find_demo_file(ctx, ctx.words[0]);
  if (file.empty())
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  fs::path out = ctx.words[1];
  if (!out.has_parent_path()) out = file.parent_path() / out;
  // A game module's own pair first (its recording into a server's replay file, or one player's
  // eye of a replay file as its recording: NetModule::demo_convert).
  if (const int done = module_convert(ctx, file, out); done >= 0) return done;
  std::string ext = out.extension().string();
  for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  const client::DemoPacking* packing =
      ext.empty() ? nullptr : client::demo_packing_by_ending(std::string_view(ext).substr(1));
  if (packing != nullptr && packing->pack == nullptr)
    return gc::refuse(
        ctx, 1, "a " + ext + " is read here, never written",
        "secli demos pack " + file.filename().string() + " packs it as a replay file");
  client::DemoFormat to{};
  if (!client::format_of_name(out.string(), to)) return refuse_format(ctx, file, out);
  if (fs::exists(out))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "delete or rename it, then convert again");
  std::vector<uint8_t> bytes;
  if (!read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "cannot read " + file.string(), "check the file's permissions");
  std::vector<uint8_t> converted;
  client::ConvertNotes notes;
  client::ConvertOptions options;
  std::string error;
  if (ctx.has("pov") && !slot_of(bytes, ctx.flag("pov"), options.pov, error))
    return gc::refuse(ctx, 1, error, "--pov=<one of those>");
  // A recording already of the format asked for is written as it is: only its packing changes.
  if (!recording_as_is(bytes, to, converted) &&
      !client::convert_demo(std::move(bytes), to, options, converted, notes, error))
    return gc::refuse(ctx, 1, file.filename().string() + " does not convert: " + error,
                      "secli demos convert <a .dem> <name>.mvd");
  if (packing != nullptr) {
    std::vector<uint8_t> packed;
    if (!packing->pack(converted, packed, error))
      return gc::refuse(ctx, 1, file.filename().string() + " does not pack: " + error,
                        "report it with the file; nothing was written");
    converted = std::move(packed);
  } else if (ext.size() == 5 && ext.back() == 'z') {
    converted = ge::vfs::zstd_pack(converted);
  }
  if (!write_bytes(out, converted))
    return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
  std::vector<std::string> dropped, rewritten;
  std::string text = out.string() + "  " + kib(converted.size()) +
                     (notes.frames > 0 ? ", " + std::to_string(notes.frames) + " frames" : "") +
                     "\n";
  for (const auto& [what, n] : notes.dropped) {
    dropped.push_back(
        json_obj({{"what", json_str(what)}, {"count", json_num(static_cast<long long>(n))}}));
    text += "  dropped " + std::to_string(n) + "x " + what + "\n";
  }
  for (const auto& [what, n] : notes.rewritten) {
    rewritten.push_back(
        json_obj({{"what", json_str(what)}, {"count", json_num(static_cast<long long>(n))}}));
    text += "  rewritten " + std::to_string(n) + "x " + what + "\n";
  }
  return gc::answer(ctx,
                    json_obj({{"file", json_str(out.string())},
                              {"from", json_str(file.string())},
                              {"format", json_str(client::format_words(to))},
                              {"bytes", json_num(static_cast<long long>(converted.size()))},
                              {"frames", json_num(static_cast<long long>(notes.frames))},
                              {"dropped", json_arr(dropped)},
                              {"rewritten", json_arr(rewritten)}}),
                    text, "converted to a " + client::format_words(to),
                    "secli demos play " + out.string());
}

int cmd_demos_unpack(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos unpack takes one packed recording's name or file",
                      "secli demos (lists them)");
  if (!gc::need_places(ctx)) return 1;
  fs::path file = find_demo_file(ctx, ctx.words[0] + ".ged");
  if (file.empty()) file = find_demo_file(ctx, ctx.words[0]);
  std::vector<uint8_t> bytes;
  const client::DemoPacking* packing = nullptr;
  if (!file.empty() && read_bytes(file, bytes)) packing = client::demo_packing_of(bytes);
  if (packing == nullptr && !ge::replay::is_stream(bytes))
    return gc::refuse(ctx, 1, "no packed recording is called '" + ctx.words[0] + "'",
                      "secli demos");
  std::vector<uint8_t> plain;
  std::string cut;
  if (packing != nullptr ? !packing->unpack(bytes, plain, cut)
                         : !client::unpack_demo(bytes, plain, cut))
    return gc::refuse(ctx, 1, file.string() + " does not open: " + cut,
                      packing != nullptr && packing->files != nullptr && packing->files->missing()
                          ? "secli demos fetch-files, then unpack it again"
                          : "pack the recording again");
  client::Demo opened;  // its format names the file
  std::string not_opened;
  const std::string ext = client::is_multiview(plain) ? ".mvd"
                          : packing != nullptr && client::open_demo(plain, opened, not_opened)
                              ? client::plain_extension(opened.state.format)
                              : ".dem";
  const fs::path out = fs::path(file).replace_extension(ext);
  if (fs::exists(out))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "delete or rename it, then unpack again");
  if (!write_bytes(out, plain))
    return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
  return gc::answer(
      ctx,
      json_obj({{"file", json_str(out.string())},
                {"bytes", json_num(static_cast<long long>(plain.size()))},
                {"cut", json_str(cut)}}),
      out.string() + "  " + kib(plain.size()) + "\n",
      cut.empty() ? "unpacked " + file.filename().string() : "unpacked what was whole: " + cut,
      "secli demos play " + out.filename().string());
}

int cmd_demos_fetch_files(gc::Ctx& ctx) {
  if (!ctx.words.empty())
    return gc::refuse(ctx, 2, "demos fetch-files takes no name", "secli demos fetch-files");
  if (!gc::need_places(ctx)) return 1;
  const auto now_s = [] {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
  };
  std::vector<std::string> rows;
  std::string text;
  for (const client::ClientModule* m : client::client_modules())
    for (const client::DemoPacking& p : m->packings) {
      if (p.files == nullptr) continue;
      const bool missing = p.files->missing();
      client::PackingFetch fetch;
      if (missing) {
        client::packing_fetch_start(fetch, *p.files, ctx.flag("from"), "", now_s());
        while (!client::packing_fetch_step(fetch, now_s()))
          std::this_thread::sleep_for(std::chrono::milliseconds(2));
        if (fetch.where.empty())
          return gc::refuse(
              ctx, 1, std::string(p.files->what) + " could not be downloaded: " + fetch.error,
              std::string("put ") + p.files->files + ", from " + p.files->version + ", in " +
                  p.files->folder() + " yourself, or give another address of it with --from=<url>");
      }
      rows.push_back(json_obj({{"program", json_str(p.files->what)},
                               {"recordings", json_str(p.ending)},
                               {"fetched", missing ? "true" : "false"},
                               {"folder", json_str(fetch.where)}}));
      text += std::string("  ") + p.files->what + " (." + p.ending +
              "): " + (missing ? "downloaded into " + fetch.where : "already there") + "\n";
    }
  return gc::answer(ctx, json_obj({{"files", json_arr(rows)}}), text,
                    "every packed recording has the files it needs", "secli demos");
}

bool as_series_part(const fs::path& file, std::vector<uint8_t>& bytes, std::string& error) {
  if (!read_bytes(file, bytes)) {
    error = "cannot read " + file.string();
    return false;
  }
  if (ge::replay::is_stream(bytes) || ge::replay::is_series(bytes)) return true;
  if (!client::unwrap_recording(bytes, error)) {
    error = file.string() + " does not unpack: " + error;
    return false;
  }
  if (ge::replay::is_stream(bytes) || ge::replay::is_series(bytes)) return true;
  std::vector<uint8_t> packed, back;
  client::DemoPackOptions options;
  options.name = file.filename().generic_string();
  if (!client::pack_demo(bytes, packed, error, options) ||
      !client::unpack_demo(packed, back, error) || back != bytes) {
    error = file.string() + " does not pack as a replay file: " + error;
    return false;
  }
  bytes = std::move(packed);
  return true;
}

std::string entry_name(const fs::path& file) {
  std::string n = file.filename().string();
  if (const size_t dot = n.find('.'); dot != std::string::npos && dot > 0) n.resize(dot);
  return n;
}

int cmd_demos_split(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "demos split takes a demo series (.geds) and, if you like, entries",
                      "secli demos split final.geds   or   secli demos split final.geds 2 3");
  if (!gc::need_places(ctx)) return 1;
  fs::path file = find_demo_file(ctx, ctx.words[0] + ".geds");
  if (file.empty()) file = find_demo_file(ctx, ctx.words[0]);
  std::vector<uint8_t> bytes;
  if (file.empty() || !read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "no demo series is called '" + ctx.words[0] + "'", "secli demos");
  ge::replay::SeriesView v;
  std::string error;
  if (!ge::replay::read_series(bytes, v, error))
    return gc::refuse(ctx, 1, file.string() + ": " + error,
                      "secli demos merge <series> <recordings...> makes one");
  std::vector<size_t> pick;
  for (size_t i = 1; i < ctx.words.size(); i++) {
    char* end = nullptr;
    const long n = std::strtol(ctx.words[i].c_str(), &end, 10);
    if (end == ctx.words[i].c_str() || *end != 0 || n < 1 ||
        static_cast<size_t>(n) > v.entries.size())
      return gc::refuse(ctx, 2,
                        "'" + ctx.words[i] + "' is not an entry: the series holds 1 to " +
                            std::to_string(v.entries.size()),
                        "secli demos split " + ctx.words[0]);
    pick.push_back(static_cast<size_t>(n - 1));
  }
  if (pick.empty())
    for (size_t i = 0; i < v.entries.size(); i++) pick.push_back(i);
  const std::string stem = entry_name(file);
  std::vector<std::string> rows;
  std::string text;
  for (const size_t i : pick) {
    const ge::replay::SeriesEntry& e = v.entries[i];
    const std::string n = (i < 9 ? "0" : "") + std::to_string(i + 1);
    std::string leaf = stem;
    leaf.append("-").append(n).append("-").append(e.name).append(".ged");
    const fs::path out = file.parent_path() / leaf;
    if (fs::exists(out))
      return gc::refuse(ctx, 1, out.string() + " is already there",
                        "delete or rename it, then split again");
    if (!write_bytes(out, e.bytes))
      return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
    rows.push_back(json_obj({{"entry", json_num(static_cast<long long>(i) + 1)},
                             {"name", json_str(e.name)},
                             {"map", json_str(ge::replay::meta_get(e.meta, "map"))},
                             {"file", json_str(out.string())},
                             {"bytes", json_num(static_cast<long long>(e.bytes.size()))}}));
    text += out.string() + "  " + kib(e.bytes.size()) + "\n";
  }
  return gc::answer(ctx, json_obj({{"files", json_arr(rows)}, {"cut", json_str(v.cut)}}), text,
                    std::to_string(rows.size()) + " of " + std::to_string(v.entries.size()) +
                        " recordings split out of " + file.filename().string() +
                        (v.cut.empty() ? std::string() : "; the rest was not whole: " + v.cut),
                    "secli demos play <file> watches one");
}

int cmd_demos_export(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos export takes a replay file (.ged) or a demo series (.geds)",
                      "secli demos export final.ged   or   secli demos export final.ged --pov=2");
  if (!gc::need_places(ctx)) return 1;
  const fs::path file = find_demo_file(ctx, ctx.words[0]);
  std::vector<uint8_t> bytes;
  if (file.empty() || !read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  ge::replay::ExportAsk ask;
  ask.stem = entry_name(file);
  ask.extension = ctx.flag("as");
  const std::vector<ge::replay::DemoFormat> formats = se_demo_formats();
  ge::replay::ExportResult made;
  std::string error;
  const auto take = [&](const std::vector<uint8_t>& from, std::string& why) {
    int slot = -1;
    if (ctx.has("pov") && !slot_in(from, ctx.flag("pov"), slot, why)) return false;
    ask.player = slot < 0 ? "" : std::to_string(slot);
    return ge::replay::export_demos(from, ask, formats, made, why);
  };
  if (!take(bytes, error)) {
    // Not a replay file or a series: a plain multiview recording is one once packed.
    std::vector<uint8_t> packed;
    std::string why;
    client::DemoPackOptions options;
    options.describe = false;  // packed only to be taken apart
    if (!client::unwrap_recording(bytes, why) || !client::pack_demo(bytes, packed, why, options) ||
        !take(packed, why))
      return gc::refuse(
          ctx, 1, file.filename().string() + " does not export: " + (why.empty() ? error : why),
          "secli demos export <a server's .ged or .geds, an .mvd or an .mvd2> "
          "[--pov=<player>] [--as=<format>]; players' own demos joined: secli demos split, then "
          "secli demos convert");
  }
  std::vector<std::string> rows;
  std::string text;
  for (const ge::replay::ExportFile& f : made.files) {
    const fs::path out = file.parent_path() / f.name;
    if (fs::exists(out))
      return gc::refuse(ctx, 1, out.string() + " is already there",
                        "delete or rename it, then export again");
    if (!write_bytes(out, f.bytes))
      return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
    rows.push_back(json_obj({{"file", json_str(out.string())},
                             {"entry", json_str(f.entry)},
                             {"map", json_str(f.map)},
                             {"level", json_num(f.level + 1)},
                             {"player", json_num(f.player.id)},
                             {"name", json_str(f.player.name)},
                             {"bytes", json_num(static_cast<long long>(f.bytes.size()))}}));
    text += out.string() + "  " + kib(f.bytes.size()) + "  " + f.map + ", player " +
            std::to_string(f.player.id) + "\n";
  }
  std::vector<std::string> skipped;
  skipped.reserve(made.skipped.size());
  for (const std::string& line : made.skipped) skipped.push_back(json_str(line));
  return gc::answer(
      ctx, json_obj({{"files", json_arr(rows)}, {"skipped", json_arr(skipped)}}), text,
      std::to_string(rows.size()) + (rows.size() == 1 ? " recording" : " recordings") + " out of " +
          file.filename().string(),
      "secli demos play <file> watches one");
}

int cmd_demos_merge(gc::Ctx& ctx) {
  if (ctx.words.size() < 2)
    return gc::refuse(ctx, 2, "demos merge takes the series to write and the recordings in order",
                      "secli demos merge clanfight dm2.ged dm3.ged e1m2.mvd");
  if (!gc::need_places(ctx)) return 1;
  fs::path out = ctx.words[0];
  if (out.extension() != ".geds") out += ".geds";
  if (!out.has_parent_path()) {
    const cl::Args a = folders(ctx);
    out = fs::path(
              ge::classic::content::kept_path((fs::path(a.basedir) / a.game / "demos").string())) /
          out;
  }
  if (fs::exists(out))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "delete or rename it, or merge into another name");
  std::vector<std::vector<uint8_t>> held(ctx.words.size() - 1);
  std::vector<ge::replay::SeriesPart> parts;
  for (size_t i = 1; i < ctx.words.size(); i++) {
    const fs::path file = find_demo_file(ctx, ctx.words[i]);
    if (file.empty())
      return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[i] + "'", "secli demos");
    std::string error;
    if (!as_series_part(file, held[i - 1], error))
      return gc::refuse(ctx, 1, error, "leave it out, or report it with the file");
    parts.push_back({entry_name(file), held[i - 1]});
  }
  ge::replay::Meta meta;
  if (ctx.has("title")) meta.emplace_back(ge::replay::kSeriesTitle, ctx.flag("title"));
  std::vector<uint8_t> series;
  std::string error;
  if (!ge::replay::series_merge(parts, meta, series, error))
    return gc::refuse(ctx, 1, error, "split a damaged series first, then merge its files");
  ge::replay::SeriesView v;
  ge::replay::read_series(series, v, error);
  std::error_code ec;
  fs::create_directories(out.parent_path(), ec);
  if (!write_bytes(out, series))
    return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
  std::vector<std::string> rows;
  std::string text = out.string() + "  " + kib(series.size()) + "\n";
  for (size_t i = 0; i < v.entries.size(); i++) {
    const ge::replay::SeriesEntry& e = v.entries[i];
    const std::string map = ge::replay::meta_get(e.meta, "map");
    rows.push_back(json_obj({{"entry", json_num(static_cast<long long>(i) + 1)},
                             {"name", json_str(e.name)},
                             {"map", json_str(map)},
                             {"bytes", json_num(static_cast<long long>(e.bytes.size()))}}));
    text += "  " + std::to_string(i + 1) + ". " + e.name + (map.empty() ? "" : "  " + map) + "  " +
            kib(e.bytes.size()) + "\n";
  }
  return gc::answer(
      ctx,
      json_obj({{"file", json_str(out.string())},
                {"bytes", json_num(static_cast<long long>(series.size()))},
                {"entries", json_arr(rows)}}),
      text, std::to_string(v.entries.size()) + " recordings merged into " + out.filename().string(),
      "secli demos play " + out.filename().string());
}

}  // namespace detail::spec

}  // namespace shooters_edge::cli
