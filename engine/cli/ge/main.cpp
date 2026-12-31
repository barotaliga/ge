// THE ge COMMAND LINE: the one interface an agent makes a game on this engine through (skill:
// agent-interface). The commands, their arguments and flags are the catalog in commands.hpp, which
// `ge help` prints and `ge help --json` hands over whole; every command answers in one shape
// (outcome.hpp), as text or, with `--json`, as one JSON object. Exit codes: 0 done, 1 the work
// found a problem, 2 a usage error.
//
// In a game repo, `make ge ARGS=...` builds and runs the ge of the engine the repo pins; a ge from
// a release package runs as is.
//
// ge:summary The ge executable: parses the command line against the catalog and runs each command
// ge:keywords cli ge main command-line usage dispatch help version new find explain use add
// ge:keywords build test check precheck ci digest golden lab graph shot upgrade doctor skills net
// ge:keywords snow qc progs mod mods server
// ge:keywords lessons json bench profile mem leaks asset blender
// ge:skill agent-interface
// ge:test tests/cli_commands_test.cpp
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>

#include "cli/ge/add.hpp"
#include "cli/ge/asset.hpp"
#include "cli/ge/build.hpp"
#include "cli/ge/ci.hpp"
#include "cli/ge/commands.hpp"
#include "cli/ge/credits.hpp"
#include "cli/ge/cvar.hpp"
#include "cli/ge/demo.hpp"
#include "cli/ge/doctor.hpp"
#include "cli/ge/embedded.hpp"
#include "cli/ge/finding.hpp"
#include "cli/ge/goals.hpp"
#include "cli/ge/golden.hpp"
#include "cli/ge/graph.hpp"
#include "cli/ge/index.hpp"
#include "cli/ge/json.hpp"
#include "cli/ge/lint.hpp"
#include "cli/ge/manual.hpp"
#include "cli/ge/merge.hpp"
#include "cli/ge/mod.hpp"
#include "cli/ge/model.hpp"
#include "cli/ge/net.hpp"
#include "cli/ge/perf.hpp"
#include "cli/ge/play.hpp"
#include "cli/ge/publish.hpp"
#include "cli/ge/qc.hpp"
#include "cli/ge/queue.hpp"
#include "cli/ge/save.hpp"
#include "cli/ge/scaffold.hpp"
#include "cli/ge/server.hpp"
#include "cli/ge/shader.hpp"
#include "cli/ge/skills.hpp"
#include "cli/ge/snow.hpp"
#include "cli/ge/sound.hpp"
#include "cli/ge/source.hpp"
#include "cli/ge/sweep.hpp"
#include "cli/ge/texture.hpp"
#include "cli/ge/texture_grow.hpp"
#include "cli/ge/tool.hpp"
#include "cli/ge/upgrade.hpp"
#include "cli/toolkit/call.hpp"

namespace {

using namespace ge::cli;
namespace toolkit = ge::toolkit;

Outcome usage_error(const std::string& what, const std::string& next) {
  Outcome o;
  o.findings.push_back({Severity::error, what, "the command line", next});
  o.exit = 2;
  return o;
}

fs::path repo_of(const Args& a) {
  return has_flag(a, "repo") ? fs::path(flag_value(a, "repo")) : fs::current_path();
}

BuildOptions build_options(const Args& a, const char* preset = "debug") {
  BuildOptions b;
  b.repo = fs::absolute(repo_of(a));
  b.preset = flag_value(a, "preset", preset);
  b.engine = flag_value(a, "engine");
  return b;
}

Outcome cmd_help(const Args& a) {
  const CommandSpec* one = nullptr;
  if (!a.words.empty()) {
    std::string name;
    for (const std::string& w : a.words) name += (name.empty() ? "" : " ") + w;
    one = find_command(name);
    if (!one) return usage_error("no command \"" + name + "\"", "run `ge help` for the commands");
  }
  Outcome o;
  o.text = help_text(one);
  o.result = help_json(one);
  return o;
}

Outcome cmd_new(const Args& a) {
  NewOptions n{a.words[0], flag_value(a, "name"), flag_value(a, "engine-sha256")};
  if (const std::string game = flag_value(a, "game"); !game.empty()) n.game = game;
  const NewResult r = new_game(n);
  Outcome o;
  o.findings = r.findings;
  o.written = r.written;
  o.result = json_obj({{"dir", json_str(a.words[0])},
                       {"game", json_str(n.game)},
                       {"engine", json_str(engine_version())}});
  o.summary = "scaffolded " + a.words[0] + " against engine " + std::string(engine_version()) +
              "; its AGENTS.md is the router";
  o.next = "cd " + a.words[0] + " && git init && ge check";
  return o;
}

Outcome cmd_lessons(const Args& a) {
  const fs::path repo = repo_of(a);
  Outcome o;
  if (a.words.empty()) {
    std::vector<std::string> rows;
    for (const auto& [name, n] : lesson_inventory(repo)) {
      rows.push_back(json_obj({{"skill", json_str(name)}, {"lessons", json_num(n)}}));
      o.text += name + "  " + std::to_string(n) + (n == 1 ? " lesson\n" : " lessons\n");
    }
    o.result = json_obj({{"skills", json_arr(rows)}});
    o.next = "ge lessons <skill>";
    return o;
  }
  const auto inv = lesson_inventory(repo);
  const std::string& skill = a.words[0];
  if (std::none_of(inv.begin(), inv.end(), [&](const auto& s) { return s.first == skill; })) {
    std::string all;
    for (const auto& [name, n] : inv) all += (all.empty() ? "" : ", ") + name;
    return usage_error("no skill \"" + skill + "\"", "name one of: " + all);
  }
  std::vector<std::string> rows;
  for (const Lesson& l : lessons_of(repo, skill, flag_value(a, "scope"))) {
    rows.push_back(json_obj({{"file", json_str(l.file)},
                             {"title", json_str(l.title)},
                             {"date", json_str(l.date)},
                             {"scope", json_strs(l.scope)},
                             {"concepts", json_strs(l.concepts)},
                             {"body", json_str(l.body)}}));
  }
  std::ostringstream text;
  print_lessons(repo, skill, flag_value(a, "scope"), text);
  o.text = text.str();
  o.result = json_obj({{"skill", json_str(skill)}, {"lessons", json_arr(rows)}});
  return o;
}

Outcome run(const Args& a) {
  const std::string name(a.command->name);
  if (name == "help") return cmd_help(a);
  if (name == "version") {
    Outcome o;
    o.text = std::string(engine_version()) + "\n";
    o.result = json_obj({{"version", json_str(engine_version())}});
    return o;
  }
  if (name == "find") {
    const std::string limit = flag_value(a, "limit", "15");
    if (limit.find_first_not_of("0123456789") != std::string::npos || limit.empty()) {
      return usage_error("--limit takes a whole number", "rerun with --limit=15");
    }
    return run_find(repo_of(a), flag_value(a, "engine"), a.words, std::stoi(limit));
  }
  if (name == "explain") return run_explain(repo_of(a), flag_value(a, "engine"), a.words[0]);
  if (name == "lessons") return cmd_lessons(a);
  if (name == "goals free") {
    const std::string base = flag_value(a, "base");
    return run_goals_free(fs::absolute(repo_of(a)), a.words.empty() ? "" : a.words[0],
                          base.empty() ? "origin/main" : base, !has_flag(a, "no-fetch"));
  }
  if (name == "texture kinds") return run_texture_kinds();
  if (name == "texture check") return run_texture_check(fs::absolute(repo_of(a)), a.words);
  if (name == "texture match") {
    TextureMatchOptions m;
    m.dir = a.words[0];
    m.map = flag_value(a, "map");
    m.library = flag_value(a, "library");
    m.only = flag_value(a, "only");
    m.sheet_dir = flag_value(a, "sheet-dir");
    auto number = [&](const char* flag, double fallback) {
      const std::string v = flag_value(a, flag);
      return v.empty() ? fallback : std::strtod(v.c_str(), nullptr);
    };
    m.top = static_cast<int>(number("top", m.top));
    m.sheets = static_cast<int>(number("sheets", m.sheets));
    m.list = static_cast<int>(number("list", m.list));
    m.near = number("near", m.near);
    return run_texture_match(fs::absolute(repo_of(a)), m);
  }
  if (name == "texture bake") {
    return run_texture_bake(fs::absolute(repo_of(a)), a.words[0], flag_value(a, "ref"),
                            flag_value(a, "size"), flag_value(a, "out"));
  }
  if (name == "texture grow") {
    const std::string scale = flag_value(a, "scale", "8");
    if (scale.empty() || scale.size() > 2 ||
        scale.find_first_not_of("0123456789") != std::string::npos || std::stoi(scale) < 2 ||
        std::stoi(scale) > 16)
      return usage_error("--scale takes a whole number from 2 to 16", "rerun with --scale=8");
    return run_texture_grow(fs::absolute(repo_of(a)), a.words, std::stoi(scale),
                            flag_value(a, "material"), flag_value(a, "out"));
  }
  if (name == "shader sizes") {
    const std::string top = flag_value(a, "top", "30");
    if (top.empty() || top.find_first_not_of("0123456789") != std::string::npos)
      return usage_error("--top takes a whole number", "rerun with --top=30");
    return run_shader_sizes(fs::absolute(repo_of(a)), a.words, flag_value(a, "dir"),
                            std::stoi(top));
  }
  if (name == "shader cut") {
    if (has_flag(a, "set") && has_flag(a, "features"))
      return usage_error("--set and --features both name the cut", "pass one of them");
    return run_shader_cut(fs::absolute(repo_of(a)),
                          {a.words[0], flag_value(a, "set"), flag_value(a, "features"),
                           flag_value(a, "entries"), flag_value(a, "out")});
  }
  if (name == "shader check") {
    if (!has_flag(a, "tint"))
      return usage_error("ge shader check needs --tint=<path>",
                         "pass the build's Tint (GE_TINT in build/<preset>/CMakeCache.txt), or "
                         "run make shaders-check");
    return run_shader_check(fs::absolute(repo_of(a)), a.words[0], flag_value(a, "tint"),
                            flag_value(a, "out"));
  }
  if (name == "goals claim") {
    const std::string base = flag_value(a, "base");
    std::string title;
    for (const std::string& w : a.words) title += (title.empty() ? "" : " ") + w;
    return run_goals_claim(fs::absolute(repo_of(a)), title, flag_value(a, "under"),
                           base.empty() ? "origin/main" : base, flag_value(a, "exit"),
                           flag_value(a, "labs"));
  }
  if (name == "new") return cmd_new(a);
  if (name == "use") return run_use(repo_of(a), a.words[0]);
  if (name == "upgrade") {
    const UpgradeResult r = upgrade(repo_of(a), flag_value(a, "engine-sha256"));
    Outcome o;
    o.findings = r.findings;
    o.written = r.written;
    o.result = json_obj({{"from", json_str(r.from)}, {"to", json_str(r.to)}});
    o.summary = r.from == r.to ? "the repo already pins engine " + r.to + "; its skills match it"
                               : "moved the pin from engine " + r.from + " to " + r.to +
                                     " and synced its skills";
    o.next = "read the release notes (" + std::string(kEngineRepo) +
             "/releases), then ge check "
             "and every lab with --compare=before (skill: engine, its Upgrade steps)";
    return o;
  }
  if (name.starts_with("add ")) {
    return run_add(repo_of(a), name.substr(4), a.words.empty() ? "" : a.words[0],
                   flag_value(a, "kind"), has_flag(a, "dry-run"));
  }
  if (name == "build") return run_build(build_options(a));
  if (name == "test") {
    const std::string base = has_flag(a, "base") ? flag_value(a, "base") : "origin/main";
    return run_test(build_options(a), flag_value(a, "filter"), has_flag(a, "affected") ? base : "",
                    has_flag(a, "list"));
  }
  if (name == "check") return run_check(build_options(a));
  if (name == "lab sweep") {
    SweepOptions sweep;
    sweep.id = a.words[0];
    sweep.set = flag_value(a, "set");
    sweep.flag = flag_value(a, "flag");
    sweep.in = flag_value(a, "in");
    sweep.metrics = flag_value(a, "metrics");
    sweep.passthrough = a.passthrough;
    return run_lab_sweep(build_options(a), sweep);
  }
  if (name == "lab publish") {
    PublishOptions p;
    p.ids = a.words;
    p.before = flag_value(a, "before");
    p.out = flag_value(a, "out");
    p.title = flag_value(a, "title");
    if (const std::string w = flag_value(a, "width"); !w.empty()) {
      if (w.find_first_not_of("0123456789") != std::string::npos || w.size() > 5 ||
          std::stoi(w) < 16)
        return usage_error("--width takes a whole number of pixels, 16 or more",
                           "rerun with --width=720");
      p.width = std::stoi(w);
    }
    return run_lab_publish(fs::absolute(repo_of(a)), p);
  }
  if (name == "lab before") {
    LabBeforeOptions before;
    before.ids = a.words;
    if (const std::string ref = flag_value(a, "ref"); !ref.empty()) before.ref = ref;
    if (const std::string tag = flag_value(a, "tag"); !tag.empty()) before.tag = tag;
    before.shots = flag_value(a, "shots");
    before.full = has_flag(a, "full");
    before.passthrough = a.passthrough;
    return run_lab_before(build_options(a), before);
  }
  if (name == "lab pair") {
    LabPairOptions pair;
    pair.id = a.words[0];
    pair.before = flag_value(a, "before");
    pair.after = flag_value(a, "after");
    pair.flip = flag_value(a, "switch");
    pair.shots = flag_value(a, "shots");
    pair.smoke = has_flag(a, "smoke");
    pair.passthrough = a.passthrough;
    return run_lab_pair(build_options(a), pair);
  }
  if (name == "lab diff") {
    LabDiffOptions diff;
    diff.id = a.words[0];
    if (const std::string against = flag_value(a, "against"); !against.empty()) {
      diff.against = against;
    }
    diff.run = has_flag(a, "run");
    diff.bands = flag_value(a, "bands");
    diff.psnr = flag_value(a, "psnr");
    diff.passthrough = a.passthrough;
    return run_lab_diff(build_options(a), diff);
  }
  if (name == "precheck") {
    const std::string preset = flag_value(a, "preset");
    return run_precheck(build_options(a), preset.empty()
                                              ? std::vector<std::string>{"debug", "release"}
                                              : std::vector<std::string>{preset});
  }
  if (name == "ci") {
    if (has_flag(a, "wait")) {
      if (a.words.empty())
        return usage_error("--wait needs a pull request's number", "ge ci <pr> --wait");
      const std::string m = flag_value(a, "wait");
      int minutes = 60;
      if (!m.empty()) {
        const auto [p, ec] = std::from_chars(m.data(), m.data() + m.size(), minutes);
        if (ec != std::errc() || p != m.data() + m.size() || minutes < 1)
          return usage_error("--wait=" + m + " is not a whole number of minutes",
                             "ge ci <pr> --wait=60");
      }
      return run_ci_wait(fs::absolute(repo_of(a)), a.words[0], has_flag(a, "merge"), minutes);
    }
    return run_ci(fs::absolute(repo_of(a)), a.words.empty() ? "" : a.words[0], flag_value(a, "log"),
                  has_flag(a, "merge"));
  }
  if (name == "merge-main") {
    return run_merge_main(build_options(a), flag_value(a, "base", "origin/main"));
  }
  if (name == "queue" || name == "pr clash") {
    const std::string base = flag_value(a, "base", "origin/main");
    if (name == "queue") return run_queue(fs::absolute(repo_of(a)), base);
    return run_pr_clash(fs::absolute(repo_of(a)), a.words[0], base);
  }
  if (name == "lint") {
    LintOptions l;
    l.files = a.words;
    l.base = flag_value(a, "base", "origin/main");
    l.all = has_flag(a, "all");
    l.like_ci = has_flag(a, "like-ci");
    return run_lint(build_options(a, l.like_ci ? "release" : "debug"), l);  // CI lints release
  }
  if (name == "digest") {
    DigestOptions d;
    d.labs = a.words;
    d.write = has_flag(a, "write");
    d.diff = has_flag(a, "diff");
    d.affected = has_flag(a, "affected");
    d.list = has_flag(a, "list");
    d.why = has_flag(a, "why");
    d.base = flag_value(a, "base", "origin/main");
    return run_digest(build_options(a), d);
  }
  if (name == "golden diff") {
    return run_golden_diff(fs::absolute(repo_of(a)), a.words, flag_value(a, "base", "HEAD"));
  }
  if (name == "golden write") return run_golden_write(build_options(a, "release"), a.words[0]);
  if (name == "lab") {
    LabOptions lab;
    lab.id = a.words.empty() ? "" : a.words[0];
    lab.smoke = has_flag(a, "smoke");
    lab.tag = flag_value(a, "tag");
    lab.compare = flag_value(a, "compare");
    lab.shots = flag_value(a, "shots");
    lab.before = flag_value(a, "before");
    lab.passthrough = a.passthrough;
    return run_lab(build_options(a), lab);
  }
  if (name == "tool") {
    return run_tool(build_options(a), a.words.empty() ? "" : a.words[0], a.passthrough);
  }
  if (name == "content scan") {
    LabOptions lab;
    lab.id = "content-scan";
    lab.passthrough = {"--content=" + fs::absolute(a.words[0]).string()};
    for (const char* f : {"assetmap", "registry"}) {
      if (has_flag(a, f)) {
        lab.passthrough.push_back("--" + std::string(f) + "=" +
                                  fs::absolute(flag_value(a, f)).string());
      }
    }
    return run_lab(build_options(a), lab);
  }
  if (name == "sim") {
    std::vector<std::string> options = a.passthrough;
    if (has_flag(a, "human")) options.emplace_back("--human");
    return run_sim(build_options(a), flag_value(a, "seeds"), options);
  }
  if (name == "replay") return run_replay(build_options(a), a.words[0]);
  if (name == "state") return run_state(build_options(a), a.words[0], flag_value(a, "step"));
  if (name == "diverge") return run_diverge(build_options(a), a.words[0], a.words[1]);
  if (name.rfind("cvar ", 0) == 0 || name.rfind("cfg ", 0) == 0) {
    ConsoleAsk ask;
    ask.op = name.substr(name.find(' ') + 1);
    ask.words = a.words;
    ask.server = has_flag(a, "server");
    ask.cmd = flag_value(a, "cmd");
    ask.out = flag_value(a, "out");
    return name[1] == 'v' ? run_cvar(build_options(a), ask) : run_cfg(build_options(a), ask);
  }
  if (name == "why") {
    WhyOptions w;
    w.log = a.words[0];
    w.agent = flag_value(a, "agent");
    w.step = flag_value(a, "step");
    w.around = flag_value(a, "around");
    w.decision = flag_value(a, "decision");
    w.close = flag_value(a, "close");
    w.flips = has_flag(a, "flips");
    w.timeline = has_flag(a, "timeline");
    return run_why(build_options(a), w);
  }
  if (name == "shot" || name == "record") {
    std::vector<std::string> args;
    for (const auto& [k, v] : a.flags) {
      if (k != "preset" && k != "engine" && k != "repo" && k != "json")
        args.push_back(std::string("--").append(k).append("=").append(v));
    }
    if (name == "shot") {
      return run_shot(build_options(a), a.words.empty() ? "" : a.words[0], args, a.passthrough);
    }
    // A CPU view draws every frame on the CPU: the release build draws them many times faster.
    return run_record(build_options(a, "release"), a.words.empty() ? "" : a.words[0], args,
                      a.passthrough);
  }
  if (name == "load") {
    LoadOptions lo;
    lo.seeds = flag_value(a, "seeds");
    lo.steps = flag_value(a, "steps");
    lo.paced = flag_value(a, "paced");
    lo.bin_ms = flag_value(a, "bin-ms");
    lo.render = has_flag(a, "render");
    lo.options = a.passthrough;
    return run_load(build_options(a, "release"), lo);
  }
  if (name == "bench" || name == "profile" || name == "mem" || name == "leaks") {
    PerfOptions p;
    p.seeds = flag_value(a, "seeds");
    p.repeats = flag_value(a, "repeats");
    p.steps = flag_value(a, "steps");
    p.tag = flag_value(a, "tag");
    p.compare = flag_value(a, "compare");
    p.render = has_flag(a, "render");
    p.valgrind = has_flag(a, "valgrind");
    p.options = a.passthrough;
    if (name == "leaks") return run_leaks(build_options(a), p);
    const BuildOptions b = build_options(a, "release");
    if (name == "bench") return run_bench(b, p);
    if (name == "profile") return run_profile(b, p);
    return run_mem(b, p);
  }
  if (name.starts_with("net ")) return run_net(a);
  // ge's mod commands: check, pack, key and sign are the toolkit's bodies (cli/toolkit/mod.hpp),
  // and ge adds `--run`, new and build.
  if (name.starts_with("mod ")) {
    ModOptions m;
    m.dir = a.words.empty() ? fs::current_path() : fs::path(a.words[0]);
    m.game = flag_value(a, "game");
    m.engine = flag_value(a, "engine");
    m.name = flag_value(a, "name");
    m.out = flag_value(a, "out");
    m.key_env = flag_value(a, "key-env");
    m.trusted = flag_value(a, "trusted");
    m.trusted_only = has_flag(a, "trusted-only");
    m.run = has_flag(a, "run");
    m.runner = flag_value(a, "runner");
    m.wasm = has_flag(a, "wasm");
    for (const std::string& w : a.words) m.packages.emplace_back(w);
    if (name == "mod key") return run_mod_key();
    if (name == "mod sign") return run_mod_sign(m);
    if (name == "mod new") return run_mod_new(m);
    if (name == "mod build") return run_mod_build(m);
    if (name == "mod check") return run_mod_check(m);
    return run_mod_pack(m);
  }
  if (const toolkit::Row* row = toolkit::find_row(name)) {
    // A toolkit group's command (engine/cli/toolkit: the bodies ge shares with every game's CLI).
    // ge's own flags (where the repo and its build are) stay ge's; a row's tool is built in the
    // repo and handed the rest (qc.hpp).
    toolkit::Call call;
    call.program = "ge";
    call.words = a.words;
    for (const auto& [k, v] : a.flags)
      if (k != "preset" && k != "engine" && k != "repo" && k != "json")
        call.flags.emplace_back(k, v);
    if (!row->tool.empty()) {
      const BuildOptions o = build_options(a);
      call.tool = [o](std::string_view, std::string_view tool,
                      const std::vector<std::string>& args) { return run_tool(o, tool, args); };
    }
    return toolkit::run_row(*row, call);
  }
  if (name.starts_with("demo ")) return run_demo(a, name.substr(5));
  if (name == "save inspect") return run_save(a);
  if (name.rfind("save ", 0) == 0) return run_save_game(build_options(a), a, name.substr(5));
  if (name.starts_with("sound ")) return run_sound(a);
  if (name == "model import") return run_model(a);
  if (name.starts_with("source ")) return run_source(a);
  if (name == "manual") {
    ManualOptions mo;
    mo.sources = a.words;
    mo.out = flag_value(a, "out", mo.out);
    mo.title = flag_value(a, "title", mo.title);
    mo.intro = flag_value(a, "intro");
    mo.guide_note = flag_value(a, "guide-note");
    mo.version = flag_value(a, "version");
    return run_manual(mo);
  }
  if (name == "credits check") return run_credits_check(a.words.empty() ? "." : a.words[0]);
  if (name == "asset list") return run_asset_list(build_options(a));
  if (name == "asset check") return run_asset_check(build_options(a));
  if (name == "asset build") {
    AssetOptions as;
    as.names = a.words;
    as.force = has_flag(a, "force");
    as.blender = flag_value(a, "blender");
    return run_asset_build(build_options(a), as);
  }
  if (name == "server" || name == "server cfg") {
    ServerOptions so;
    so.game = flag_value(a, "game");
    so.map = flag_value(a, "map");
    so.seconds = flag_value(a, "for");
    so.port = flag_value(a, "port");
    so.log = flag_value(a, "log");
    so.replay = flag_value(a, "replay");
    so.mod = flag_value(a, "mod");
    so.cfg = flag_value(a, "cfg");
    so.root = flag_value(a, "root");
    so.passthrough = a.passthrough;
    if (name == "server cfg") {
      so.prefix = a.words.empty() ? "" : a.words[0];
      return run_server_cfg(build_options(a), so);
    }
    return run_server(build_options(a), so);
  }
  if (name == "snow show") return run_snow_show(a.words[0], flag_value(a, "out"));
  if (name == "snow column") return run_snow_column(a.words[0], flag_value(a, "at"));
  if (name == "graph") {
    GraphOptions g;
    g.files = a.words;
    g.kind = flag_value(a, "kind", "auto");
    const std::string cols = flag_value(a, "columns");
    for (size_t start = 0; start < cols.size();) {
      const size_t comma = cols.find(',', start);
      const std::string one =
          cols.substr(start, comma == std::string::npos ? comma : comma - start);
      if (!one.empty()) g.columns.push_back(one);
      if (comma == std::string::npos) break;
      start = comma + 1;
    }
    g.x = flag_value(a, "x");
    g.out = flag_value(a, "out");
    g.title = flag_value(a, "title");
    g.log_y = has_flag(a, "log");
    return run_graph(g);
  }
  if (name == "doctor") {
    Outcome o;
    o.findings = doctor(repo_of(a));
    o.summary = "ok against engine " + std::string(engine_version());
    o.next = "ge check";
    return o;
  }
  if (name == "skills sync") {
    const SyncResult r = sync_skills(repo_of(a), has_flag(a, "force"));
    Outcome o;
    o.findings = r.findings;
    o.written = r.written;
    o.summary = "the engine's skills match engine " + std::string(engine_version());
    return o;
  }
  return usage_error("ge " + name + " has no handler", "report it: this ge is broken");
}

// A ge of another release run in a repo that pins this engine hands the command to the ge the pin
// builds (build/<preset>/ge), so the rules and the skills are always the pinned release's. The
// pinned ge's version matches the pin, so it never hands on again. -1: run here.
int hand_to_pinned(const Args& a, int argc, char** argv) {
  if (a.command &&
      (a.command->name == "new" || a.command->name == "help" || a.command->name == "upgrade")) {
    return -1;
  }
  const fs::path repo = repo_of(a);
  const auto pin = read_pin(repo);
  if (!pin || pin->version == engine_version()) return -1;
  for (const char* preset : {"debug", "release"}) {
    fs::path exe = repo / "build" / preset / "ge";
#ifdef _WIN32
    exe += ".exe";
#endif
    std::error_code ec;
    if (!fs::is_regular_file(exe, ec)) continue;
    std::string line = "\"" + exe.string() + "\"";
    for (int i = 1; i < argc; i++) line += " \"" + std::string(argv[i]) + "\"";
    const int code = run_passthrough(line);
    return code < 0 ? 2 : code;
  }
  return -1;
}

}  // namespace

static int run_main(int argc, char** argv) {
  const Args a = parse_args(argc, argv);
  if (const int handed = hand_to_pinned(a, argc, argv); handed >= 0) return handed;
  const bool json = has_flag(a, "json");
  if (!a.command) {
    if (a.words.empty()) {
      Args help = a;
      help.command = find_command("help");
      return emit("ge help", cmd_help(help), json, std::cout);
    }
    return emit(
        "ge",
        usage_error("unknown command \"" + a.words[0] + "\"", "run `ge help` for the commands"),
        json, std::cout);
  }
  const std::string command = "ge " + std::string(a.command->name);
  if (has_flag(a, "help")) {
    Outcome o;
    o.text = help_text(a.command);
    o.result = help_json(a.command);
    return emit(command, o, json, std::cout);
  }
  if (const auto bad = check_args(a)) {
    return emit(command,
                usage_error(*bad, "run `ge help " + std::string(a.command->name) +
                                      "` for its arguments and flags"),
                json, std::cout);
  }
  if (a.command->name == "play") {
    // The protocol owns stdout once the session starts: nothing of ge's is printed after it.
    bool played = false;
    Outcome o = run_play(build_options(a), flag_value(a, "seed"), a.passthrough, played);
    if (played) return o.exit;
    return emit(command, o, json, std::cout);
  }
  return emit(command, run(a), json, std::cout);
}

// What nothing else caught ends the program here, with a line that says so, rather than in
// std::terminate's bare abort.
int main(int argc, char** argv) {
  try {
    return run_main(argc, argv);
  } catch (const std::exception& e) {
    std::fprintf(stderr,
                 "ge: stopped by an uncaught exception: %s. This is a bug: run the same "
                 "command under lldb or gdb with a breakpoint on __cxa_throw to see where it "
                 "was thrown.\n",
                 e.what());
  } catch (...) {
    std::fprintf(stderr,
                 "ge: stopped by an uncaught exception that is not a std::exception. This "
                 "is a bug: run the same command under lldb or gdb with a breakpoint on "
                 "__cxa_throw to see where it was thrown.\n");
  }
  return 1;
}
