// The window's command line (args.hpp).
//
// ge:summary The shooters_edge window's command line: its flags read anywhere, unknown ones refused
// ge:keywords command-line args parse flags
// ge:skill shooter
// ge:test tests/shooters_edge_args_test.cpp
#include "shooters_edge/client/window/args.hpp"

#include "capture/phone.hpp"
#include "play/session_flags.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <utility>

namespace shooters_edge::client {

// `~` or `~/...` as the home folder (a shell leaves a quoted one as it is).
std::string expand_home(const std::string& p) {
  if (p.empty() || p[0] != '~' || (p.size() > 1 && p[1] != '/')) return p;
#ifdef _WIN32
  const char* home = std::getenv("USERPROFILE");  // NOLINT(concurrency-mt-unsafe): at start
#else
  const char* home = std::getenv("HOME");  // NOLINT(concurrency-mt-unsafe): at start
#endif
  return home == nullptr ? p : std::string(home) + p.substr(1);
}

// A size as `WxH` (`1920x1080`) or a name: 480p, 720p, 1080p, 1440p, 4k (2160p), upright (a phone's
// 1080x1920). False for
// anything else, or a side under 16 or over 8192.
bool size_named(std::string_view v, int& w, int& h) {
  static constexpr struct {
    const char* name;
    int w, h;
  } kNamed[] = {{"480p", 854, 480},
                {"720p", 1280, 720},
                {"1080p", 1920, 1080},
                {"1440p", 2560, 1440},
                {"2160p", 3840, 2160},
                {"4k", 3840, 2160},
                {"upright", ge::capture::kPhoneWidth, ge::capture::kPhoneHeight}};
  for (const auto& n : kNamed) {
    if (v == n.name) {
      w = n.w;
      h = n.h;
      return true;
    }
  }
  const size_t x = v.find('x');
  if (x == std::string_view::npos) return false;
  const int pw = std::atoi(std::string(v.substr(0, x)).c_str());
  const int ph = std::atoi(std::string(v.substr(x + 1)).c_str());
  if (pw < 16 || ph < 16 || pw > 8192 || ph > 8192) return false;
  w = pw;
  h = ph;
  return true;
}

// A word that reads as a flag: `-x` or `--x` with a letter after the dashes (a negative number,
// `-1` or `-0.5`, is a console line's word).
bool flag_like(std::string_view w) {
  const size_t dashes = w.rfind("--", 0) == 0 ? 2 : w.rfind('-', 0) == 0 ? 1 : 0;
  return dashes > 0 && w.size() > dashes &&
         std::isalpha(static_cast<unsigned char>(w[dashes])) != 0;
}

bool played_live(const Args& a) {
  return a.timedemo.empty() && a.playdemo.empty() && a.demovideo.empty() && a.mapstill.empty() &&
         a.demopictures.empty() && a.manual.empty() && a.report.empty() && a.frames == 0 &&
         !a.hidden;
}

bool known_flag(std::string_view word) {
  for (const Flag& f : kFlags)
    for (const std::string_view n : {f.name, f.also}) {
      if (n.empty()) continue;
      if (n.back() == '=' ? word.starts_with(n) : word == n) return true;
      if (n.size() > 1 && n[1] != '-' && word.size() == n.size() + 1 && word[0] == '-' &&
          word.substr(1) == n)
        return true;
    }
  return false;
}

std::vector<ge::console::FlagDoc> flag_docs() {
  std::vector<ge::console::FlagDoc> out = ge::play::session_flag_docs();
  for (const Flag& f : kFlags) {
    std::string help(f.help);
    if (!f.also.empty()) help += " Also " + std::string(f.also) + ".";
    out.push_back({std::string(f.name), std::string(f.arg), help});
  }
  return out;
}

std::string usage() {
  std::string out = "se";
  for (const ge::console::FlagDoc& f : flag_docs())
    out += " [" + f.name + (f.arg.empty() ? "" : (f.name.back() == '=' ? "" : " ") + f.arg) + "]";
  return out + " [+<command> ...]";
}

// A flag the window took once and takes no more, said with where its work went; "" for any other.
static std::string retired(std::string_view arg) {
  if (arg == "-benchmark" || arg == "--benchmark")
    return std::string(arg) + " was renamed: use -timedemo <demo>.";
  if (arg.rfind("--bots=", 0) == 0)
    return "the bots are a program of their own beside the game: sebot connect <server> "
           "--count=N.";
  return {};
}

// What one argument was to `take_flag`.
enum class Took : std::uint8_t { flag, word, refused };

// The flag at argv[i] read into `a` (its value after it moves `i` on), or a console line's word,
// or refused with `why`. The flags are read wherever they stand, a console line's words
// (`+vid_classic 0`) running from a `+` to the next flag or `+`, so `+vid_classic 0 -timedemo
// demo1` is a look and a benchmark, not one console line of four words.
static Took take_flag(int argc, char** argv, int& i, Args& a, std::string& why) {
  const std::string_view arg = argv[i];
  if (!flag_like(arg)) return Took::word;
  // The flag's name without its dashes, and the value after its `=` ("" when it has none).
  std::string_view name = arg.substr(arg.find_first_not_of('-'));
  const size_t eq = name.find('=');
  const bool has_value = eq != std::string_view::npos;
  const std::string value = has_value ? std::string(name.substr(eq + 1)) : std::string();
  if (has_value) name = name.substr(0, eq);
  // Switches.
  for (const auto& [word, field] :
       {std::pair{"hidden", &Args::hidden}, std::pair{"recipes", &Args::recipes},
        std::pair{"autotrack", &Args::autotrack}, std::pair{"again", &Args::again},
        std::pair{"embed", &Args::embed}})
    if (!has_value && name == word) {
      a.*field = true;
      return Took::flag;
    }
  // Files named by the word after the flag, `~` read as the home folder.
  for (const auto& [word, field] :
       {std::pair{"commands", &Args::commands}, std::pair{"progs", &Args::progs},
        std::pair{"models", &Args::models}, std::pair{"timedemo", &Args::timedemo},
        std::pair{"playdemo", &Args::playdemo}, std::pair{"manual", &Args::manual},
        std::pair{"report", &Args::report}, std::pair{"demopictures", &Args::demopictures}})
    if (!has_value && name == word && i + 1 < argc) {
      if (field == &Args::playdemo && !a.playdemo.empty())
        a.playdemo_with.push_back(expand_home(argv[++i]));
      else
        a.*field = expand_home(argv[++i]);
      return Took::flag;
    }
  if (!has_value && name == "demovideo" && i + 2 < argc) {
    a.demovideo = expand_home(argv[++i]);
    a.video = expand_home(argv[++i]);
    return Took::flag;
  }
  if (!has_value && name == "mapstill" && i + 2 < argc) {
    a.mapstill = argv[++i];
    a.video = expand_home(argv[++i]);
    return Took::flag;
  }
  if (!has_value && name == "tv" && i + 1 < argc) {
    a.tv = argv[++i];
    return Took::flag;
  }
  // Every word up to the next flag or console line, as the lump-archive games take them.
  if (!has_value && name == "file" && i + 1 < argc) {
    while (i + 1 < argc && !flag_like(argv[i + 1]) && argv[i + 1][0] != '+')
      a.added.push_back(expand_home(argv[++i]));
    if (!a.added.empty()) return Took::flag;
  }
  if (name == "game" && (has_value || i + 1 < argc)) {
    a.game = has_value ? value : std::string(argv[++i]);
    a.game_set = true;
    return Took::flag;
  }
  if (!has_value) {
    why = std::string(arg) + " needs its value after it.";
    return Took::refused;
  }
  // `--name=value` flags.
  if (name == "fps") {
    a.fps = std::strtod(value.c_str(), nullptr);
    a.fps_given = true;
  } else if (name == "seconds") {
    a.seconds = std::strtod(value.c_str(), nullptr);
  } else if (name == "from" || name == "to") {
    const double t = parse_clock(value);
    if (t < 0) {
      why = "the time in " + std::string(arg) + " is not m:ss, h:mm:ss or seconds.";
      return Took::refused;
    }
    (name == "from" ? a.from : a.to) = t;
  } else if (name == "beside") {
    a.beside = std::strtol(value.c_str(), nullptr, 10);
  } else if (name == "highlight" || name == "gif-width") {
    (name == "highlight" ? a.highlight : a.gif_width) =
        static_cast<int>(std::strtol(value.c_str(), nullptr, 10));
  } else if (name == "out") {
    a.out = expand_home(value);
  } else if (name == "format") {
    a.format = value;
  } else if (name == "codec") {
    a.codec = value;
    a.codec_given = true;
  } else if (name == "frames") {
    a.frames = std::strtol(value.c_str(), nullptr, 10);
  } else if (name == "size" || name == "resolution") {
    if (!size_named(value, a.width, a.height)) {
      why = "the size in " + std::string(arg) +
            " is not WxH (16 to 8192 a side) or 480p, 720p, 1080p, 1440p, 2160p, 4k, upright.";
      return Took::refused;
    }
    a.size_given = true;
  } else {
    why = std::string(arg) + " needs its value after it.";
    return Took::refused;
  }
  return Took::flag;
}

// False with `why` (the word refused and the next step) on a flag it does not know, wherever it
// stands: a flag inside a `+` console line is never taken as one of the line's words.
bool parse(int argc, char** argv, Args& a, std::string& why) {
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (std::string gone = retired(arg); !gone.empty()) {
      why = std::move(gone);
      return false;
    }
    if (arg == "-h" || arg == "-help" || arg == "--help") {
      a.help = true;
      continue;
    }
    if (flag_like(arg) && !known_flag(arg)) {
      why = "unknown flag " + std::string(arg) +
            (a.plus.empty() ? std::string()
                            : " (after the console line starting " + a.plus.front() + ")") +
            ".";
      return false;
    }
    switch (take_flag(argc, argv, i, a, why)) {
      case Took::refused:
        return false;
      case Took::word:  // a console line's word, or the first command (`coopgame 2 expert`)
        a.plus.emplace_back(arg);
        break;
      case Took::flag:
        break;
    }
  }
  // A launcher's own spelling of the mod's folder (`+set fs_game <folder>`, Quake III Arena's):
  // the folder is taken as `-game` gives it, and the words leave the console's line.
  for (size_t w = 0; w + 2 < a.plus.size(); ++w) {
    const std::string& set = a.plus[w];
    if ((set != "+set" && set != "+seta" && set != "+sets") || a.plus[w + 1] != "fs_game") continue;
    if (!a.game_set) a.game = a.plus[w + 2];
    a.game_set = true;
    a.plus.erase(a.plus.begin() + static_cast<std::ptrdiff_t>(w),
                 a.plus.begin() + static_cast<std::ptrdiff_t>(w) + 3);
    break;
  }
  return true;
}

int print_help() {
  std::printf("%s\n", usage().c_str());
  for (const ge::console::FlagDoc& f : flag_docs())
    std::printf("  %s%s%s  %s\n", f.name.c_str(), f.arg.empty() ? "" : " ", f.arg.c_str(),
                f.help.c_str());
  return 0;
}

}  // namespace shooters_edge::client
