// A server's settings in layers, defined: the layers run in order on the console, every set of a
// server cvar kept with its source, and the explanation.
//
// ge:summary The server's settings in layers, defined: load_server_cfg, explain
// ge:keywords load_server_cfg explain server-cfg layers history
// ge:skill net console
// ge:test tests/server_cfg_test.cpp
#include "server/config.hpp"

#include <algorithm>
#include <filesystem>
#include <functional>

#include "console/cfg.hpp"

namespace ge::server {

namespace {

namespace cn = ge::console;

// The console's queue run to the end (a cfg's `wait`s included), as startup does.
void drain(cn::Console& con) {
  for (int f = 0; f < cn::kMaxFrames && con.pending(); ++f) con.run();
}

// The file run as layer `layer` when it is there.
void run_file(cn::Console& con, ServerCfg& cfg, const std::string& name, Layer layer) {
  std::string text;
  if (!con.read_file(name, text)) {
    con.note_missing(name);
    return;
  }
  cfg.layer = layer;
  cfg.read.push_back(name);
  con.exec_file(name);
  drain(con);
}

// `name` ("base/server.cfg") run from the root, then from the second folder when there is one.
void run_both(cn::Console& con, ServerCfg& cfg, const std::string& name, Layer layer) {
  if (cfg.keep.empty()) {
    run_file(con, cfg, name, layer);
    return;
  }
  // Whole paths: the console's search would find the second folder's for both.
  for (const std::string& dir : {cfg.root, cfg.keep}) {
    const std::filesystem::path at(dir.empty() ? "." : dir);
    run_file(con, cfg, (std::filesystem::absolute(at) / name).lexically_normal().generic_string(),
             layer);
  }
}

bool first_error(const cn::Console& con, std::string& error) {
  for (const cn::Problem& p : con.problems()) {
    if (p.severity != cn::Problem::Severity::error) continue;
    error = (p.where.file.empty() ? std::string("the command line")
                                  : p.where.file + ":" + std::to_string(p.where.line)) +
            ": " + p.what + (p.next.empty() ? "" : " (" + p.next + ")");
    return true;
  }
  return false;
}

// The port the server will listen on: the command line's `+set net_port N` (or any spelling the
// console knows for it, `sv_port`), the last one winning, else what the layers so far left.
int port_of(const cn::Console& con, const std::vector<std::string>& line) {
  const cn::Cvar* net_port = con.cvars().find("net_port");
  if (net_port == nullptr) return 0;
  // The line's words, whichever way it was split (one per argument, or a `+command` and its
  // arguments in one).
  std::vector<std::string> words;
  for (const std::string& part : line) {
    size_t at = 0;
    while ((at = part.find_first_not_of(" \t", at)) != std::string::npos) {
      const size_t end = part.find_first_of(" \t", at);
      std::string w = part.substr(at, end == std::string::npos ? std::string::npos : end - at);
      if (w.size() >= 2 && w.front() == '"' && w.back() == '"') w = w.substr(1, w.size() - 2);
      words.push_back(std::move(w));
      at = end;
    }
  }
  std::string value = net_port->value;
  for (size_t i = 0; i + 2 < words.size(); i++) {
    if ((words[i] == "+set" || words[i] == "+seta") && con.cvars().find(words[i + 1]) == net_port)
      value = words[i + 2];
  }
  int port = 0;
  for (const char ch : value) {
    if (ch < '0' || ch > '9' || port > 65535) return 0;
    port = port * 10 + (ch - '0');
  }
  return port <= 65535 ? port : 0;
}

std::string in_quotes(std::string_view v) {
  std::string out = "\"";
  out.append(v).append("\"");
  return out;
}

}  // namespace

const char* layer_name(Layer layer) {
  switch (layer) {
    case Layer::fallback:
      return "fallback";
    case Layer::base:
      return "base";
    case Layer::mod:
      return "mod";
    case Layer::profile:
      return "profile";
    case Layer::port:
      return "port";
    case Layer::command_line:
      return "command line";
    case Layer::run_time:
      return "run time";
  }
  return "?";
}

std::string where_text(const ValueSource& v) {
  if (!v.file.empty()) return v.line > 0 ? v.file + ":" + std::to_string(v.line) : v.file;
  if (v.layer == Layer::command_line) return "command line";
  if (v.layer == Layer::run_time) return "console";
  return layer_name(v.layer);
}

bool load_server_cfg(cn::Console& con, ServerCfg& cfg, const std::vector<std::string>& line,
                     std::string& error) {
  cfg.history.clear();
  cfg.read.clear();
  con.cvars().set_watch([&con, &cfg](const cn::Cvar& v, std::string_view value, cn::Source source) {
    cfg.sets++;
    if ((v.flags & cn::kServer) == 0 || source == cn::Source::server) return;
    ValueSource s;
    s.layer = cfg.layer;
    s.value = std::string(value);
    if (const cn::Args* a = con.current()) {
      s.file = a->where.file;
      s.line = a->where.line;
    }
    cfg.history[v.name].push_back(std::move(s));
  });
  // The mods are the command line's (`--mod`), set by code before the files are read.
  if (const cn::Cvar* mod = con.cvars().find("sv_mod"); mod && !mod->value.empty())
    cfg.history["sv_mod"].push_back({Layer::command_line, "--mod", 0, mod->value});
  con.clear_problems();
  // The layers as the engine's startup order (console/cfg.hpp's `start`): each a step of its own,
  // none after the first that fails.
  bool failed = false;
  const auto layer = [&](const std::function<bool()>& run) {
    return cn::StartStep{cn::StartStep::Kind::own, {}, [&failed, &con, &error, run] {
                           if (!failed) failed = !run() || first_error(con, error);
                         }};
  };
  std::vector<cn::StartStep> order;
  order.push_back(layer([&] {
    run_both(con, cfg, cfg.base + "/server.cfg", Layer::base);
    return true;
  }));
  for (const std::string& mod : cfg.mods)
    order.push_back(layer([&con, &cfg, mod] {
      run_both(con, cfg, mod + "/server.cfg", Layer::mod);
      return true;
    }));
  if (!cfg.profile.empty())
    order.push_back(layer([&] {
      // The winning copy: the highest directory that has one.
      std::vector<std::string> dirs(cfg.mods.rbegin(), cfg.mods.rend());
      dirs.push_back(cfg.base);
      const std::string file = cfg.profile + ".cfg";
      std::string found;
      std::string text;
      for (const std::string& d : dirs) {
        std::string path = d;
        path.append("/").append(file);
        if (con.read_file(path, text)) {
          found = std::move(path);
          break;
        }
      }
      if (found.empty()) {
        error = "profile '" + cfg.profile + "': no " + file + " in ";
        for (size_t i = 0; i < dirs.size(); i++) error.append(i ? ", " : "").append(dirs[i]);
        error += ". Check the name, or write " + cfg.base + "/" + file + ".";
        return false;
      }
      run_file(con, cfg, found, Layer::profile);
      return true;
    }));
  // THE PORT'S OWN FILE: `servers/<port>.cfg` from the base game, then from each mod.
  order.push_back(layer([&] {
    const int port = port_of(con, line);
    if (port <= 0) return true;
    const std::string file = "servers/" + std::to_string(port) + ".cfg";
    run_both(con, cfg, cfg.base + "/" + file, Layer::port);
    for (const std::string& mod : cfg.mods)
      run_both(con, cfg, std::string(mod).append("/").append(file), Layer::port);
    return true;
  }));
  order.push_back(layer([&] {
    cfg.layer = Layer::command_line;
    con.append_command_line(line);
    drain(con);
    return true;
  }));
  cn::start(con, order, {});
  if (failed) return false;
  cfg.layer = Layer::run_time;
  return true;
}

std::string explain(const cn::Console& con, const ServerCfg& cfg, std::string_view prefix) {
  struct Row {
    std::string name, value, where, over;
  };
  std::vector<Row> rows;
  size_t name_w = 0, value_w = 0, where_w = 0;
  for (const cn::Cvar* v : con.cvars().sorted()) {
    if ((v->flags & cn::kServer) == 0) continue;
    if (v->name.compare(0, prefix.size(), prefix) != 0) continue;
    Row r;
    r.name = v->name;
    r.value = in_quotes(v->has_latched ? v->latched : v->value);
    const auto it = cfg.history.find(v->name);
    const bool has_history = it != cfg.history.end() && !it->second.empty();
    if (!v->implied_by.empty()) {
      // A meta-cvar's level set it (console/cvar.hpp § META-CVARS): named with the level.
      const cn::Cvar* m = con.cvars().find(v->implied_by);
      r.where = v->implied_by + " " + (m ? m->value : "");
      r.over = has_history ? "(over " + where_text(it->second.back()) + " " +
                                 in_quotes(it->second.back().value) + ")"
                           : "(over the fallback " + in_quotes(v->fallback) + ")";
    } else if (!has_history) {
      r.where = "fallback";
    } else {
      const std::vector<ValueSource>& h = it->second;
      r.where = where_text(h.back());
      // What it overrode: the newest earlier set from another place, else the fallback when the
      // value moved off it.
      const std::string here = r.where;
      auto prev = std::find_if(h.rbegin() + 1, h.rend(),
                               [&here](const ValueSource& s) { return where_text(s) != here; });
      if (prev != h.rend())
        r.over = "(over " + where_text(*prev) + " " + in_quotes(prev->value) + ")";
      else if (v->value != v->fallback)
        r.over = "(over the fallback " + in_quotes(v->fallback) + ")";
    }
    name_w = std::max(name_w, r.name.size());
    value_w = std::max(value_w, r.value.size());
    where_w = std::max(where_w, r.where.size());
    rows.push_back(std::move(r));
  }
  std::string out;
  for (const Row& r : rows) {
    std::string row = r.name + std::string(name_w - r.name.size() + 2, ' ') + r.value +
                      std::string(value_w - r.value.size() + 2, ' ') + r.where;
    if (!r.over.empty()) row += std::string(where_w - r.where.size() + 2, ' ') + r.over;
    out += row + "\n";
  }
  return out;
}

}  // namespace ge::server
