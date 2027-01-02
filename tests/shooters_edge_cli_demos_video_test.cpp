// secli's `demos video` and `demos moments` (cli/demo_to_video.cpp). The game's program is a
// stand-in, a script that says what the real one says and writes a file, so no GPU is needed.
//
// ge:summary Tests secli demos video and moments: names, flags, whose eyes, what the program says
// ge:keywords test secli demos-video demos-moments demo-to-video stand-in-program player-eyes
// ge:skill replay agent-interface testing
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge_cli_demos_desk.hpp"

namespace {

namespace fs = std::filesystem;
namespace sc = shooters_edge::client;
using shooters_edge::test::Desk;

// A match of everybody at `duel.mvd` on the desk.
std::string put_match(const Desk& d) {
  const std::vector<uint8_t> bytes = sc::write_multiview_match(sc::highlight_match("dm3"));
  std::ofstream(d.root / "q1" / "id1" / "pak0.pak", std::ios::binary)  // a pack of nothing
      << std::string("PACK\x0c\0\0\0\0\0\0\0", 12);
  const fs::path file = d.root / "duel.mvd";
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  return file.string();
}

}  // namespace

TEST(a_moment_found_is_a_stretch_a_video_takes) {
  Desk d("se_demos_moments_test");
  const std::string demo = put_match(d);
  CHECK_MSG(d.run({"demos", "moments", demo}) == 0, d.out);
  CHECK_MSG(
      d.text("moments.0.what") != "" && d.text("moments.0.from").find(':') != std::string::npos,
      d.out);
  const std::string name = d.text("players.1.name");
  const auto slot = static_cast<int>(d.number("players.1.slot"));
  CHECK_MSG(!name.empty(), d.out);

  // His alone, by a part of his name.
  CHECK_MSG(d.run({"demos", "moments", demo, "--player=" + name.substr(0, 3)}) == 0, d.out);
  for (int i = 0; d.text("moments." + std::to_string(i) + ".what") != ""; i++)
    CHECK_MSG(d.text("moments." + std::to_string(i) + ".player") == name, d.out);

  const std::string out = (d.root / "best.mp4").string();
  CHECK_MSG(d.run({"demos", "video", demo, out, "--from=0:05", "--to=0:09", "--player=" + name,
                   "--size=480p", "--fov=100", "--clean", "--classic", "--dry-run"}) == 0,
            d.out);
  const std::string line = d.text("command");
  for (const std::string& word :
       {std::string("-demovideo"), std::string("--from=0:05"), std::string("--to=0:09"),
        std::string("--size=480p"), std::string("demo_video_hud 0"),
        std::string("+demo_video_fov 100"), std::string("+vid_classic 1"),
        "+demo_track " + std::to_string(slot)})
    CHECK_MSG(line.find(word) != std::string::npos, line);
  CHECK(!fs::exists(out));
  CHECK_MSG(d.run({"demos", "video", demo, out, "--player=nobody at all"}) == 1, d.out);
  CHECK_MSG(d.out.find(name) != std::string::npos, d.out);  // who there is, said
  CHECK_MSG(d.run({"demos", "video", demo, "best.avi"}) == 2, d.out);
  for (const char* wrong : {"--fov=wide", "--fov=20", "--fov=170", "--fov="})
    CHECK_MSG(d.run({"demos", "video", demo, out, wrong, "--dry-run"}) == 2, wrong);

  // His own demo out of it, named as a person types him.
  const std::string his = (d.root / "his.qwd").string();
  CHECK_MSG(d.run({"demos", "convert", demo, his, "--pov=nobody at all"}) == 1, d.out);
  CHECK_MSG(d.out.find(name) != std::string::npos, d.out);
  CHECK_MSG(d.run({"demos", "convert", demo, his, "--pov=" + name}) == 0, d.out);
  CHECK_MSG(d.run({"demos", "video", his, out, "--dry-run", "--player=" + name}) == 0, d.out);
  CHECK_MSG(d.text("player") == name, d.out);
}

#ifndef _WIN32
TEST(what_the_program_says_is_the_answer) {
  Desk d("se_demos_video_test");
  const std::string demo = put_match(d);
  const auto program = [&d](const std::string& says) {
    const fs::path se = d.root / "bin" / "se";
    std::ofstream(se) << "#!/bin/sh\n" << says;
    fs::permissions(se, fs::perms::owner_all);
  };
  const std::string out = (d.root / "best.mp4").string();
  // It made one that plays anywhere: kept as it is.
  program(
      "for w in \"$@\"; do case \"$w\" in *.mp4) out=\"$w\";; esac; done\necho film > \"$out\"\n"
      "echo 'demovideo: it plays on phones too'\necho \"video: saved $out\"\n");
  CHECK_MSG(d.run({"demos", "video", demo, out}) == 0, d.out);
  CHECK_MSG(d.text("file") == out && d.number("bytes") == 5, d.out);
  CHECK_MSG(d.out.find("\"plays_anywhere\": true") != std::string::npos ||
                d.out.find("\"plays_anywhere\":true") != std::string::npos,
            d.out);
  // A file in the way is left alone.
  CHECK_MSG(d.run({"demos", "video", demo, out}) == 1, d.out);
  // It could not.
  program("echo 'video: failed The graphics card could not be used for it.'\nexit 1\n");
  CHECK_MSG(d.run({"demos", "video", demo, (d.root / "b.mp4").string()}) == 1, d.out);
  CHECK_MSG(d.out.find("graphics card") != std::string::npos, d.out);
}
#endif
